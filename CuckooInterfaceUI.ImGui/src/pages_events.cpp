// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "pages.h"

#include "backend.h"
#include "models.h"
#include "text_util.h"
#include "theme.h"
#include "widgets.h"

#include <algorithm>
#include <cfloat>
#include <ctime>
#include <string>
#include <vector>

namespace ui {
namespace {

constexpr int kPageSize = 10;

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

ImU32 Fade(ImU32 color, float alpha) {
  ImVec4 v = ToVec4(color);
  v.w = alpha;
  return ImGui::ColorConvertFloat4ToU32(v);
}

std::string Truncate(const std::string& text, size_t maxLength) {
  if (text.size() <= maxLength) {
    return text;
  }
  size_t length = maxLength;
  while (length > 0 &&
         (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80) {
    --length;
  }
  return text.substr(0, length) + "…";
}

}  // namespace

void EventsPage::OnShow() {
  if (events_.empty()) {
    Refresh(true);
  }
}

void EventsPage::OnCoreConnection(bool connected) {
  if (connected) {
    Refresh(true);
  } else {
    events_.clear();
    registered_.clear();
    options_.clear();
  }
}

void EventsPage::Refresh(bool interactive) {
  if (loading_ || !app_.Backend().CoreConnected()) {
    return;
  }
  loading_ = true;

  app_.Backend().Submit([this, interactive](backend::Client& client) {
    backend::Result recent = client.InvokeSync(false, "getRecentEvents", nullptr);
    if (!recent.ok) {
      app_.Backend().Post([this, interactive, recent] {
        loading_ = false;
        if (!recent.connectionError && interactive) {
          app_.Toast("加载事件失败", recent.error, true);
        }
      });
      return;
    }
    backend::Result registered =
        client.InvokeSync(false, "getRegisteredEvents", nullptr);
    backend::Result options =
        registered.ok ? client.InvokeSync(false, "getEventOptions", nullptr)
                      : backend::Result{};

    app_.Backend().Post([this, recent, registered, options] {
      loading_ = false;
      events_ = models::ParseEvents(recent.data);
      if (registered.ok) {
        registered_ = models::ParseRegisteredEvents(registered.data);
      }
      if (options.ok) {
        options_ = models::ParseEventOptions(options.data);
      }
    });
  });
}

void EventsPage::Publish(const std::string& name, const std::string& payload) {
  if (name.empty()) {
    app_.Toast("无法发布", "请先选择事件名称。", true);
    return;
  }
  app_.Backend().CallCore(
      "publishEvent",
      {{"name", name}, {"payload", payload.empty() ? "{}" : payload}},
      [this, name](const backend::Result& result) {
        if (!result.ok) {
          app_.Toast("发布事件失败", result.error, true);
          return;
        }
        app_.Toast("事件已发布", name);
        Refresh(false);
      });
}

void EventsPage::Draw() {
  if (app_.Backend().CoreConnected() &&
      ImGui::GetTime() - lastAuto_ >= 2.0) {
    lastAuto_ = ImGui::GetTime();
    Refresh(false);
  }

  ImGui::BeginChild("##eventspage", ImVec2(0, 0));

  ImGui::PushFont(theme::FontTitle());
  ImGui::TextUnformatted("事件");
  ImGui::PopFont();

  const float buttonWidth = 84.0f;
  const float spacing = 8.0f;
  const int buttonCount = 4;
  ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                  (buttonWidth * buttonCount + spacing * (buttonCount - 1)));
  if (SecondaryButton("刷新", ImVec2(buttonWidth, 0))) {
    Refresh(true);
  }
  ImGui::SameLine();
  if (SecondaryButton("导出", ImVec2(buttonWidth, 0))) {
    const std::string path = SaveFileDialog(
        app_.WindowHandle(),
        {{L"CSV 文件 (*.csv)", L"*.csv"}, {L"文本文件 (*.txt)", L"*.txt"}},
        L"cuckoo_events_" +
            util::Utf8ToWide(FormatUnixTime(static_cast<int64_t>(time(nullptr)),
                                           "%Y%m%d_%H%M%S")) +
            L".csv");
    if (!path.empty()) {
      std::vector<std::string> lines;
      for (const auto& event : events_) {
        lines.push_back(
            EscapeCsv(FormatUnixTime(event.timestamp, "%Y-%m-%d %H:%M:%S")) +
            "," + EscapeCsv(event.LevelText()) + "," +
            EscapeCsv(event.eventName) + "," + EscapeCsv(event.payload));
      }
      if (WriteTextFile(path, lines)) {
        app_.Toast("导出成功",
                   "已导出 " + std::to_string(lines.size()) + " 条事件。");
      } else {
        app_.Toast("导出失败", "无法写入文件。", true);
      }
    }
  }
  ImGui::SameLine();
  if (SecondaryButton("已注册事件", ImVec2(buttonWidth, 0))) {
    registeredOpen_ = true;
  }
  ImGui::SameLine();
  if (PrimaryButton("发布事件", ImVec2(buttonWidth, 0))) {
    publishOpen_ = true;
  }

