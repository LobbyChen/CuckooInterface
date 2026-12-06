// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "app.h"

#include "models.h"
#include "pages.h"
#include "text_util.h"
#include "theme.h"
#include "webview.h"
#include "widgets.h"

#include <algorithm>
#include <chrono>

namespace ui {
namespace {

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

bool NavItem(const char* label, bool selected) {
  ImGui::PushStyleColor(ImGuiCol_Header,
                        selected ? ToVec4(theme::Accent()) : ImVec4(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ToVec4(theme::FrameBg()));
  ImGui::PushStyleColor(ImGuiCol_HeaderActive, ToVec4(theme::Accent()));
  ImGui::PushStyleColor(ImGuiCol_Text, selected ? ImVec4(1, 1, 1, 1)
                                               : ToVec4(theme::Text()));
  const bool clicked =
      ImGui::Selectable(label, false, ImGuiSelectableFlags_None, ImVec2(0, 38));
  ImGui::PopStyleColor(4);
  return clicked;
}

}  // namespace

App::App() {
  pages_.resize(7);
  pages_[static_cast<int>(PageId::Home)] = std::make_unique<HomePage>(*this);
  pages_[static_cast<int>(PageId::Plugins)] = std::make_unique<PluginsPage>(*this);
  pages_[static_cast<int>(PageId::Config)] = std::make_unique<ConfigPage>(*this);
  pages_[static_cast<int>(PageId::Events)] = std::make_unique<EventsPage>(*this);
  pages_[static_cast<int>(PageId::Logs)] = std::make_unique<LogsPage>(*this);
  pages_[static_cast<int>(PageId::Settings)] = std::make_unique<SettingsPage>(*this);
  pages_[static_cast<int>(PageId::About)] = std::make_unique<AboutPage>(*this);
  configPage_ = static_cast<ConfigPage*>(pages_[static_cast<int>(PageId::Config)].get());
}

App::~App() { Shutdown(); }

void App::Init(HWND hwnd, const std::wstring& corePipe,
               const std::wstring& daemonPipe) {
  hwnd_ = hwnd;

  webview_ = std::make_unique<WebViewManager>();
  webview_->Init(hwnd, util::ExecutableDir() + L"\\temp\\webview2");
  webview_->SetNavigationHandler([this](const std::string& pluginId) {
    if (configPage_) {
      configPage_->OnNavigationCompleted(pluginId);
    }
  });
  webview_->SetMessageHandler(
      [this](const std::string& pluginId, const std::string& type,
             const std::string& config) {
        if (configPage_) {
          configPage_->OnWebMessage(pluginId, type, config);
        }
      });

  theme::Apply(themeValue_, accentValue_);

  Backend().ConfigurePipeNames(corePipe, daemonPipe);
  Backend().Start();

  pages_[current_]->OnShow();
}

void App::Shutdown() {
  if (shutdown_) {
    return;
  }
  shutdown_ = true;
  if (webview_) {
    webview_->DisposeAll();
  }
  Backend().Stop();
}

backend::Client& App::Backend() { return backend::Client::Instance(); }

WebViewManager& App::WebView() { return *webview_; }

ConfigPage* App::ConfigPagePtr() { return configPage_; }

void App::Frame() {
  Backend().DrainUiQueue();
  PumpConnection();
  DrawRoot();
  DrawToasts();
  DrawDialogs();
}

void App::PumpConnection() {
  const double now = ImGui::GetTime();
  if (now - lastProbe_ >= 4.0 && !probeInFlight_) {
    lastProbe_ = now;
    probeInFlight_ = true;
    probeRemaining_ = 2;
    auto done = [this](const backend::Result&) {
      if (--probeRemaining_ <= 0) {
        probeInFlight_ = false;
      }
    };
    Backend().CallCore("getSettingsPanel", backend::json(), done);
    Backend().CallDaemon("ping", backend::json(), done);
  }

  const bool core = Backend().CoreConnected();
  const bool daemon = Backend().DaemonConnected();

  if (core != coreConnected_ || daemon != daemonConnected_) {
    const bool recovered =
        hadSnapshot_ && core && daemon && (!lastCore_ || !lastDaemon_);
    coreConnected_ = core;
    daemonConnected_ = daemon;
    for (auto& page : pages_) {
      page->OnCoreConnection(core);
    }
    if (recovered) {
      Toast("连接已恢复", "Core 和 Daemon 已重新连接。");
    }
  }
  hadSnapshot_ = true;
  lastCore_ = core;
  lastDaemon_ = daemon;

  if (core && daemon && !appearanceApplied_ && !appearancePending_) {
    appearancePending_ = true;
    LoadAppearance();
  }
  if (!core || !daemon) {
    appearanceApplied_ = false;
  }
}

void App::LoadAppearance() {
  Backend().CallCore("getAppearanceSettings", backend::json(),
                     [this](const backend::Result& result) {
                       appearancePending_ = false;
                       appearanceApplied_ = true;
                       if (!result.ok || !result.data.is_object()) {
                         return;
                       }
                       const auto& values = result.data;
                       if (values.contains("theme")) {
                         ApplyTheme(models::ValueToString(values["theme"]));
                       }
                       if (values.contains("accentColor")) {
                         ApplyAccent(models::ValueToString(values["accentColor"]));
                       }
                       if (values.contains("fontScale")) {
                         const auto& scale = values["fontScale"];
                         if (scale.is_number()) {
                           ApplyFontScale(scale.get<float>());
                         } else if (scale.is_string()) {
                           try {
                             ApplyFontScale(std::stof(scale.get<std::string>()));
                           } catch (...) {
                           }
                         }
                       }
                     });
}

void App::Navigate(PageId id) {
  const int next = static_cast<int>(id);
  if (next == current_) {
    return;
  }
  pages_[current_]->OnHide();
  current_ = next;
  pages_[current_]->OnShow();
}

void App::NavigateToPluginConfig(const std::string& pluginId) {
  Navigate(PageId::Config);
  if (configPage_) {
    configPage_->RequestPlugin(pluginId);
  }
}

void App::NavigateToRuntimeConfig(const std::string& kernelId) {
  Navigate(PageId::Config);
  if (configPage_) {
    configPage_->RequestRuntime(kernelId);
  }
}

void App::Toast(const std::string& title, const std::string& message,
                bool error) {
  ToastItem item;
  item.title = title;
  item.message = message;
  item.error = error;
  item.expire = std::chrono::steady_clock::now() + std::chrono::milliseconds(3200);
  toasts_.push_back(std::move(item));
}

void App::Confirm(const std::string& title, const std::string& message,
                  const std::string& primaryText,
                  std::function<void()> onConfirm, bool danger) {
  confirm_.open = true;
  confirm_.title = title;
  confirm_.message = message;
  confirm_.primary = primaryText;
  confirm_.danger = danger;
  confirm_.action = std::move(onConfirm);
}

void App::Message(const std::string& title, const std::string& message) {
  message_.open = true;
  message_.title = title;
  message_.message = message;
}

bool App::ModalOpen() const { return confirm_.open || message_.open; }

void App::ApplyTheme(const std::string& value) {
  themeValue_ = value;
  theme::Apply(themeValue_, accentValue_);
}

void App::ApplyAccent(const std::string& hex) {
  accentValue_ = hex;
  theme::ApplyAccent(hex);
}

void App::ApplyFontScale(float percent) {
  fontScale_ = std::clamp(percent, 50.0f, 200.0f);
  fontReload_ = true;
}

bool App::ConsumeFontReload() {
  const bool reload = fontReload_;
  fontReload_ = false;
  return reload;
}

void App::DrawRoot() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);

  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
  ImGui::Begin("##root", nullptr,
               ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                   ImGuiWindowFlags_NoBringToFrontOnFocus |
                   ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoScrollbar |
                   ImGuiWindowFlags_NoScrollWithMouse);

