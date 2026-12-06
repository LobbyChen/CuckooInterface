// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "webview.h"

#include "models.h"
#include "text_util.h"

#include <nlohmann/json.hpp>
#include <objbase.h>
#include <shlwapi.h>
#include <wrl.h>

#include <filesystem>
#include <string>

namespace ui {
namespace {

constexpr wchar_t kHostClassName[] = L"CuckooWebViewHost";

void EnsureWindowClass() {
  static bool registered = [] {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kHostClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    return true;
  }();
  (void)registered;
}

std::wstring FileUrl(const std::wstring& path) {
  wchar_t buffer[4096] = {0};
  DWORD length = 4096;
  if (SUCCEEDED(UrlCreateFromPathW(path.c_str(), buffer, &length, 0))) {
    return buffer;
  }
  return L"file:///" + path;
}

}  // namespace

struct WebViewManager::View {
  std::string pluginId;
  std::string filePath;
  HWND hwnd = nullptr;
  Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller;
  Microsoft::WRL::ComPtr<ICoreWebView2> webview;
  bool creating = false;
  bool ready = false;
  bool loaded = false;
  bool navigating = false;
  bool active = false;
  RECT bounds{};
};

WebViewManager::~WebViewManager() { DisposeAll(); }

void WebViewManager::Init(HWND parent, std::wstring userDataDir) {
  parent_ = parent;
  userDataDir_ = std::move(userDataDir);
}

void WebViewManager::SetNavigationHandler(NavigationHandler handler) {
  navigationHandler_ = std::move(handler);
}

void WebViewManager::SetMessageHandler(MessageHandler handler) {
  messageHandler_ = std::move(handler);
}

WebViewManager::View* WebViewManager::Find(const std::string& pluginId) const {
  auto it = views_.find(pluginId);
  return it == views_.end() ? nullptr : it->second.get();
}

void WebViewManager::EnsureEnvironment() {
  if (environment_ || environmentCreating_ || !parent_) {
    return;
  }
  environmentCreating_ = true;

  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(userDataDir_), ec);

  CreateCoreWebView2EnvironmentWithOptions(
      nullptr, userDataDir_.c_str(), nullptr,
      Microsoft::WRL::Callback<
          ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [this](HRESULT result, ICoreWebView2Environment* environment)
              -> HRESULT {
            environmentCreating_ = false;
            if (SUCCEEDED(result) && environment) {
              environment_ = environment;
              for (auto& entry : views_) {
                if (!entry.second->controller && !entry.second->creating) {
                  CreateController(entry.second);
                }
              }
            }
            return S_OK;
          })
          .Get());
}

bool WebViewManager::EnsureView(const std::string& pluginId) {
  if (!parent_) {
    return false;
  }
  if (views_.count(pluginId)) {
    return true;
  }
  EnsureEnvironment();
  EnsureWindowClass();

  HWND hwnd = CreateWindowExW(
      0, kHostClassName, L"", WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0,
      0, 0, 0, parent_, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!hwnd) {
    return false;
  }

  auto view = std::make_shared<View>();
  view->pluginId = pluginId;
  view->hwnd = hwnd;
  views_[pluginId] = view;

  if (environment_) {
    CreateController(view);
  }
  return true;
}

void WebViewManager::CreateController(const std::shared_ptr<View>& view) {
  if (!environment_ || !view || view->controller || view->creating) {
    return;
  }
  view->creating = true;
  environment_->CreateCoreWebView2Controller(
      view->hwnd,
      Microsoft::WRL::Callback<
          ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [this, view](HRESULT result,
                       ICoreWebView2Controller* controller) -> HRESULT {
            view->creating = false;
            auto it = views_.find(view->pluginId);
            if (it == views_.end() || it->second != view) {
              if (controller) {
                controller->Close();
              }
              return S_OK;
            }
            if (FAILED(result) || !controller) {
              return S_OK;
            }
            view->controller = controller;
            ICoreWebView2* webview = nullptr;
            view->controller->get_CoreWebView2(&webview);
            view->webview.Attach(webview);
            AttachHandlers(view);
            view->ready = true;
            UpdateViewBounds(view);
            if (view->active) {
              view->controller->put_IsVisible(TRUE);
              ShowWindow(view->hwnd, SW_SHOWNA);
            }
            if (!view->loaded && !view->navigating && !view->filePath.empty()) {
              NavigateView(view);
            }
            return S_OK;
          })
          .Get());
}

void WebViewManager::AttachHandlers(const std::shared_ptr<View>& view) {
  if (!view->webview) {
    return;
  }

  EventRegistrationToken token{};
  view->webview->add_NavigationCompleted(
      Microsoft::WRL::Callback<ICoreWebView2NavigationCompletedEventHandler>(
          [this, view](ICoreWebView2*,
                       ICoreWebView2NavigationCompletedEventArgs* args)
              -> HRESULT {
            BOOL success = FALSE;
            if (args) {
              args->get_IsSuccess(&success);
            }
            view->navigating = false;
            view->loaded = success != FALSE;
            if (success && navigationHandler_) {
              navigationHandler_(view->pluginId);
            }
            return S_OK;
          })
          .Get(),
      &token);

  view->webview->add_WebMessageReceived(
      Microsoft::WRL::Callback<ICoreWebView2WebMessageReceivedEventHandler>(
          [this, view](ICoreWebView2*,
                       ICoreWebView2WebMessageReceivedEventArgs* args)
              -> HRESULT {
            LPWSTR raw = nullptr;
            if (args) {
              args->get_WebMessageAsJson(&raw);
            }
            if (raw) {
              HandleWebMessage(view->pluginId, util::WideToUtf8(raw));
              CoTaskMemFree(raw);
            }
            return S_OK;
          })
          .Get(),
      &token);
}