  ImGui::Dummy(ImVec2(0, 10));

  CardBegin("##eventscard", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 12);
  ImGui::TextUnformatted("历史事件");
  ImGui::SameLine();
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
  ImGui::TextUnformatted(("共 " + std::to_string(events_.size()) + " 条").c_str());
  ImGui::PopStyleColor();
  ImGui::Dummy(ImVec2(0, 6));
  ImGui::Separator();
  ImGui::Dummy(ImVec2(0, 4));

  RenderTable();
  RenderPagination();

  CardEnd();
  ImGui::EndChild();

  RenderRegisteredDialog();
  RenderPublishDialog();
}

void EventsPage::RenderTable() {
  ImGui::BeginChild("##eventlist", ImVec2(0, -44));

  const int totalPages =
      std::max(1, static_cast<int>((events_.size() + kPageSize - 1) / kPageSize));
  page_ = std::clamp(page_, 1, totalPages);
  const int skip = (page_ - 1) * kPageSize;

  if (events_.empty()) {
    ImGui::Dummy(ImVec2(0, 26));
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(app_.Backend().CoreConnected()
                               ? "暂无事件。"
                               : "Core 未连接，恢复后会自动刷新。");
    ImGui::PopStyleColor();
    ImGui::EndChild();
    return;
  }

  int index = 0;
  for (const auto& event : events_) {
    if (index++ < skip || index > skip + kPageSize) {
      continue;
    }
    ImGui::PushID(index);
    ImGui::BeginTable("##eventrow", 5,
                      ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp |
                          ImGuiTableFlags_PadOuterX);
    ImGui::TableSetupColumn("time", ImGuiTableColumnFlags_WidthFixed, 70);
    ImGui::TableSetupColumn("level", ImGuiTableColumnFlags_WidthFixed, 54);
    ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed, 220);
    ImGui::TableSetupColumn("payload", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthFixed, 54);
    ImGui::TableNextRow(ImGuiTableRowFlags_None, 42);

    ImGui::TableNextColumn();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
    ImGui::TextUnformatted(FormatUnixTime(event.timestamp, "%H:%M:%S").c_str());
    ImGui::PopStyleColor();

    ImGui::TableNextColumn();
    Badge(event.LevelText().c_str(),
          Fade(ColorForStatus(event.LevelKind()), 0.25f),
          ColorForStatus(event.LevelKind()));

    ImGui::TableNextColumn();
    ImGui::TextUnformatted(event.eventName.c_str());

    ImGui::TableNextColumn();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(Truncate(event.payload, 160).c_str());
    ImGui::PopStyleColor();

    ImGui::TableNextColumn();
    if (SecondaryButton("重发", ImVec2(44, 0))) {
      Publish(event.eventName, event.payload);
    }

    ImGui::EndTable();
    ImGui::PopID();
  }