  DrawSidebar();
  ImGui::SameLine();

  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
  ImGui::BeginChild("##content", ImVec2(0, 0));
  ImGui::PopStyleVar();

  ImGui::BeginChild("##pagearea", ImVec2(0, -50));
  pages_[current_]->Draw();
  ImGui::EndChild();

  DrawConnectionBar();

  ImGui::EndChild();

  ImGui::End();
  ImGui::PopStyleVar(2);
}

void App::DrawSidebar() {
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 14));
  ImGui::BeginChild("##sidebar", ImVec2(214, 0));
  ImGui::PopStyleVar();

  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 8);
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Accent()));
  ImGui::TextUnformatted("CuckooInterface");
  ImGui::PopStyleColor();
  ImGui::Dummy(ImVec2(0, 16));

  struct NavEntry {
    PageId id;
    const char* label;
  };
  const NavEntry mainEntries[] = {
      {PageId::Home, "概览"}, {PageId::Plugins, "插件"}, {PageId::Config, "配置"},
      {PageId::Events, "事件"}, {PageId::Logs, "日志"},
  };
  for (const auto& entry : mainEntries) {
    if (NavItem(entry.label, current_ == static_cast<int>(entry.id))) {
      Navigate(entry.id);
    }
  }

  const float footerHeight = 2 * 38.0f + 32.0f;
  const float remaining = ImGui::GetContentRegionAvail().y - footerHeight;
  if (remaining > 0) {
    ImGui::Dummy(ImVec2(0, remaining));
  }

  const NavEntry footerEntries[] = {{PageId::Settings, "设置"},
                                    {PageId::About, "关于"}};
  for (const auto& entry : footerEntries) {
    if (NavItem(entry.label, current_ == static_cast<int>(entry.id))) {
      Navigate(entry.id);
    }
  }

  ImGui::EndChild();
}

