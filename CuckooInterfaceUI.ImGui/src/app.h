// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "backend.h"
#include "imgui.h"

#include <windows.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ui {

class WebViewManager;
class ConfigPage;

enum class PageId { Home, Plugins, Config, Events, Logs, Settings, About };

class Page {
 public:
  virtual ~Page() = default;
  virtual const char* Name() const = 0;
  virtual void OnShow() {}
  virtual void OnHide() {}
  virtual void OnCoreConnection(bool connected) {}
  virtual void Draw() = 0;
};

struct ToastItem {
  std::string title;
  std::string message;
  bool error = false;
  std::chrono::steady_clock::time_point expire;
};

class App {
 public:
  App();
  ~App();

  void Init(HWND hwnd, const std::wstring& corePipe,
            const std::wstring& daemonPipe);
  void Frame();
  void Shutdown();

  backend::Client& Backend();
  WebViewManager& WebView();
  ConfigPage* ConfigPagePtr();

  void Navigate(PageId id);
  void NavigateToPluginConfig(const std::string& pluginId);
  void NavigateToRuntimeConfig(const std::string& kernelId);
  PageId Current() const { return static_cast<PageId>(current_); }

  void Toast(const std::string& title, const std::string& message,
             bool error = false);
  void Confirm(const std::string& title, const std::string& message,
               const std::string& primaryText, std::function<void()> onConfirm,
               bool danger = false);
  void Message(const std::string& title, const std::string& message);
  bool ModalOpen() const;

  HWND WindowHandle() const { return hwnd_; }

  // 外观设置
  void ApplyTheme(const std::string& value);
  void ApplyAccent(const std::string& hex);
  void ApplyFontScale(float percent);
  const std::string& ThemeValue() const { return themeValue_; }
  const std::string& AccentValue() const { return accentValue_; }
  float FontScale() const { return fontScale_; }
  bool ConsumeFontReload();

 private:
  struct ConfirmState {
    bool open = false;
    std::string title;
    std::string message;
    std::string primary;
    bool danger = false;
    std::function<void()> action;
  };
  struct MessageState {
    bool open = false;
    std::string title;
    std::string message;
  };

  void DrawRoot();
  void DrawSidebar();
  void DrawConnectionBar();
  void DrawToasts();
  void DrawDialogs();
  void PumpConnection();
  void LoadAppearance();

  HWND hwnd_ = nullptr;
  bool shutdown_ = false;

  std::unique_ptr<WebViewManager> webview_;
  ConfigPage* configPage_ = nullptr;
  std::vector<std::unique_ptr<Page>> pages_;
  int current_ = 0;

  bool coreConnected_ = false;
  bool daemonConnected_ = false;
  bool hadSnapshot_ = false;
  bool lastCore_ = false;
  bool lastDaemon_ = false;
  bool appearanceApplied_ = false;
  bool appearancePending_ = false;
  bool probeInFlight_ = false;
  int probeRemaining_ = 0;
  double lastProbe_ = -1e9;

  std::string themeValue_ = "system";
  std::string accentValue_ = "#0078D4";
  float fontScale_ = 100.0f;
  bool fontReload_ = true;

  ConfirmState confirm_;
  MessageState message_;
  std::vector<ToastItem> toasts_;
};

}  // namespace ui
