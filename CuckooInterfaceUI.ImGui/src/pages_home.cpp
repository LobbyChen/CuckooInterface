// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "pages.h"

#include "backend.h"
#include "models.h"
#include "theme.h"
#include "widgets.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace ui {
namespace {

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

bool EndsWithIgnoreCase(const std::string& text, const std::string& suffix) {
  if (text.size() < suffix.size()) {
    return false;
  }
  for (size_t i = 0; i < suffix.size(); ++i) {
    const char a = static_cast<char>(std::tolower(
        static_cast<unsigned char>(text[text.size() - suffix.size() + i])));
    const char b = static_cast<char>(
        std::tolower(static_cast<unsigned char>(suffix[i])));
    if (a != b) {
      return false;
    }
  }
  return true;
}

bool IsUserFacingPluginEvent(const std::string& payload) {
  auto parsed = models::json::parse(payload, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) {
    return false;
  }
  const std::string type = models::JStr(parsed, "plugin_type");
  return type == "active" || type == "package";
}

bool IsHomeActivity(const models::EventRecord& record) {
  if (EndsWithIgnoreCase(record.eventName, ".tick")) {
    return false;
  }
  if (record.eventName == "foundation.plugin.loaded" ||
      record.eventName == "foundation.plugin.unloaded") {
    return IsUserFacingPluginEvent(record.payload);
  }
  return true;
}

std::string ReadPluginName(const std::string& payload) {
  auto parsed = models::json::parse(payload, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) {
    return std::string();
  }
  return models::JStr(parsed, "plugin_name");
}

std::string ReadDiskSymbols(const std::string& payload) {
  auto parsed = models::json::parse(payload, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object() ||
      !parsed.contains("changed_disks") || !parsed["changed_disks"].is_array()) {
    return std::string();
  }
  std::vector<std::string> symbols;
  for (const auto& disk : parsed["changed_disks"]) {
    const std::string symbol = models::JStr(disk, "symbol");
    if (!symbol.empty()) {
      symbols.push_back(symbol);
    }
  }
  return Join(symbols, "、");
}

struct ActivityItem {
  std::string time;
  std::string title;
  std::string detail;
  ImU32 color = 0;
};

ActivityItem ToActivityItem(const models::EventRecord& record) {
  ActivityItem item;
  item.time = FormatUnixTime(record.timestamp, "%H:%M");
  item.title = "系统事件";
  item.detail = record.eventName;
  item.color = ColorForStatus(record.LevelKind());

  const std::string& name = record.eventName;
  if (name == "foundation.framework.started") {
    item.title = "服务已启动";
    item.detail = "CuckooInterface 已开始运行。";
  } else if (name == "foundation.framework.stopping") {
    item.title = "服务正在停止";
    item.detail = "正在安全退出。";
  } else if (name == "foundation.plugin.loaded") {
    item.title = "插件已启动";
    item.detail = ReadPluginName(record.payload);
  } else if (name == "foundation.plugin.unloaded") {
    item.title = "插件已停止";
    item.detail = ReadPluginName(record.payload);
  } else if (name == "system.disk.plugged") {
    item.title = "磁盘已接入";
    item.detail = ReadDiskSymbols(record.payload);
  } else if (name == "system.disk.unplug") {
    item.title = "磁盘已移除";
    item.detail = ReadDiskSymbols(record.payload);
  }

  if (item.detail.empty()) {
    item.detail = record.eventName;
  }
  return item;
}

void StatusPill(const char* text, ImU32 color) {
  const ImVec2 textSize = ImGui::CalcTextSize(text);
  const float height = ImGui::GetTextLineHeight() + 12.0f;
  const float width = textSize.x + 36.0f;
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height),
                     ImGui::GetColorU32(ImGuiCol_FrameBg), height * 0.5f);
  draw->AddCircleFilled(ImVec2(pos.x + 14.0f, pos.y + height * 0.5f), 4.0f, color);
  draw->AddText(ImVec2(pos.x + 24.0f, pos.y + (height - textSize.y) * 0.5f),
                theme::Text(), text);
  ImGui::Dummy(ImVec2(width, height));
}

}  // namespace