void WebViewManager::NavigateView(const std::shared_ptr<View>& view) {
  if (!view || !view->webview || view->filePath.empty()) {
    return;
  }
  view->navigating = true;
  view->loaded = false;
  const std::wstring url = FileUrl(util::Utf8ToWide(view->filePath));
  view->webview->Navigate(url.c_str());
}

void WebViewManager::Load(const std::string& pluginId,
                          const std::string& filePath) {
  View* view = Find(pluginId);
  if (!view) {
    return;
  }
  view->filePath = filePath;
  if (view->ready && !view->loaded && !view->navigating) {
    auto it = views_.find(pluginId);
    if (it != views_.end()) {
      NavigateView(it->second);
    }
  }
}

bool WebViewManager::IsReady(const std::string& pluginId) const {
  View* view = Find(pluginId);
  return view && view->ready;
}

bool WebViewManager::IsLoaded(const std::string& pluginId) const {
  View* view = Find(pluginId);
  return view && view->loaded;
}

bool WebViewManager::IsNavigating(const std::string& pluginId) const {
  View* view = Find(pluginId);
  return view && view->navigating;
}

void WebViewManager::InjectConfig(const std::string& pluginId,
                                  const std::string& config) {
  View* view = Find(pluginId);
  if (!view || !view->webview) {
    return;
  }

  nlohmann::json message = {{"type", "cuckoo:init"}, {"config", config}};
  PostJson(pluginId, message.dump());

  const std::string literal = nlohmann::json(config).dump();
  const std::string script = "window.__cuckooConfig = " + literal +
                             "; window.dispatchEvent(new "
                             "Event('cuckoo-config-ready'));";
  view->webview->ExecuteScript(util::Utf8ToWide(script).c_str(), nullptr);
}

void WebViewManager::PostJson(const std::string& pluginId,
                              const std::string& messageJson) {
  View* view = Find(pluginId);
  if (!view || !view->webview) {
    return;
  }
  view->webview->PostWebMessageAsJson(util::Utf8ToWide(messageJson).c_str());
}

void WebViewManager::PostSaveResult(const std::string& pluginId, bool ok,
                                    const std::string& error) {
  nlohmann::json message = {{"type", "cuckoo:saved"},
                            {"ok", ok},
                            {"error", ok ? nlohmann::json(nullptr)
                                         : nlohmann::json(error)}};
  PostJson(pluginId, message.dump());
}

void WebViewManager::UpdateViewBounds(const std::shared_ptr<View>& view) {
  if (!view || !view->controller) {
    return;
  }
  const RECT rect = view->bounds;
  const long width = rect.right - rect.left;
  const long height = rect.bottom - rect.top;
  if (width <= 0 || height <= 0) {
    return;
  }
  RECT client{0, 0, width, height};
  view->controller->put_Bounds(client);
  SetWindowPos(view->hwnd, nullptr, rect.left, rect.top, width, height,
               SWP_NOZORDER | SWP_NOACTIVATE);
}

void WebViewManager::SetActive(const std::string& pluginId, RECT bounds) {
  activeId_ = pluginId;
  for (auto& entry : views_) {
    auto& view = entry.second;
    view->active = entry.first == pluginId;
    view->bounds = bounds;
    if (!view->controller) {
      continue;
    }
    if (view->active) {
      UpdateViewBounds(view);
      view->controller->put_IsVisible(TRUE);
      ShowWindow(view->hwnd, SW_SHOWNA);
    } else {
      view->controller->put_IsVisible(FALSE);
      ShowWindow(view->hwnd, SW_HIDE);
    }
  }
}

void WebViewManager::HideAll() {
  activeId_.clear();
  for (auto& entry : views_) {
    auto& view = entry.second;
    view->active = false;
    if (view->controller) {
      view->controller->put_IsVisible(FALSE);
    }
    ShowWindow(view->hwnd, SW_HIDE);
  }
}

void WebViewManager::DisposeAll() {
  for (auto& entry : views_) {
    auto& view = entry.second;
    if (view->controller) {
      view->controller->Close();
      view->controller.Reset();
    }
    view->webview.Reset();
    if (view->hwnd) {
      DestroyWindow(view->hwnd);
      view->hwnd = nullptr;
    }
  }
  views_.clear();
  activeId_.clear();
}

void WebViewManager::HandleWebMessage(const std::string& pluginId,
                                      const std::string& messageJson) {
  if (!messageHandler_) {
    return;
  }
  nlohmann::json parsed =
      nlohmann::json::parse(messageJson, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) {
    return;
  }
  const std::string type = models::JStr(parsed, "type");
  std::string config;
  if (parsed.contains("config") && parsed["config"].is_string()) {
    config = parsed["config"].get<std::string>();
  }
  messageHandler_(pluginId, type, config);
}

}  // namespace ui
