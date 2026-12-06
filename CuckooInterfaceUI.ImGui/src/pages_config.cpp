// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "pages.h"

#include "backend.h"
#include "config_merge.h"
#include "models.h"
#include "text_util.h"
#include "theme.h"
#include "webview.h"
#include "widgets.h"

#include <algorithm>
#include <cfloat>
#include <filesystem>
#include <string>
#include <vector>

namespace ui {
namespace {

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

bool FileExists(const std::string& path) {
  std::error_code ec;
  return std::filesystem::is_regular_file(
      std::filesystem::path(util::Utf8ToWide(path)), ec);
}

void TextSecondary(const std::string& text) {
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopStyleColor();
}

void MetaRow(const char* label, const std::string& value) {
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::TextUnformatted(label);
  ImGui::PopStyleColor();
  ImGui::TableNextColumn();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(value.c_str());
  ImGui::PopTextWrapPos();
}

const models::Setting* FindSetting(const models::SettingPanel& panel,
                                   const std::string& key) {
  for (const auto& page : panel.pages) {
    for (const auto& section : page.sections) {
      for (const auto& setting : section.settings) {
        if (setting.key == key) {
          return &setting;
        }
      }
    }
  }
  return nullptr;
}

}  // namespace

// ===== 页面生命周期 =====

void ConfigPage::OnShow() {
  if (showRuntimes_) {
    RefreshRuntimes(false);
  } else {
    RefreshPlugins(true);
  }
}

void ConfigPage::OnHide() {
  app_.WebView().HideAll();
  app_.WebView().DisposeAll();
  currentPluginId_.clear();
  ++configLoadVersion_;
}

void ConfigPage::OnCoreConnection(bool connected) {
  if (connected) {
    if (showRuntimes_) {
      RefreshRuntimes(false);
    } else {
      RefreshPlugins(false);
    }
  } else {
    app_.WebView().HideAll();
    currentPluginId_.clear();
    SetEmptyState("Core 未连接", "等待后端恢复后会自动重新加载配置内容。");
  }
}

void ConfigPage::RequestPlugin(const std::string& pluginId) {
  pendingPluginId_ = pluginId;
  showRuntimes_ = false;
}

void ConfigPage::RequestRuntime(const std::string& kernelId) {
  pendingKernelId_ = kernelId;
  showRuntimes_ = true;
}

void ConfigPage::Draw() {
  if (!pendingPluginId_.empty()) {
    showRuntimes_ = false;
    RefreshPlugins(true);
  }
  if (!pendingKernelId_.empty()) {
    showRuntimes_ = true;
    RefreshRuntimes(false);
  }

  ImGui::BeginChild("##configpage", ImVec2(0, 0));

  const float lineStart = ImGui::GetCursorPosX();
  const float fullWidth = ImGui::GetContentRegionAvail().x;
  ImGui::PushFont(theme::FontTitle());
  ImGui::TextUnformatted("配置");
  ImGui::PopFont();

  const float refreshWidth = 64.0f;
  ImGui::SameLine(lineStart + fullWidth - refreshWidth);
  if (SecondaryButton("刷新", ImVec2(refreshWidth, 0))) {
    if (showRuntimes_) {
      RefreshRuntimes(false);
      if (!selectedKernelId_.empty()) {
        LoadRuntimeDetail(selectedKernelId_);
      }
    } else {
      RefreshPlugins(true);
    }
  }

  ImGui::Dummy(ImVec2(0, 6));

  const bool pluginsTab = !showRuntimes_;
  if (pluginsTab ? PrimaryButton("插件配置") : SecondaryButton("插件配置")) {
    showRuntimes_ = false;
  }
  ImGui::SameLine();
  if (pluginsTab ? SecondaryButton("运行时") : PrimaryButton("运行时")) {
    showRuntimes_ = true;
    if (runtimes_.empty()) {
      RefreshRuntimes(false);
    }
  }

  ImGui::Dummy(ImVec2(0, 10));

  if (showRuntimes_) {
    DrawRuntimesSection();
  } else {
    DrawPluginsSection();
  }

  ImGui::EndChild();
}

// ===== 插件配�� =====

void ConfigPage::RefreshPlugins(bool interactive) {
  if (pluginsLoading_ || !app_.Backend().CoreConnected()) {
    return;
  }
  pluginsLoading_ = true;

  app_.Backend().CallCore(
      "getPlugins", models::json(),
      [this, interactive](const backend::Result& result) {
        pluginsLoading_ = false;
        if (!result.ok) {
          if (!result.connectionError && interactive) {
            app_.Toast("加载插件失败", result.error, true);
          }
          return;
        }

        std::vector<models::PluginInfo> list;
        for (const auto& plugin : models::ParsePlugins(result.data)) {
          if (plugin.type != "kernel" && plugin.hasConfigPage) {
            list.push_back(plugin);
          }
        }

        const std::string pending = pendingPluginId_;
        pendingPluginId_.clear();
        const std::string keep = pending.empty() ? currentPluginId_ : pending;
        configurablePlugins_ = list;

        std::string target = keep;
        const bool exists =
            std::any_of(list.begin(), list.end(),
                        [&target](const models::PluginInfo& plugin) {
                          return plugin.id == target;
                        });
        if (!exists && !list.empty()) {
          target = list.front().id;
        }

        if (target.empty()) {
          currentPluginId_.clear();
          SetEmptyState("暂无可配置插件",
                        "Core 当前没有返回任何提供配置页面的 Base / Active 插件。");
          app_.WebView().HideAll();
          return;
        }

        if (target != currentPluginId_) {
          ShowPluginConfig(target);
        }
      });
}

void ConfigPage::SetEmptyState(const std::string& title,
                               const std::string& description) {
  emptyTitle_ = title;
  emptyDescription_ = description;
}

void ConfigPage::ShowPluginConfig(const std::string& pluginId) {
  currentPluginId_ = pluginId;
  const int version = ++configLoadVersion_;
  app_.WebView().HideAll();

  app_.Backend().CallCore(
      "getPluginConfig", {{"id", pluginId}},
      [this, pluginId, version](const backend::Result& result) {
        if (version != configLoadVersion_) {
          return;
        }
        if (!result.ok) {
          if (result.connectionError) {
            SetEmptyState("Core 未连接", "等待后端恢复后会自动重新加载配置内容。");
          } else {
            SetEmptyState("配置页面加载失败", result.error);
          }
          return;
        }

        const auto config = models::ParsePluginConfig(result.data);
        if (!config.HasConfigPage()) {
          SetEmptyState("该插件未提供配置页面",
                        "请在插件的 META-INF.json 中声明 config_page，指向插件目录内的 HTML 文件。");
          return;
        }
        if (!FileExists(config.configPage)) {
          SetEmptyState("配置页面不存在",
                        "找不到配置页文件：" + config.configPage);
          return;
        }

        pluginConfigs_[pluginId] = config.config;
        pluginPages_[pluginId] = config.configPage;

        if (!app_.WebView().EnsureView(pluginId)) {
          SetEmptyState("无法加载配置页面", "WebView2 初始化失败。");
          return;
        }

        SetEmptyState("正在加载配置页面", "首次打开需要初始化 WebView2…");
        if (app_.WebView().IsLoaded(pluginId)) {
          app_.WebView().InjectConfig(pluginId, config.config);
        } else if (!app_.WebView().IsNavigating(pluginId)) {
          app_.WebView().Load(pluginId, config.configPage);
        }
      });
}

void ConfigPage::OnNavigationCompleted(const std::string& pluginId) {
  if (pluginId != currentPluginId_) {
    return;
  }
  auto it = pluginConfigs_.find(pluginId);
  if (it == pluginConfigs_.end()) {
    return;
  }
  app_.WebView().InjectConfig(pluginId, it->second);
}

void ConfigPage::OnWebMessage(const std::string& pluginId,
                              const std::string& type,
                              const std::string& config) {
  if (type == "cuckoo:getConfig") {
    app_.Backend().CallCore(
        "getPluginConfig", {{"id", pluginId}},
        [this, pluginId](const backend::Result& result) {
          if (!result.ok) {
            return;
          }
          const auto latest = models::ParsePluginConfig(result.data);
          pluginConfigs_[pluginId] = latest.config;
          models::json message = {{"type", "cuckoo:config"},
                                  {"config", latest.config}};
          app_.WebView().PostJson(pluginId, message.dump());
        });
  } else if (type == "cuckoo:saveConfig") {
    HandleSaveConfig(pluginId, config);
  }
}

void ConfigPage::HandleSaveConfig(const std::string& pluginId,
                                  const std::string& submitted) {
  app_.Backend().CallCore(
      "getPluginConfig", {{"id", pluginId}},
      [this, pluginId, submitted](const backend::Result& latestResult) {
        if (!latestResult.ok) {
          app_.WebView().PostSaveResult(pluginId, false, latestResult.error);
          return;
        }
        const auto latest = models::ParsePluginConfig(latestResult.data);
        const std::string merged =
            config_merge::MergeConfigPageUpdate(latest.config, submitted);

        auto it = pluginConfigs_.find(pluginId);
        if (it != pluginConfigs_.end() && merged == it->second) {
          app_.WebView().PostSaveResult(pluginId, true, "");
          return;
        }

        app_.Backend().CallCore(
            "savePluginConfig", {{"id", pluginId}, {"config", merged}},
            [this, pluginId, merged](const backend::Result& saved) {
              const bool ok =
                  saved.ok && saved.data.is_boolean() && saved.data.get<bool>();
              if (ok) {
                pluginConfigs_[pluginId] = merged;
              }
              app_.WebView().PostSaveResult(
                  pluginId, ok,
                  ok ? "" : (saved.ok ? "Core 未确认保存结果" : saved.error));
            });
      });
}

void ConfigPage::DrawPluginsSection() {
  if (app_.Backend().CoreConnected() &&
      ImGui::GetTime() - lastPluginRefresh_ >= 1.0) {
    lastPluginRefresh_ = ImGui::GetTime();
    RefreshPlugins(false);
  }

  const float leftWidth = 300.0f;
  const float spacing = 14.0f;

  ImGui::BeginChild("##configleft", ImVec2(leftWidth, 0));
  CardBegin("##pluginlistcard", ImVec2(0, 0), 0, 12);
  ImGui::TextUnformatted("插件列表");
  ImGui::Dummy(ImVec2(0, 6));
  ImGui::BeginChild("##pluginlist", ImVec2(0, 0));
  for (const auto& plugin : configurablePlugins_) {
    ImGui::PushID(plugin.id.c_str());
    const bool selected = plugin.id == currentPluginId_;
    if (ImGui::Selectable(plugin.name.c_str(), selected,
                          ImGuiSelectableFlags_None, ImVec2(0, 30))) {
      if (!selected) {
        ShowPluginConfig(plugin.id);
      }
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
    ImGui::TextUnformatted(models::PluginTypeText(plugin.type).c_str());
    ImGui::PopStyleColor();
    ImGui::PopID();
  }
  if (configurablePlugins_.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(app_.Backend().CoreConnected()
                               ? "没有可配置的插件。"
                               : "Core 未连接。");
    ImGui::PopStyleColor();
  }
  ImGui::EndChild();
  CardEnd();
  ImGui::EndChild();

  ImGui::SameLine(0, spacing);

  ImGui::BeginChild("##configright", ImVec2(0, 0));
  CardBegin("##configviewcard", ImVec2(0, 0), 0, 18);

  std::string pluginName = "请选择左侧插件";
  std::string pluginDescription = "从左侧列表选择一个插件以查看其配置项";
  for (const auto& plugin : configurablePlugins_) {
    if (plugin.id == currentPluginId_) {
      pluginName = plugin.name;
      pluginDescription = plugin.description.empty()
                              ? "该插件未提供描述。"
                              : plugin.description;
      break;
    }
  }
  ImGui::TextUnformatted(pluginName.c_str());
  TextSecondary(pluginDescription);
  ImGui::Dummy(ImVec2(0, 8));
  ImGui::Separator();
  ImGui::Dummy(ImVec2(0, 8));

  ImGui::BeginChild("##webhost", ImVec2(0, 0));
  const ImVec2 avail = ImGui::GetContentRegionAvail();
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool canShow =
      !currentPluginId_.empty() &&
      app_.WebView().IsLoaded(currentPluginId_) && !app_.ModalOpen() &&
      avail.x > 10 && avail.y > 10;

  if (canShow) {
    RECT rect{static_cast<LONG>(pos.x), static_cast<LONG>(pos.y),
              static_cast<LONG>(pos.x + avail.x),
              static_cast<LONG>(pos.y + avail.y)};
    app_.WebView().SetActive(currentPluginId_, rect);
    ImGui::Dummy(avail);
  } else {
    app_.WebView().HideAll();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(emptyTitle_.c_str());
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(emptyDescription_.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
  }
  ImGui::EndChild();

  CardEnd();
  ImGui::EndChild();
}

// ===== 运行时 =====

models::RuntimeInfo* ConfigPage::SelectedRuntime() {
  for (auto& runtime : runtimes_) {
    if (runtime.kernelId == selectedKernelId_) {
      return &runtime;
    }
  }
  return nullptr;
}

const models::RuntimeInfo* ConfigPage::SelectedRuntime() const {
  for (const auto& runtime : runtimes_) {
    if (runtime.kernelId == selectedKernelId_) {
      return &runtime;
    }
  }
  return nullptr;
}

void ConfigPage::RefreshRuntimes(bool silent) {
  if (runtimesLoading_ || !app_.Backend().CoreConnected()) {
    return;
  }
  runtimesLoading_ = true;

  app_.Backend().CallCore(
      "getRuntimes", models::json(),
      [this, silent](const backend::Result& result) {
        runtimesLoading_ = false;
        if (!result.ok) {
          if (!result.connectionError && !silent) {
            app_.Toast("加载运行时失败", result.error, true);
          }
          return;
        }

        const auto list = models::ParseRuntimes(result.data);
        std::string previous;
        for (const auto& runtime : runtimes_) {
          previous += runtime.Signature() + "|";
        }
        std::string next;
        for (const auto& runtime : list) {
          next += runtime.Signature() + "|";
        }
        runtimes_ = list;

        if (!pendingKernelId_.empty()) {
          for (const auto& runtime : runtimes_) {
            if (runtime.kernelId == pendingKernelId_) {
              selectedKernelId_ = runtime.kernelId;
              pendingKernelId_.clear();
              LoadRuntimeDetail(selectedKernelId_);
              return;
            }
          }
        }

        if (selectedKernelId_.empty() || SelectedRuntime() == nullptr) {
          selectedKernelId_ = runtimes_.empty() ? "" : runtimes_.front().kernelId;
          if (!selectedKernelId_.empty()) {
            LoadRuntimeDetail(selectedKernelId_);
          }
        } else if (previous != next) {
          LoadRuntimeDetail(selectedKernelId_);
        }
      });
}

void ConfigPage::SelectRuntime(const std::string& kernelId) {
  if (kernelId == selectedKernelId_) {
    return;
  }
  selectedKernelId_ = kernelId;
  LoadRuntimeDetail(kernelId);
}

void ConfigPage::LoadRuntimeDetail(const std::string& kernelId) {
  if (kernelId.empty()) {
    return;
  }
  const int requestId = ++runtimeRequestId_;

  app_.Backend().Submit([this, kernelId, requestId](backend::Client& client) {
    backend::Result selection = client.InvokeSync(
        false, "getRuntimeSelectionPanel",
        {{"kernelId", kernelId}, {"refresh", false}});
    backend::Result settings =
        selection.connectionError
            ? backend::Result{}
            : client.InvokeSync(false, "getRuntimeSettingsPanel",
                                {{"kernelId", kernelId}});
    backend::Result operations =
        settings.connectionError
            ? backend::Result{}
            : client.InvokeSync(false, "getRuntimeOperations",
                                {{"kernelId", kernelId}});
    backend::Result state =
        operations.connectionError
            ? backend::Result{}
            : client.InvokeSync(false, "getRuntimeState",
                                {{"kernelId", kernelId}});

    app_.Backend().Post([this, requestId, selection, settings, operations,
                         state] {
      if (requestId != runtimeRequestId_) {
        return;
      }
      if (selection.ok) {
        selectionPanel_ = models::ParseSettingPanel(selection.data);
        selectionValues_.clear();
        for (const auto& page : selectionPanel_.pages) {
          for (const auto& section : page.sections) {
            for (const auto& setting : section.settings) {
              selectionValues_[setting.key] = setting.value;
            }
          }
        }
      }
      if (settings.ok) {
        runtimeSettings_ = models::ParseSettingPanel(settings.data);
        runtimeSettingValues_.clear();
        for (const auto& page : runtimeSettings_.pages) {
          for (const auto& section : page.sections) {
            for (const auto& setting : section.settings) {
              runtimeSettingValues_[setting.key] = setting.value;
            }
          }
        }
      }
      if (operations.ok) {
        runtimeOperations_ = models::ParseRuntimeOperations(operations.data);
      }
      if (state.ok) {
        runtimeStateText_ =
            state.data.is_string() ? state.data.get<std::string>()
                                   : state.data.dump(2);
      }
    });
  });
}

void ConfigPage::LoadSelectionPanel(const std::string& kernelId,
                                    bool refresh) {
  const int requestId = runtimeRequestId_;
  app_.Backend().CallCore(
      "getRuntimeSelectionPanel",
      {{"kernelId", kernelId}, {"refresh", refresh}},
      [this, requestId](const backend::Result& result) {
        if (requestId != runtimeRequestId_) {
          return;
        }
        if (!result.ok) {
          app_.Toast("读取运行时选择信息失败", result.error, true);
          return;
        }
        selectionPanel_ = models::ParseSettingPanel(result.data);
        selectionValues_.clear();
        for (const auto& page : selectionPanel_.pages) {
          for (const auto& section : page.sections) {
            for (const auto& setting : section.settings) {
              selectionValues_[setting.key] = setting.value;
            }
          }
        }
      });
}

void ConfigPage::LoadRuntimeSettingsPanel(const std::string& kernelId) {
  const int requestId = runtimeRequestId_;
  app_.Backend().CallCore(
      "getRuntimeSettingsPanel", {{"kernelId", kernelId}},
      [this, requestId](const backend::Result& result) {
        if (requestId != runtimeRequestId_) {
          return;
        }
        if (!result.ok) {
          return;
        }
        runtimeSettings_ = models::ParseSettingPanel(result.data);
        runtimeSettingValues_.clear();
        for (const auto& page : runtimeSettings_.pages) {
          for (const auto& section : page.sections) {
            for (const auto& setting : section.settings) {
              runtimeSettingValues_[setting.key] = setting.value;
            }
          }
        }
      });
}

void ConfigPage::LoadRuntimeState(const std::string& kernelId) {
  const int requestId = runtimeRequestId_;
  app_.Backend().CallCore(
      "getRuntimeState", {{"kernelId", kernelId}},
      [this, requestId](const backend::Result& result) {
        if (requestId != runtimeRequestId_) {
          return;
        }
        if (!result.ok) {
          runtimeStateText_ = "读取运行时状态失败：" + result.error;
          return;
        }
        runtimeStateText_ = result.data.is_string()
                                ? result.data.get<std::string>()
                                : result.data.dump(2);
      });
}

void ConfigPage::ApplyRuntimeSetting(const std::string& key,
                                     const models::json& value) {
  if (selectedKernelId_.empty()) {
    return;
  }
  app_.Backend().CallCore(
      "setRuntimeSetting",
      {{"kernelId", selectedKernelId_}, {"key", key}, {"value", value}},
      [this, key](const backend::Result& result) {
        if (!result.ok) {
          app_.Toast("更新运行时设置失败", result.error, true);
          LoadRuntimeSettingsPanel(selectedKernelId_);
          return;
        }
        if (result.data.is_object() && result.data.contains("ok") &&
            result.data["ok"].is_boolean() && !result.data["ok"].get<bool>()) {
          app_.Toast("更新运行时设置失败",
                     models::JStr(result.data, "error", "Kernel 拒绝了该设置"),
                     true);
          LoadRuntimeSettingsPanel(selectedKernelId_);
          return;
        }
        app_.Toast("运行时设置已应用", key);
        LoadRuntimeState(selectedKernelId_);
      });
}

void ConfigPage::InvokeOperation(const models::RuntimeOperation& operation) {
  if (selectedKernelId_.empty()) {
    return;
  }
  app_.Backend().CallCore(
      "invokeRuntimeOperation",
      {{"kernelId", selectedKernelId_},
       {"operationId", operation.id},
       {"request", models::json::object()}},
      [this, operation](const backend::Result& result) {
        if (!result.ok) {
          app_.Toast("执行运行时操作失败", result.error, true);
          return;
        }
        if (result.data.is_object() && result.data.contains("ok") &&
            result.data["ok"].is_boolean() &&
            !result.data["ok"].get<bool>()) {
          app_.Toast("执行运行时操作失败",
                     models::JStr(result.data, "error", "Kernel 返回失败结果"),
                     true);
          return;
        }
        app_.Toast("操作完成", operation.name.empty() ? operation.id
                                                        : operation.name);
        LoadRuntimeState(selectedKernelId_);
        RefreshRuntimes(true);
      });
}

void ConfigPage::HandleSelectionAction(const models::SettingAction& action,
                                       const std::string& key) {
  if (action.type == "refresh-runtime") {
    LoadSelectionPanel(selectedKernelId_, true);
    return;
  }
  if (action.type == "browse-runtime") {
    const std::string picked = PickFolder(
        app_.WindowHandle(), models::ValueToString(selectionValues_[key]));
    if (!picked.empty()) {
      auto& extras = selectionExtraOptions_[key];
      if (std::find(extras.begin(), extras.end(), picked) == extras.end()) {
        extras.push_back(picked);
      }
      selectionValues_[key] = picked;
    }
    return;
  }
  if (action.type == "apply-runtime") {
    ApplyRuntimeSelection(key);
    return;
  }
  if (action.type == "browse-directory") {
    const std::string picked = PickFolder(
        app_.WindowHandle(), models::ValueToString(selectionValues_[key]));
    if (!picked.empty()) {
      selectionValues_[key] = picked;
    }
    return;
  }
  if (action.type == "browse-file") {
    const std::string picked =
        OpenFileDialog(app_.WindowHandle(), {{L"所有文件", L"*.*"}});
    if (!picked.empty()) {
      selectionValues_[key] = picked;
    }
    return;
  }
  if (action.type == "reset") {
    if (const models::Setting* setting = FindSetting(selectionPanel_, key)) {
      selectionValues_[key] = setting->defaultValue;
    }
    return;
  }
}

void ConfigPage::ApplyRuntimeSelection(const std::string& key) {
  if (selectedKernelId_.empty()) {
    return;
  }
  const std::string kernelId = selectedKernelId_;
  const std::string home = models::ValueToString(selectionValues_[key]);

  app_.Backend().CallCore(
      "selectRuntime", {{"kernelId", kernelId}, {"home", home}},
      [this, kernelId, home](const backend::Result& result) {
        if (!result.ok) {
          app_.Toast("应用运行时选择失败", result.error, true);
          return;
        }
        if (!models::JBool(result.data, "ok")) {
          app_.Toast("应用运行时选择失败", "Core 未确认运行时选择", true);
          return;
        }

        LoadSelectionPanel(kernelId, true);
        RefreshRuntimes(true);

        const bool requiresRestart =
            models::JBool(result.data, "requiresRestart");
        if (!requiresRestart) {
          app_.Toast("运行时选择未变化",
                     home.empty() ? "自动探测" : home);
          return;
        }

        app_.Confirm(
            "应用运行时",
            "Python 运行时已设置为：\n" +
                (home.empty() ? std::string("自动探测") : home) +
                "\n\n是否立即重启 Core 以应用？",
            "重启并应用", [this] { RestartCore(); });
      });
}

void ConfigPage::RestartCore() {
  app_.Confirm("重启 Core",
               "重启 Core 会中止当前插件运行，并在启动后应用新的运行时选择。确定继续吗？",
               "重启", [this] {
                 app_.Backend().CallDaemon(
                     "restartCore", models::json(),
                     [this](const backend::Result& result) {
                       if (!result.ok) {
                         app_.Toast("重启 Core 失败", result.error, true);
                       } else {
                         app_.Toast("正在重启 Core",
                                    "运行时会重新加载，请稍候…");
                       }
                     });
               });
}

void ConfigPage::SetRuntimeDisconnected() {
  ++runtimeRequestId_;
  runtimes_.clear();
  selectedKernelId_.clear();
  selectionPanel_ = models::SettingPanel{};
  selectionValues_.clear();
  runtimeSettings_ = models::SettingPanel{};
  runtimeSettingValues_.clear();
  runtimeOperations_.clear();
  runtimeStateText_.clear();
}

void ConfigPage::DrawRuntimesSection() {
  if (app_.Backend().CoreConnected() &&
      ImGui::GetTime() - lastRuntimeRefresh_ >= 3.0) {
    lastRuntimeRefresh_ = ImGui::GetTime();
    RefreshRuntimes(true);
  }
  if (!app_.Backend().CoreConnected()) {
    if (!runtimes_.empty() || !selectedKernelId_.empty()) {
      SetRuntimeDisconnected();
    }
  }

  const float fullWidth = ImGui::GetContentRegionAvail().x;
  const float restartWidth = 96.0f;
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + fullWidth - restartWidth);
  ImGui::BeginDisabled(!app_.Backend().DaemonConnected());
  if (SecondaryButton("重启 Core", ImVec2(restartWidth, 0))) {
    RestartCore();
  }
  ImGui::EndDisabled();

  ImGui::Dummy(ImVec2(0, 6));

  const float leftWidth = 330.0f;
  const float spacing = 14.0f;

  ImGui::BeginChild("##runtimeleft", ImVec2(leftWidth, 0));
  CardBegin("##runtimelistcard", ImVec2(0, 0), 0, 12);
  ImGui::TextUnformatted("Kernel 运行时");
  ImGui::Dummy(ImVec2(0, 6));
  ImGui::BeginChild("##runtimelist", ImVec2(0, 0));

  if (runtimes_.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(app_.Backend().CoreConnected()
                               ? "没有可用的 Kernel。"
                               : "Core 未连接。");
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(
        app_.Backend().CoreConnected()
            ? "请将 Kernel 包放入 user/Kernel 后重启 Core。"
            : "恢复连接后会自动刷新。");
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
  }

  for (const auto& runtime : runtimes_) {
    ImGui::PushID(runtime.kernelId.c_str());
    const bool selected = runtime.kernelId == selectedKernelId_;
    if (ImGui::Selectable(runtime.name.c_str(), selected,
                          ImGuiSelectableFlags_None, ImVec2(0, 26))) {
      SelectRuntime(runtime.kernelId);
    }
    StatusDot(ColorForStatus(runtime.StatusKindValue()));
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(runtime.StatusText().c_str());
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
    ImGui::TextUnformatted(runtime.VersionText().c_str());
    ImGui::PopStyleColor();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, 6));
    ImGui::PopID();
  }

