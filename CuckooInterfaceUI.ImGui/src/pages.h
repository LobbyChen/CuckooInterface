// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "app.h"
#include "models.h"

#include <map>
#include <string>
#include <vector>

namespace ui {

// ===== 概览 =====
class HomePage : public Page {
 public:
  explicit HomePage(App& app) : app_(app) {}
  const char* Name() const override { return "概览"; }
  void OnShow() override;
  void OnCoreConnection(bool connected) override;
  void Draw() override;

 private:
  void Refresh(bool interactive);
  void RenderHeader();
  void RenderFeatures();
  void RenderActivities();
  void RenderService();
  void SetDisconnected();

  App& app_;
  bool loaded_ = false;
  bool loading_ = false;
  double lastAuto_ = -1e9;
  models::SystemOverview overview_;
  std::vector<models::PluginInfo> plugins_;
  std::vector<models::EventRecord> events_;
};

// ===== 插件 =====
class PluginsPage : public Page {
 public:
  explicit PluginsPage(App& app) : app_(app) {}
  const char* Name() const override { return "插件"; }
  void OnShow() override;
  void OnCoreConnection(bool connected) override;
  void Draw() override;

 private:
  void Refresh(bool interactive);
  void InstallPlugin(const std::string& path);
  void RenderInstallDialog();
  std::vector<models::PluginInfo> Filtered() const;

  App& app_;
  bool loading_ = false;
  double lastAuto_ = -1e9;
  std::vector<models::PluginInfo> plugins_;
  std::string search_;
  int typeFilter_ = 0;
  bool installOpen_ = false;
  std::string installPath_;
};

// ===== 配置（插件配置 + 运行时） =====
class ConfigPage : public Page {
 public:
  explicit ConfigPage(App& app) : app_(app) {}
  const char* Name() const override { return "配置"; }
  void OnShow() override;
  void OnHide() override;
  void OnCoreConnection(bool connected) override;
  void Draw() override;

  void RequestPlugin(const std::string& pluginId);
  void RequestRuntime(const std::string& kernelId);

  void OnWebMessage(const std::string& pluginId, const std::string& type,
                    const std::string& config);
  void OnNavigationCompleted(const std::string& pluginId);

 private:
  // 插件配置
  void RefreshPlugins(bool interactive);
  void ShowPluginConfig(const std::string& pluginId);
  void SetEmptyState(const std::string& title, const std::string& description);
  void DrawPluginsSection();
  void HandleSaveConfig(const std::string& pluginId,
                        const std::string& submitted);

  // 运行时
  void DrawRuntimesSection();
  void RefreshRuntimes(bool silent);
  void SelectRuntime(const std::string& kernelId);
  void LoadRuntimeDetail(const std::string& kernelId);
  void LoadSelectionPanel(const std::string& kernelId, bool refresh);
  void LoadRuntimeSettingsPanel(const std::string& kernelId);
  void LoadRuntimeOperations(const std::string& kernelId);
  void LoadRuntimeState(const std::string& kernelId);
  void ApplyRuntimeSetting(const std::string& key, const models::json& value);
  void InvokeOperation(const models::RuntimeOperation& operation);
  void HandleSelectionAction(const models::SettingAction& action,
                             const std::string& key);
  void ApplyRuntimeSelection(const std::string& key);
  void RestartCore();
  void SetRuntimeDisconnected();

  models::RuntimeInfo* SelectedRuntime();
  const models::RuntimeInfo* SelectedRuntime() const;

  App& app_;

  bool showRuntimes_ = false;

  // 插件配置
  bool pluginsLoading_ = false;
  double lastPluginRefresh_ = -1e9;
  std::vector<models::PluginInfo> configurablePlugins_;
  std::string currentPluginId_;
  std::string pendingPluginId_;
  std::string pendingKernelId_;
  int configLoadVersion_ = 0;
  std::map<std::string, std::string> pluginConfigs_;
  std::map<std::string, std::string> pluginPages_;
  std::string emptyTitle_ = "请选择左侧插件";
  std::string emptyDescription_ = "从左侧列表选择一个插件以查看其配置项";

  // 运行时
  bool runtimesLoading_ = false;
  double lastRuntimeRefresh_ = -1e9;
  std::vector<models::RuntimeInfo> runtimes_;
  std::string selectedKernelId_;
  int runtimeRequestId_ = 0;
  models::SettingPanel selectionPanel_;
  std::map<std::string, models::json> selectionValues_;
  std::map<std::string, std::vector<std::string>> selectionExtraOptions_;
  models::SettingPanel runtimeSettings_;
  std::map<std::string, models::json> runtimeSettingValues_;
  std::vector<models::RuntimeOperation> runtimeOperations_;
  std::string runtimeStateText_;
};

// ===== 事件 =====
class EventsPage : public Page {
 public:
  explicit EventsPage(App& app) : app_(app) {}
  const char* Name() const override { return "事件"; }
  void OnShow() override;
  void OnCoreConnection(bool connected) override;
  void Draw() override;

 private:
  void Refresh(bool interactive);
  void RenderTable();
  void RenderPagination();
  void RenderRegisteredDialog();
  void RenderPublishDialog();
  void Publish(const std::string& name, const std::string& payload);

  App& app_;
  bool loading_ = false;
  double lastAuto_ = -1e9;
  std::vector<models::EventRecord> events_;
  std::vector<models::RegisteredEvent> registered_;
  std::vector<models::EventOption> options_;
  int page_ = 1;
  bool registeredOpen_ = false;
  bool publishOpen_ = false;
  std::string publishName_;
  std::string publishPayload_ = "{}";
};

// ===== 日志 =====
class LogsPage : public Page {
 public:
  explicit LogsPage(App& app) : app_(app) {}
  const char* Name() const override { return "日志"; }
  void OnShow() override;
  void OnCoreConnection(bool connected) override;
  void Draw() override;

 private:
  void Refresh(bool interactive);
  std::vector<models::LogEntry> Filtered() const;
  void RenderTable(const std::vector<models::LogEntry>& items);
  void RenderPagination(int total);
  void Export(const std::vector<models::LogEntry>& items);

  App& app_;
  bool loading_ = false;
  double lastAuto_ = -1e9;
  std::vector<models::LogEntry> logs_;
  std::string search_;
  int levelFilter_ = 0;  // 0 all, 1 DEBUG, 2 INFO, 3 WARN, 4 ERROR
  int page_ = 1;
};

// ===== 设置 =====
class SettingsPage : public Page {
 public:
  explicit SettingsPage(App& app) : app_(app) {}
  const char* Name() const override { return "设置"; }
  void OnShow() override;
  void OnCoreConnection(bool connected) override;
  void Draw() override;

 private:
  void Refresh();
  models::SettingPage BuildAppearancePage();
  void MarkDirty();
  void Save();
  void HandleAction(const models::Setting& setting,
                    const models::SettingAction& action);

  App& app_;
  bool loading_ = false;
  std::vector<models::SettingPage> pages_;
  std::string selectedKey_;
  std::map<std::string, models::json> values_;
  std::map<std::string, models::json> initial_;
  bool dirty_ = false;
};

// ===== 关于 =====
class AboutPage : public Page {
 public:
  explicit AboutPage(App& app) : app_(app) {}
  const char* Name() const override { return "关于"; }
  void Draw() override;

 private:
  App& app_;
};

}  // namespace ui