void HomePage::OnShow() {
  if (!loaded_) {
    Refresh(true);
  }
}

void HomePage::OnCoreConnection(bool connected) {
  if (connected) {
    Refresh(!loaded_);
  } else {
    SetDisconnected();
  }
}

void HomePage::Refresh(bool interactive) {
  if (loading_ || !app_.Backend().CoreConnected()) {
    return;
  }
  loading_ = true;

  app_.Backend().Submit([this, interactive](backend::Client& client) {
    backend::Result overview = client.InvokeSync(false, "getOverview", nullptr);
    if (!overview.ok) {
      app_.Backend().Post([this, interactive, overview] {
        loading_ = false;
        if (!overview.connectionError && interactive) {
          app_.Toast("加载概览失败", overview.error, true);
        }
      });
      return;
    }

    backend::Result plugins = client.InvokeSync(false, "getPlugins", nullptr);
    backend::Result events =
        plugins.ok ? client.InvokeSync(false, "getRecentEvents", nullptr)
                   : backend::Result{};

    app_.Backend().Post([this, interactive, overview, plugins, events] {
      loading_ = false;
      if (!plugins.ok || !events.ok) {
        const backend::Result& failed = !plugins.ok ? plugins : events;
        if (!failed.connectionError && interactive) {
          app_.Toast("加载概览失败", failed.error, true);
        }
        return;
      }
      overview_ = models::ParseOverview(overview.data);
      plugins_ = models::ParsePlugins(plugins.data);
      events_ = models::ParseEvents(events.data);
      loaded_ = true;
    });
  });
}

void HomePage::SetDisconnected() {
  loaded_ = false;
  plugins_.clear();
  events_.clear();
}

void HomePage::Draw() {
  if (app_.Backend().CoreConnected() &&
      ImGui::GetTime() - lastAuto_ >= 1.0) {
    lastAuto_ = ImGui::GetTime();
    Refresh(false);
  }

  ImGui::BeginChild("##homepage", ImVec2(0, 0));
  RenderHeader();
  RenderFeatures();
  ImGui::Dummy(ImVec2(0, 12));

  const float rightWidth = 330.0f;
  const float spacing = 14.0f;
  const float leftWidth =
      ImGui::GetContentRegionAvail().x - rightWidth - spacing;

  ImGui::BeginChild("##homeleft", ImVec2(leftWidth, 0));
  RenderActivities();
  ImGui::EndChild();

  ImGui::SameLine(0, spacing);

  ImGui::BeginChild("##homeright", ImVec2(0, 0));
  RenderService();
  ImGui::EndChild();

  ImGui::EndChild();
}

void HomePage::RenderHeader() {
  const float lineStart = ImGui::GetCursorPosX();
  const float fullWidth = ImGui::GetContentRegionAvail().x;

  ImGui::PushFont(theme::FontTitle());
  ImGui::TextUnformatted("概览");
  ImGui::PopFont();

  const bool connected = app_.Backend().CoreConnected();
  const float pillWidth = 150.0f;
  const float buttonWidth = 64.0f;
  ImGui::SameLine(lineStart + fullWidth - pillWidth - buttonWidth - 10);

  if (connected) {
    StatusPill("运行中", theme::Success());
  } else {
    StatusPill("未连接", theme::Danger());
  }
  ImGui::SameLine();
  if (SecondaryButton("刷新", ImVec2(buttonWidth, 0))) {
    Refresh(true);
  }

  ImGui::Dummy(ImVec2(0, 10));
}

