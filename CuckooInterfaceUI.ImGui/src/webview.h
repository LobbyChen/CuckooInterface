// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <windows.h>

// WebView2.h relies on `interface`/COM macros provided via basetyps.h,
// which WIN32_LEAN_AND_MEAN excludes from windows.h. objbase.h pulls them in.
#include <objbase.h>

#include <WebView2.h>
#include <wrl/client.h>

#include <functional>
#include <map>
#include <memory>
#include <string>

namespace ui {

// 管理插件配置页所使用的 WebView2 实例。
//
// 每个插件独享一个 WebView2，按插件 ID 缓存；WebView2 作为一个子窗口
// 覆盖在 ImGui 绘制的指定区域内。宿主与配置页的通信协议见仓库根目录
// 的 config.md：
//   - 宿主 -> 页面: {"type":"cuckoo:init","config":"..."} + window.__cuckooConfig
//   - 页面 -> 宿主: {"type":"cuckoo:saveConfig","config":"..."}
//   - 页面 -> 宿主: {"type":"cuckoo:getConfig"}
//   - 宿主 -> 页面: {"type":"cuckoo:saved","ok":true|false,"error":"..."}
class WebViewManager {
 public:
  using NavigationHandler = std::function<void(const std::string& pluginId)>;
  using MessageHandler =
      std::function<void(const std::string& pluginId, const std::string& type,
                         const std::string& config)>;

  WebViewManager() = default;
  ~WebViewManager();

  WebViewManager(const WebViewManager&) = delete;
  WebViewManager& operator=(const WebViewManager&) = delete;

  void Init(HWND parent, std::wstring userDataDir);

  void SetNavigationHandler(NavigationHandler handler);
  void SetMessageHandler(MessageHandler handler);

  // 创建（或复用）插件对应的 WebView2 子窗口。
  bool EnsureView(const std::string& pluginId);

  // 导航到配置页 HTML。
  void Load(const std::string& pluginId, const std::string& filePath);

  bool IsReady(const std::string& pluginId) const;
  bool IsLoaded(const std::string& pluginId) const;
  bool IsNavigating(const std::string& pluginId) const;

  // 下发配置：cuckoo:init 消息 + window.__cuckooConfig 注入。
  void InjectConfig(const std::string& pluginId, const std::string& config);
  void PostJson(const std::string& pluginId, const std::string& messageJson);
  void PostSaveResult(const std::string& pluginId, bool ok,
                      const std::string& error);

  // 显示指定插件的 WebView2，并把它放到 bounds 指定的区域（主窗口客户区坐标）。
  void SetActive(const std::string& pluginId, RECT bounds);
  void HideAll();
  void DisposeAll();

 private:
  struct View;

  View* Find(const std::string& pluginId) const;
  void EnsureEnvironment();
  void CreateController(const std::shared_ptr<View>& view);
  void NavigateView(const std::shared_ptr<View>& view);
  void AttachHandlers(const std::shared_ptr<View>& view);
  void UpdateViewBounds(const std::shared_ptr<View>& view);
  void HandleWebMessage(const std::string& pluginId,
                        const std::string& messageJson);

  HWND parent_ = nullptr;
  std::wstring userDataDir_;
  Microsoft::WRL::ComPtr<ICoreWebView2Environment> environment_;
  bool environmentCreating_ = false;
  std::map<std::string, std::shared_ptr<View>> views_;
  std::string activeId_;
  NavigationHandler navigationHandler_;
  MessageHandler messageHandler_;
};

}  // namespace ui