  ImGui::EndChild();
}

void EventsPage::RenderPagination() {
  const int totalPages =
      std::max(1, static_cast<int>((events_.size() + kPageSize - 1) / kPageSize));
  ImGui::BeginChild("##eventpagination", ImVec2(0, 0));
  const float width = 240.0f;
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                       (ImGui::GetContentRegionAvail().x - width) * 0.5f);
  ImGui::BeginDisabled(page_ <= 1);
  if (SecondaryButton("上一页", ImVec2(64, 0))) {
    --page_;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextUnformatted(
      ("第 " + std::to_string(page_) + " / " + std::to_string(totalPages) +
       " 页")
          .c_str());
  ImGui::SameLine();
  ImGui::BeginDisabled(page_ >= totalPages);
  if (SecondaryButton("下一页", ImVec2(64, 0))) {
    ++page_;
  }
  ImGui::EndDisabled();
  ImGui::EndChild();
}

void EventsPage::RenderRegisteredDialog() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  if (registeredOpen_ && !ImGui::IsPopupOpen("已注册事件")) {
    ImGui::OpenPopup("已注册事件");
  }
  ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing,
                          ImVec2(0.5f, 0.5f));
  if (!ImGui::BeginPopupModal("已注册事件", nullptr,
                              ImGuiWindowFlags_AlwaysAutoResize)) {
    return;
  }

  ImGui::TextUnformatted(
      ("共 " + std::to_string(registered_.size()) + " 个已注册事件")
          .c_str());
  ImGui::Dummy(ImVec2(0, 6));

  ImGui::BeginChild("##registeredtable", ImVec2(640, 360));
  if (ImGui::BeginTable("##registered", 3,
                        ImGuiTableFlags_RowBg | ImGuiTableFlags_Borders |
                            ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableSetupColumn("事件名称", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("提供者", ImGuiTableColumnFlags_WidthFixed, 180);
    ImGui::TableSetupColumn("监听器数", ImGuiTableColumnFlags_WidthFixed, 90);
    ImGui::TableHeadersRow();
    for (const auto& event : registered_) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(event.eventName.c_str());
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(event.provider.c_str());
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(std::to_string(event.listenerCount).c_str());
    }
    ImGui::EndTable();
  }
  ImGui::EndChild();

  ImGui::Dummy(ImVec2(0, 8));
  if (PrimaryButton("关闭")) {
    registeredOpen_ = false;
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndPopup();
}

void EventsPage::RenderPublishDialog() {
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  if (publishOpen_ && !ImGui::IsPopupOpen("发布事件")) {
    ImGui::OpenPopup("发布事件");
  }
  ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing,
                          ImVec2(0.5f, 0.5f));
  if (!ImGui::BeginPopupModal("发布事件", nullptr,
                              ImGuiWindowFlags_AlwaysAutoResize)) {
    return;
  }

  ImGui::TextUnformatted("事件名称");
  ImGui::SetNextItemWidth(480);
  if (ImGui::BeginCombo("##eventname",
                        publishName_.empty() ? "选择事件…" : publishName_.c_str())) {
    for (const auto& option : options_) {
      const bool selected = option.name == publishName_;
      if (ImGui::Selectable(option.name.c_str(), selected)) {
        publishName_ = option.name;
        publishPayload_ = option.defaultPayload;
      }
    }
    ImGui::EndCombo();
  }

  ImGui::Dummy(ImVec2(0, 8));
  ImGui::TextUnformatted("Payload");
  InputTextMultilineString("##payload", &publishPayload_, ImVec2(480, 150));

  ImGui::Dummy(ImVec2(0, 8));
  if (PrimaryButton("发布")) {
    Publish(publishName_, publishPayload_);
    publishOpen_ = false;
    ImGui::CloseCurrentPopup();
  }
  ImGui::SameLine();
  if (SecondaryButton("取消")) {
    publishOpen_ = false;
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndPopup();
}

}  // namespace ui