  ImGui::EndChild();
  CardEnd();
  ImGui::EndChild();

  ImGui::SameLine(0, spacing);

  ImGui::BeginChild("##runtimeright", ImVec2(0, 0));
  CardBegin("##runtimedetailcard", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 18);
  ImGui::BeginChild("##runtimedetail", ImVec2(0, 0));

  const models::RuntimeInfo* runtime = SelectedRuntime();
  if (runtime == nullptr) {
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted("选择一个运行时");
    ImGui::PopStyleColor();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
    ImGui::TextUnformatted(
        "在左侧查看 Kernel 运行时信息、设置与操作。");
    ImGui::PopStyleColor();
  } else {
    // 头部
    ImGui::TextUnformatted(runtime->name.c_str());
    StatusDot(ColorForStatus(runtime->StatusKindValue()), 5.0f);
    ImGui::TextUnformatted(runtime->StatusText().c_str());
    ImGui::SameLine();
    Badge(runtime->RuntimeText().c_str(), ImGui::GetColorU32(ImGuiCol_FrameBg),
          theme::TextSecondary());
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(runtime->VersionText().c_str());
    ImGui::PopStyleColor();

    if (!runtime->lastError.empty() && runtime->status == "error") {
      ImGui::Dummy(ImVec2(0, 4));
      InfoBar("##runtimerror", "运行时异常", runtime->lastError, 3);
    }

    ImGui::Dummy(ImVec2(0, 8));
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 8));

    // 运行时选择面板
    if (!selectionPanel_.pages.empty()) {
      for (const auto& page : selectionPanel_.pages) {
        ImGui::TextUnformatted(page.name.c_str());
        for (const auto& section : page.sections) {
          if (section.settings.empty()) {
            continue;
          }
          ImGui::Dummy(ImVec2(0, 4));
          TextSecondary(section.name);
          for (const auto& setting : section.settings) {
            ImGui::PushID(setting.key.c_str());
            ImGui::TextUnformatted(setting.name.empty() ? setting.key.c_str()
                                                        : setting.name.c_str());
            if (setting.displayDescription && !setting.description.empty()) {
              ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
              ImGui::PushTextWrapPos(0.0f);
              ImGui::TextUnformatted(setting.description.c_str());
              ImGui::PopTextWrapPos();
              ImGui::PopStyleColor();
            }

            auto& value = selectionValues_[setting.key];
            if (setting.editor.type == "select") {
              const std::string current = models::ValueToString(value);
              std::string preview = current;
              for (const auto& option : setting.editor.options) {
                if (models::ValueToString(option.first) == current) {
                  preview = option.second;
                }
              }
              for (const auto& extra : selectionExtraOptions_[setting.key]) {
                if (extra == current) {
                  preview = "手动指定：" + extra;
                }
              }
              ImGui::SetNextItemWidth(-FLT_MIN);
              if (ImGui::BeginCombo("##select", preview.c_str())) {
                for (const auto& option : setting.editor.options) {
                  const bool selected =
                      models::ValueToString(option.first) == current;
                  if (ImGui::Selectable(option.second.c_str(), selected)) {
                    value = option.first;
                  }
                  if (selected) {
                    ImGui::SetItemDefaultFocus();
                  }
                }
                for (const auto& extra : selectionExtraOptions_[setting.key]) {
                  const bool selected = extra == current;
                  if (ImGui::Selectable(("手动指定：" + extra).c_str(),
                                        selected)) {
                    value = extra;
                  }
                }
                ImGui::EndCombo();
              }
            } else {
              const std::string text = models::ValueToString(value);
              ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
              ImGui::PushStyleColor(ImGuiCol_FrameBg, ToVec4(theme::FrameBg()));
              if (setting.editor.multiLine) {
                std::string copy = text;
                InputTextMultilineString(
                    "##value", &copy,
                    ImVec2(-FLT_MIN, 64),
                    ImGuiInputTextFlags_ReadOnly);
              } else {
                std::string copy = text;
                ImGui::SetNextItemWidth(-FLT_MIN);
                InputTextString("##value", &copy,
                                ImGuiInputTextFlags_ReadOnly);
              }
              ImGui::PopStyleColor(2);
            }

            for (const auto& action : setting.actions) {
              if (SecondaryButton(action.text.c_str())) {
                HandleSelectionAction(action, setting.key);
              }
              ImGui::SameLine();
            }
            if (!setting.actions.empty()) {
              ImGui::NewLine();
            }
            ImGui::Dummy(ImVec2(0, 8));
            ImGui::PopID();
          }
        }
      }
      ImGui::Separator();
      ImGui::Dummy(ImVec2(0, 8));
    }

    // 元信息
    ImGui::TextUnformatted("运行时信息");
    ImGui::Dummy(ImVec2(0, 4));
    if (ImGui::BeginTable("##runtimemeta", 2,
                          ImGuiTableFlags_SizingStretchProp)) {
      ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, 110);
      ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
      MetaRow("运行时类型", runtime->RuntimeText());
      MetaRow("运行状态", runtime->StatusText());
      MetaRow("Kernel 版本", runtime->kernelVersion);
      MetaRow("运行时版本", runtime->runtimeVersion);
      MetaRow("插件数量", std::to_string(runtime->pluginCount));
      MetaRow("运行时来源", runtime->SourceText());
      MetaRow("运行时目录", runtime->home);
      MetaRow("控制面能力", runtime->CapabilitiesText());
      ImGui::EndTable();
    }

    ImGui::Dummy(ImVec2(0, 10));

    // Kernel 设置
    ImGui::TextUnformatted("Kernel 设置");
    ImGui::Dummy(ImVec2(0, 4));
    bool hasSettings = false;
    for (const auto& page : runtimeSettings_.pages) {
      for (const auto& section : page.sections) {
        if (section.settings.empty()) {
          continue;
        }
        hasSettings = true;
        TextSecondary(section.name);
        for (const auto& setting : section.settings) {
          ImGui::PushID(("s_" + setting.key).c_str());
          ImGui::Separator();
          ImGui::Dummy(ImVec2(0, 4));
          auto& value = runtimeSettingValues_[setting.key];
          const bool changed = DrawSettingEditor(setting, value);
          if (changed) {
            const bool immediate = setting.editor.type == "switch" ||
                                   setting.editor.type == "select";
            if (immediate || ImGui::IsItemDeactivatedAfterEdit()) {
              ApplyRuntimeSetting(setting.key, value);
            }
          }
          if (setting.editor.type == "text" && !setting.editor.readOnly) {
            if (SecondaryButton("应用")) {
              ApplyRuntimeSetting(setting.key, value);
            }
          }
          ImGui::Dummy(ImVec2(0, 6));
          ImGui::PopID();
        }
      }
    }
    if (!hasSettings) {
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
      ImGui::TextUnformatted("该 Kernel 未提供运行时设置。");
      ImGui::PopStyleColor();
    }

    ImGui::Dummy(ImVec2(0, 10));

    // 操作
    ImGui::TextUnformatted("可用操作");
    ImGui::Dummy(ImVec2(0, 4));
    if (runtimeOperations_.empty()) {
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
      ImGui::TextUnformatted("该 Kernel 未声明运行时操作。");
      ImGui::PopStyleColor();
    }
    for (const auto& operation : runtimeOperations_) {
      ImGui::PushID(operation.id.c_str());
      if (SecondaryButton(operation.name.empty() ? operation.id.c_str()
                                                 : operation.name.c_str())) {
        InvokeOperation(operation);
      }
      if (ImGui::IsItemHovered() && !operation.description.empty()) {
        ImGui::SetTooltip("%s", operation.description.c_str());
      }
      ImGui::SameLine();
      ImGui::PopID();
    }
    if (!runtimeOperations_.empty()) {
      ImGui::NewLine();
    }

    ImGui::Dummy(ImVec2(0, 10));

    // 原始状态
    ImGui::TextUnformatted("运行时状态（原始 JSON）");
    ImGui::Dummy(ImVec2(0, 4));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ToVec4(theme::FrameBg()));
    ImGui::PushStyleColor(ImGuiCol_Border, ToVec4(theme::Border()));
    ImGui::BeginChild("##runtimestate", ImVec2(0, 170), ImGuiChildFlags_Border);
    ImGui::PushFont(theme::FontMono());
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(runtimeStateText_.empty() ? "{}" : runtimeStateText_.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::EndChild();
    ImGui::PopStyleColor(2);
  }

  ImGui::EndChild();
  CardEnd();
  ImGui::EndChild();
}

}  // namespace ui
