// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "pages.h"

#include "backend.h"
#include "models.h"
#include "theme.h"
#include "widgets.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <string>
#include <vector>

namespace ui {
namespace {

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

std::string ToLower(std::string value) {
  for (auto& c : value) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return value;
}

}  // namespace

void PluginsPage::OnShow() { Refresh(plugins_.empty()); }

void PluginsPage::OnCoreConnection(bool connected) {
  if (connected) {
    Refresh(true);
  } else {
    plugins_.clear();
  }
}

void PluginsPage::Refresh(bool interactive) {
  if (loading_ || !app_.Backend().CoreConnected()) {
    return;
  }
  loading_ = true;

  app_.Backend().CallCore("getPlugins", models::json(),
                          [this, interactive](const backend::Result& result) {
                            loading_ = false;
                            if (!result.ok) {
                              if (!result.connectionError && interactive) {
                                app_.Toast("加载插件失败", result.error, true);
                              }
                              return;
                            }
                            plugins_ = models::ParsePlugins(result.data);
                          });
}

std::vector<models::PluginInfo> PluginsPage::Filtered() const {
  std::vector<models::PluginInfo> out;
  const std::string search = ToLower(search_);
  for (const auto& plugin : plugins_) {
    if (typeFilter_ > 0) {
      const char* type = typeFilter_ == 1   ? "kernel"
                         : typeFilter_ == 2 ? "base"
                                           : "active";
      if (plugin.type != type) {
        continue;
      }
    }
    if (!search.empty() &&
        ToLower(plugin.name).find(search) == std::string::npos &&
        ToLower(plugin.id).find(search) == std::string::npos) {
      continue;
    }
    out.push_back(plugin);
  }
  return out;
}

void PluginsPage::Draw() {
  if (app_.Backend().CoreConnected() &&
      ImGui::GetTime() - lastAuto_ >= 1.0) {
    lastAuto_ = ImGui::GetTime();
    Refresh(false);
  }

  ImGui::BeginChild("##pluginspage", ImVec2(0, 0));

  ImGui::PushFont(theme::FontTitle());
  ImGui::TextUnformatted("插件管理");
  ImGui::PopFont();

  const float installWidth = 96.0f;
  const float refreshWidth = 64.0f;
  ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                  installWidth - refreshWidth - 8);
  if (SecondaryButton("刷新", ImVec2(refreshWidth, 0))) {
    Refresh(true);
  }
  ImGui::SameLine();
  if (PrimaryButton("安装插件", ImVec2(installWidth, 0))) {
    installPath_.clear();
    installOpen_ = true;
  }

  ImGui::Dummy(ImVec2(0, 8));

  // 过滤栏
  CardBegin("##filters", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 12);
  ImGui::BeginTable("##filtertable", 2, ImGuiTableFlags_SizingStretchProp);
  ImGui::TableSetupColumn("search", ImGuiTableColumnFlags_WidthStretch);
  ImGui::TableSetupColumn("type", ImGuiTableColumnFlags_WidthFixed, 150);
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::SetNextItemWidth(-FLT_MIN);
  InputTextStringWithHint("##search", "搜索插件名称或 ID…", &search_);
  ImGui::TableNextColumn();
  const char* typeItems[] = {"全部类型", "内核", "基础", "应用"};
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::Combo("##typefilter", &typeFilter_, typeItems, IM_ARRAYSIZE(typeItems));
  ImGui::EndTable();
  CardEnd();

  ImGui::Dummy(ImVec2(0, 8));

  // 列表
  CardBegin("##pluginlistcard", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 12);
  ImGui::BeginChild("##pluginlist", ImVec2(0, 0));

  const auto items = Filtered();
  if (items.empty()) {
    ImGui::Dummy(ImVec2(0, 30));
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    const bool filtered = !search_.empty() || typeFilter_ > 0;
    ImGui::TextUnformatted(app_.Backend().CoreConnected()
                               ? (filtered ? "没有匹配的插件。" : "暂无插件，可以从右上角安装。")
                               : "Core 未连接，恢复后会自动刷新。");
    ImGui::PopStyleColor();
  }