void App::DrawConnectionBar() {
  ImGui::BeginChild("##connectionbar", ImVec2(0, 0));
  const float lineStart = ImGui::GetCursorPosX();
  const float width = ImGui::GetContentRegionAvail().x;
  const float buttonWidth = 80.0f;

  if (!coreConnected_ || !daemonConnected_) {
    const char* title = "";
    std::string message;
    int severity = 2;
    if (!coreConnected_ && !daemonConnected_) {
      title = "后端未连接";
      message = "Core、Daemon 未连接，正在自动重试。";
      severity = 3;
    } else if (!coreConnected_) {
      title = "Core 未连接";
      message = "部分页面暂不可用，恢复连接后会自动刷新。";
    } else {
      title = "Daemon 未连接";
      message = "服务控制暂不可用，恢复连接后会自动重试。";
    }
    const ImU32 color = severity == 3 ? theme::Danger() : theme::Warning();

    ImGui::AlignTextToFramePadding();
    StatusDot(color);
    ImGui::TextUnformatted(title);
    ImGui::SameLine(0, 12);
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(message.c_str());
    ImGui::PopStyleColor();

    ImGui::SameLine(lineStart + width - buttonWidth);
    if (SecondaryButton("重连", ImVec2(buttonWidth, 0))) {
      lastProbe_ = -1e9;
      Toast("正在重连", "正在检查 Core 和 Daemon…");
    }
  } else {
    ImGui::AlignTextToFramePadding();
    StatusDot(theme::Success());
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted("Core 与 Daemon 已连接。");
    ImGui::PopStyleColor();
  }

  ImGui::EndChild();
}

void App::DrawToasts() {
  const auto now = std::chrono::steady_clock::now();
  toasts_.erase(std::remove_if(toasts_.begin(), toasts_.end(),
                              [&](const ToastItem& item) {
                                return item.expire <= now;
                              }),
                toasts_.end());
  if (toasts_.empty()) {
    return;
  }

  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(
      ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - 16,
             viewport->WorkPos.y + viewport->WorkSize.y - 16),
      ImGuiCond_Always, ImVec2(1, 1));
  ImGui::SetNextWindowBgAlpha(0.96f);
  ImGui::Begin("##toasts", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                   ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2, 2));
  for (const auto& toast : toasts_) {
    ImGui::PushStyleColor(ImGuiCol_Text,
                          ToVec4(toast.error ? theme::Danger() : theme::Success()));
    ImGui::TextUnformatted(toast.title.c_str());
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 320);
    ImGui::TextUnformatted(toast.message.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::Separator();
  }
  ImGui::PopStyleVar();

  ImGui::End();
}

void App::DrawDialogs() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  const ImVec2 center = viewport->GetCenter();

  if (confirm_.open && !ImGui::IsPopupOpen("##confirmdialog")) {
    ImGui::OpenPopup("##confirmdialog");
  }
  ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  if (ImGui::BeginPopupModal("##confirmdialog", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::PushFont(theme::FontRegular());
    ImGui::TextUnformatted(confirm_.title.c_str());
    ImGui::PopFont();
    ImGui::Spacing();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 420);
    ImGui::TextUnformatted(confirm_.message.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, 8));

    const bool primary = confirm_.danger
                             ? DangerButton(confirm_.primary.c_str())
                             : PrimaryButton(confirm_.primary.c_str());
    ImGui::SameLine();
    if (ImGui::Button("取消")) {
      confirm_.open = false;
      ImGui::CloseCurrentPopup();
    }
    if (primary) {
      auto action = confirm_.action;
      confirm_.open = false;
      ImGui::CloseCurrentPopup();
      if (action) {
        action();
      }
    }
    ImGui::EndPopup();
  }

  if (message_.open && !ImGui::IsPopupOpen("##messagedialog")) {
    ImGui::OpenPopup("##messagedialog");
  }
  ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
  if (ImGui::BeginPopupModal("##messagedialog", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize)) {
    ImGui::TextUnformatted(message_.title.c_str());
    ImGui::Spacing();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + 460);
    ImGui::TextUnformatted(message_.message.c_str());
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(0, 8));
    if (PrimaryButton("关闭")) {
      message_.open = false;
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }
}

}  // namespace ui