void HomePage::RenderFeatures() {
  CardBegin("##features", ImVec2(0, 300), ImGuiWindowFlags_NoScrollbar, 16);

  ImGui::TextUnformatted("我的插件");
  ImGui::SameLine();

  std::vector<models::PluginInfo> features;
  for (const auto& plugin : plugins_) {
    if (plugin.type != "kernel" && plugin.type != "base") {
      features.push_back(plugin);
    }
  }
  std::sort(features.begin(), features.end(),
            [](const models::PluginInfo& a, const models::PluginInfo& b) {
              if (a.isEnabled != b.isEnabled) {
                return a.isEnabled;
              }
              return a.name < b.name;
            });

  const int enabledCount = static_cast<int>(
      std::count_if(features.begin(), features.end(),
                    [](const models::PluginInfo& p) { return p.isEnabled; }));
  const std::string summary =
      features.empty()
          ? "安装插件后，插件会显示在这里。"
          : "共 " + std::to_string(features.size()) + " 个插件，已启用 " +
                std::to_string(enabledCount) + " 个。";

  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::TextUnformatted(summary.c_str());
  ImGui::PopStyleColor();

  const float buttonWidth = 88.0f;
  ImGui::SameLine(ImGui::GetCursorPosX() +
                  ImGui::GetContentRegionAvail().x - buttonWidth);
  if (SecondaryButton("管理全部", ImVec2(buttonWidth, 0))) {
    app_.Navigate(PageId::Plugins);
  }

  ImGui::Dummy(ImVec2(0, 6));
  ImGui::Separator();
  ImGui::Dummy(ImVec2(0, 6));

  ImGui::BeginChild("##featurelist", ImVec2(0, 0));
  if (features.empty()) {
    ImGui::Dummy(ImVec2(0, 26));
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(app_.Backend().CoreConnected()
                               ? "还没有可用插件。"
                               : "服务未连接，恢复后会自动加载。");
    ImGui::PopStyleColor();
  } else {
    for (const auto& plugin : features) {
      ImGui::PushID(plugin.id.c_str());
      ImGui::BeginTable("##row", 3,
                        ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp);
      ImGui::TableSetupColumn("info", ImGuiTableColumnFlags_WidthStretch);
      ImGui::TableSetupColumn("cfg", ImGuiTableColumnFlags_WidthFixed, 44);
      ImGui::TableSetupColumn("toggle", ImGuiTableColumnFlags_WidthFixed, 52);
      ImGui::TableNextRow(ImGuiTableRowFlags_None, 54);

      ImGui::TableNextColumn();
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(plugin.name.c_str());
      StatusDot(ColorForStatus(models::PluginStatusKind(plugin)));
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
      ImGui::TextUnformatted(models::PluginStatusText(plugin).c_str());
      if (!plugin.description.empty()) {
        ImGui::SameLine(0, 10);
        ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
        ImGui::TextUnformatted(plugin.description.c_str());
        ImGui::PopStyleColor();
      }
      ImGui::PopStyleColor();

      ImGui::TableNextColumn();
      if (plugin.hasConfigPage) {
        if (SecondaryButton("配置", ImVec2(40, 0))) {
          app_.NavigateToPluginConfig(plugin.id);
        }
      }

      ImGui::TableNextColumn();
      bool enabled = plugin.isEnabled;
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

      ImGui::EndTable();
      ImGui::PopID();
    }
  }
  ImGui::EndChild();

  CardEnd();
}

void HomePage::RenderActivities() {
  CardBegin("##activities", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 16);

  ImGui::TextUnformatted("最近动态");
  const float buttonWidth = 84.0f;
  ImGui::SameLine(ImGui::GetCursorPosX() +
                  ImGui::GetContentRegionAvail().x - buttonWidth);
  if (SecondaryButton("查看全部", ImVec2(buttonWidth, 0))) {
    app_.Navigate(PageId::Events);
  }
  ImGui::Dummy(ImVec2(0, 4));
  ImGui::Separator();
  ImGui::Dummy(ImVec2(0, 4));

  std::vector<models::EventRecord> sorted = events_;
  std::sort(sorted.begin(), sorted.end(),
            [](const models::EventRecord& a, const models::EventRecord& b) {
              return a.timestamp > b.timestamp;
            });
  std::vector<ActivityItem> items;
  for (const auto& record : sorted) {
    if (!IsHomeActivity(record)) {
      continue;
    }
    items.push_back(ToActivityItem(record));
    if (items.size() >= 6) {
      break;
    }
  }

  ImGui::BeginChild("##activitylist", ImVec2(0, 0));
  if (items.empty()) {
    ImGui::Dummy(ImVec2(0, 26));
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted("暂无动态，插件启动或系统事件会显示在这里。");
    ImGui::PopStyleColor();
  } else {
    for (size_t i = 0; i < items.size(); ++i) {
      const ActivityItem& item = items[i];
      ImGui::PushID(static_cast<int>(i));
      StatusDot(item.color, 3.0f);
      ImGui::TextUnformatted(item.title.c_str());
      const float timeWidth = 52.0f;
      ImGui::SameLine(ImGui::GetCursorPosX() +
                      ImGui::GetContentRegionAvail().x - timeWidth);
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
      ImGui::TextUnformatted(item.time.c_str());
      ImGui::PopStyleColor();
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
      ImGui::TextUnformatted(item.detail.c_str());
      ImGui::PopStyleColor();
      ImGui::PopID();
    }
  }
  ImGui::EndChild();

  CardEnd();
}