  for (const auto& plugin : items) {
    ImGui::PushID(plugin.id.c_str());
    ImGui::BeginTable("##row", 5,
                      ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp |
                          ImGuiTableFlags_PadOuterX);
    ImGui::TableSetupColumn("info", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("status", ImGuiTableColumnFlags_WidthFixed, 90);
    ImGui::TableSetupColumn("toggle", ImGuiTableColumnFlags_WidthFixed, 54);
    ImGui::TableSetupColumn("settings", ImGuiTableColumnFlags_WidthFixed, 46);
    ImGui::TableSetupColumn("delete", ImGuiTableColumnFlags_WidthFixed, 46);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, 56);

    ImGui::TableNextColumn();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(plugin.name.c_str());
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
    ImGui::TextUnformatted(plugin.version.c_str());
    ImGui::PopStyleColor();

    Badge(models::PluginTypeText(plugin.type).c_str(),
          ImGui::GetColorU32(ImGuiCol_FrameBg), theme::TextSecondary());
    Badge(models::PluginRuntimeText(plugin).c_str(),
          ImGui::GetColorU32(ImGuiCol_FrameBg), theme::TextSecondary());

    if (!plugin.description.empty()) {
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
      ImGui::TextUnformatted(plugin.description.c_str());
      ImGui::PopStyleColor();
    }

    ImGui::TableNextColumn();
    StatusDot(ColorForStatus(models::PluginStatusKind(plugin)));
    ImGui::TextUnformatted(models::PluginStatusText(plugin).c_str());

    ImGui::TableNextColumn();
    bool enabled = plugin.isEnabled;
    ImGui::BeginDisabled(!models::PluginCanToggle(plugin));
    if (Toggle("##toggle", &enabled)) {
      app_.Backend().CallCore(
          "togglePlugin", {{"id", plugin.id}, {"enabled", enabled}},
          [this, plugin, enabled](const backend::Result& result) {
            if (!result.ok) {
              app_.Toast("更新插件状态失败", result.error, true);
            } else {
              app_.Toast(enabled ? "插件已启用" : "插件已禁用", plugin.name);
            }
            Refresh(false);
          });
    }
    ImGui::EndDisabled();

    ImGui::TableNextColumn();
    ImGui::BeginDisabled(!models::PluginCanOpenSettings(plugin));
    if (SecondaryButton("设置", ImVec2(40, 0))) {
      if (plugin.type == "kernel") {
        app_.NavigateToRuntimeConfig(plugin.id);
      } else {
        app_.NavigateToPluginConfig(plugin.id);
      }
    }
    ImGui::EndDisabled();

    ImGui::TableNextColumn();
    ImGui::BeginDisabled(!models::PluginCanUninstall(plugin));
    if (SecondaryButton("删除", ImVec2(40, 0))) {
      const std::string pluginId = plugin.id;
      const std::string pluginName = plugin.name;
      app_.Confirm(
          "卸载插件", "确定要卸载“" + pluginName + "”吗？此操作不可撤销。",
          "卸载",
          [this, pluginId, pluginName] {
            app_.Backend().CallCore(
                "removePlugin", {{"id", pluginId}},
                [this, pluginName](const backend::Result& result) {
                  if (!result.ok) {
                    app_.Toast("卸载插件失败", result.error, true);
                  } else {
                    app_.Toast("插件已卸载", pluginName);
                    Refresh(false);
                  }
                });
          },
          true);
    }
    ImGui::EndDisabled();

    ImGui::EndTable();
    ImGui::PopID();
  }

  ImGui::EndChild();
  CardEnd();
  ImGui::EndChild();

  RenderInstallDialog();
}

void PluginsPage::InstallPlugin(const std::string& path) {
  if (path.empty()) {
    return;
  }
  app_.Backend().CallCore(
      "installPlugin", {{"path", path}},
      [this, path](const backend::Result& result) {
        if (!result.ok) {
          app_.Toast("安装插件失败", result.error, true);
          return;
        }
        const size_t pos = path.find_last_of("\\/");
        const std::string name =
            pos == std::string::npos ? path : path.substr(pos + 1);
        app_.Toast("插件已安装", name);
        Refresh(false);
      });
}

void PluginsPage::RenderInstallDialog() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  if (installOpen_ && !ImGui::IsPopupOpen("安装插件")) {
    ImGui::OpenPopup("安装插件");
  }
  ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing,
                          ImVec2(0.5f, 0.5f));
  if (!ImGui::BeginPopupModal("安装插件", nullptr,
                              ImGuiWindowFlags_AlwaysAutoResize)) {
    return;
  }

  ImGui::TextUnformatted("安装包");
  const float browseWidth = 64.0f;
  ImGui::SetNextItemWidth(420 - browseWidth - 8);
  InputTextString("##path", &installPath_);
  ImGui::SameLine();
  if (SecondaryButton("浏览", ImVec2(browseWidth, 0))) {
    const std::string picked = OpenFileDialog(
        app_.WindowHandle(),
        {{L"插件包 (*.zip)", L"*.zip"}, {L"所有文件 (*.*)", L"*.*"}});
    if (!picked.empty()) {
      installPath_ = picked;
    }
  }

  ImGui::Dummy(ImVec2(0, 10));
  if (PrimaryButton("安装")) {
    if (installPath_.empty()) {
      app_.Toast("无法安装", "请选择有效的插件包文件。", true);
    } else {
      InstallPlugin(installPath_);
      installOpen_ = false;
      ImGui::CloseCurrentPopup();
    }
  }
  ImGui::SameLine();
  if (SecondaryButton("取消")) {
    installOpen_ = false;
    ImGui::CloseCurrentPopup();
  }

  ImGui::EndPopup();
}

}  // namespace ui