void HomePage::RenderService() {
  CardBegin("##service", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 16);

  ImGui::TextUnformatted("服务状态");
  ImGui::Dummy(ImVec2(0, 8));

  const bool core = app_.Backend().CoreConnected();
  const bool daemon = app_.Backend().DaemonConnected();

  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 2);
  StatusDot(core ? theme::Success() : theme::Danger(), 5.0f);
  ImGui::PushFont(theme::FontRegular());
  ImGui::TextUnformatted(core ? "运行中" : "未连接");
  ImGui::PopFont();

  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(
      core ? (daemon ? "Core 与守护进程均已连接，插件在后台持续运行。"
                     : "Core 已连接，守护进程离线，部分服务操作不可用。")
           : "等待 Core 连接，恢复后自动刷新。");
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();

  ImGui::Dummy(ImVec2(0, 14));
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::TextUnformatted("运行时间");
  ImGui::PopStyleColor();
  ImGui::SameLine(ImGui::GetCursorPosX() +
                  ImGui::GetContentRegionAvail().x - 70);
  ImGui::TextUnformatted(overview_.uptime.empty() ? "—" : overview_.uptime.c_str());

  ImGui::Dummy(ImVec2(0, 12));
  ImGui::Separator();
  ImGui::Dummy(ImVec2(0, 12));

  const float buttonWidth =
      (ImGui::GetContentRegionAvail().x - 16.0f) / 3.0f;

  ImGui::BeginDisabled(!(daemon && !core));
  if (SecondaryButton("启动", ImVec2(buttonWidth, 0))) {
    app_.Backend().CallDaemon("startCore", models::json(),
                              [this](const backend::Result& result) {
                                if (!result.ok) {
                                  app_.Toast("启动 Core 失败", result.error, true);
                                } else {
                                  app_.Toast("正在启动",
                                             "Core 启动后会自动刷新。");
                                }
                              });
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::BeginDisabled(!daemon);
  if (SecondaryButton("重启", ImVec2(buttonWidth, 0))) {
    app_.Confirm("确认重启", "确定要重启 Core 吗？", "重启", [this] {
      app_.Backend().CallDaemon("restartCore", models::json(),
                                [this](const backend::Result& result) {
                                  if (!result.ok) {
                                    app_.Toast("重启 Core 失败", result.error,
                                               true);
                                  } else {
                                    app_.Toast("正在重启",
                                               "Core 恢复后页面会自动刷新。");
                                  }
                                });
    });
  }
  ImGui::SameLine();
  if (SecondaryButton("停止", ImVec2(buttonWidth, 0))) {
    app_.Confirm(
        "确认停止", "确定要停止 Core 吗？所有运行中的插件都会停止。", "停止",
        [this] {
          app_.Backend().CallDaemon("stopCore", models::json(),
                                    [this](const backend::Result& result) {
                                      if (!result.ok) {
                                        app_.Toast("停止 Core 失败",
                                                   result.error, true);
                                      } else {
                                        app_.Toast("Core 已停止",
                                                   "需要时可通过服务端重新启动。");
                                      }
                                    });
        },
        true);
  }
  ImGui::EndDisabled();

  CardEnd();
}

}  // namespace ui
