// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "pages.h"

#include "backend.h"
#include "models.h"
#include "text_util.h"
#include "theme.h"
#include "widgets.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <string>
#include <vector>

namespace ui {
namespace {

constexpr int kPageSize = 10;

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

std::string ToLower(std::string value) {
  for (auto& c : value) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return value;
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

void LogsPage::OnShow() {
  if (logs_.empty()) {
    Refresh(true);
  }
}

void LogsPage::OnCoreConnection(bool connected) {
  if (connected) {
    Refresh(true);
  } else {
    logs_.clear();
  }
}

void LogsPage::Refresh(bool interactive) {
  if (loading_ || !app_.Backend().CoreConnected()) {
    return;
  }
  loading_ = true;
  app_.Backend().CallCore("getLogs", models::json(),
                          [this, interactive](const backend::Result& result) {
                            loading_ = false;
                            if (!result.ok) {
                              if (!result.connectionError && interactive) {
                                app_.Toast("加载日志失败", result.error, true);
                              }
                              return;
                            }
                            logs_ = models::ParseLogs(result.data);
                          });
}

std::vector<models::LogEntry> LogsPage::Filtered() const {
  static const char* levels[] = {"", "DEBUG", "INFO", "WARN", "ERROR"};
  const std::string level =
      levelFilter_ >= 0 && levelFilter_ < 5 ? levels[levelFilter_] : "";
  const std::string search = ToLower(search_);

  std::vector<models::LogEntry> out;
  for (const auto& entry : logs_) {
    if (!level.empty() && entry.LevelUpper() != level) {
      continue;
    }
    if (!search.empty() &&
        ToLower(entry.message).find(search) == std::string::npos) {
      continue;
    }
    out.push_back(entry);
  }
  return out;
}

void LogsPage::Draw() {
  if (app_.Backend().CoreConnected() &&
      ImGui::GetTime() - lastAuto_ >= 2.0) {
    lastAuto_ = ImGui::GetTime();
    Refresh(false);
  }

  ImGui::BeginChild("##logspage", ImVec2(0, 0));

  ImGui::PushFont(theme::FontTitle());
  ImGui::TextUnformatted("日志");
  ImGui::PopFont();

  const float buttonWidth = 64.0f;
  const float spacing = 8.0f;
  ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x -
                  (buttonWidth * 3 + spacing * 2));
  if (SecondaryButton("刷新", ImVec2(buttonWidth, 0))) {
    Refresh(true);
  }
  ImGui::SameLine();
  if (SecondaryButton("导出", ImVec2(buttonWidth, 0))) {
    Export(Filtered());
  }
  ImGui::SameLine();
  if (DangerButton("清空", ImVec2(buttonWidth, 0))) {
    app_.Confirm("清空日志", "确定清空 Core 当前日志缓存吗？", "清空", [this] {
      app_.Backend().CallCore("clearLogs", models::json(),
                              [this](const backend::Result& result) {
                                if (!result.ok) {
                                  app_.Toast("清空日志失败", result.error, true);
                                } else {
                                  app_.Toast("日志已清空",
                                             "Core 日志缓存已经清空。");
                                  Refresh(false);
                                }
                              });
    }, true);
  }

  ImGui::Dummy(ImVec2(0, 10));

  CardBegin("##logsfilters", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 12);
  ImGui::BeginTable("##filtertable", 2, ImGuiTableFlags_SizingStretchProp);
  ImGui::TableSetupColumn("search", ImGuiTableColumnFlags_WidthStretch);
  ImGui::TableSetupColumn("level", ImGuiTableColumnFlags_WidthFixed, 150);
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::SetNextItemWidth(-FLT_MIN);
  InputTextStringWithHint("##search", "搜索消息", &search_);
  ImGui::TableNextColumn();
  const char* levelItems[] = {"所有级别", "DEBUG", "INFO", "WARN", "ERROR"};
  ImGui::SetNextItemWidth(-FLT_MIN);
  ImGui::Combo("##level", &levelFilter_, levelItems, IM_ARRAYSIZE(levelItems));
  ImGui::EndTable();
  CardEnd();

  ImGui::Dummy(ImVec2(0, 8));

  const auto items = Filtered();

  CardBegin("##logscard", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 12);
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
  ImGui::TextUnformatted(("共 " + std::to_string(items.size()) + " 条").c_str());
  ImGui::PopStyleColor();
  RenderTable(items);
  RenderPagination(static_cast<int>(items.size()));
  CardEnd();

  ImGui::EndChild();
}

void LogsPage::RenderTable(const std::vector<models::LogEntry>& items) {
  ImGui::BeginChild("##loglist", ImVec2(0, -44));

  const int totalPages =
      std::max(1, static_cast<int>((items.size() + kPageSize - 1) / kPageSize));
  page_ = std::clamp(page_, 1, totalPages);
  const int skip = (page_ - 1) * kPageSize;

  if (items.empty()) {
    ImGui::Dummy(ImVec2(0, 26));
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    const bool filtered = !search_.empty() || levelFilter_ > 0;
    ImGui::TextUnformatted(app_.Backend().CoreConnected()
                               ? (filtered ? "没有匹配日志。" : "暂无日志。")
                               : "Core 未连接，恢复后会自动刷新。");
    ImGui::PopStyleColor();
    ImGui::EndChild();
    return;
  }

  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::TextUnformatted("时间");
  ImGui::SameLine(200);
  ImGui::TextUnformatted("级别");
  ImGui::SameLine(280);
  ImGui::TextUnformatted("消息");
  ImGui::PopStyleColor();
  ImGui::Separator();

  if (ImGui::BeginTable("##logstable", 3,
                        ImGuiTableFlags_RowBg |
                            ImGuiTableFlags_SizingStretchProp)) {
    ImGui::TableSetupColumn("time", ImGuiTableColumnFlags_WidthFixed, 170);
    ImGui::TableSetupColumn("level", ImGuiTableColumnFlags_WidthFixed, 70);
    ImGui::TableSetupColumn("message", ImGuiTableColumnFlags_WidthStretch);

    int index = 0;
    for (const auto& entry : items) {
      if (index++ < skip || index > skip + kPageSize) {
        continue;
      }
      ImGui::PushID(index);
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
      ImGui::TextUnformatted(
          FormatUnixTime(entry.timestamp, "%Y-%m-%d %H:%M:%S").c_str());
      ImGui::PopStyleColor();
      ImGui::TableNextColumn();
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(ColorForStatus(entry.LevelKind())));
      ImGui::TextUnformatted(entry.LevelUpper().c_str());
      ImGui::PopStyleColor();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(Truncate(entry.message, 400).c_str());
      if (ImGui::IsItemHovered() && entry.message.size() > 400) {
        ImGui::SetTooltip("%s", entry.message.c_str());
      }
      ImGui::PopID();
    }
    ImGui::EndTable();
  }

  ImGui::EndChild();
}

void LogsPage::RenderPagination(int total) {
  const int totalPages = std::max(1, (total + kPageSize - 1) / kPageSize);
  ImGui::BeginChild("##logspagination", ImVec2(0, 0));
  const float width = 240.0f;
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                       (ImGui::GetContentRegionAvail().x - width) * 0.5f);
  ImGui::BeginDisabled(page_ <= 1);
  if (SecondaryButton("上一页", ImVec2(64, 0))) {
    --page_;
  }
  ImGui::EndDisabled();
  ImGui::SameLine();
  ImGui::TextUnformatted(("第 " + std::to_string(page_) + " / " +
                         std::to_string(totalPages) + " 页")
                            .c_str());
  ImGui::SameLine();
  ImGui::BeginDisabled(page_ >= totalPages);
  if (SecondaryButton("下一页", ImVec2(64, 0))) {
    ++page_;
  }
  ImGui::EndDisabled();
  ImGui::EndChild();
}

void LogsPage::Export(const std::vector<models::LogEntry>& items) {
  if (items.empty()) {
    return;
  }
  const std::string path = SaveFileDialog(
      app_.WindowHandle(),
      {{L"CSV 文件 (*.csv)", L"*.csv"}, {L"文本文件 (*.txt)", L"*.txt"}},
      L"cuckoo_logs_" +
          util::Utf8ToWide(FormatUnixTime(static_cast<int64_t>(time(nullptr)),
                                         "%Y%m%d_%H%M%S")) +
          L".csv");
  if (path.empty()) {
    return;
  }

  std::vector<std::string> lines;
  for (const auto& entry : items) {
    lines.push_back(EscapeCsv(FormatUnixTime(entry.timestamp,
                                            "%Y-%m-%d %H:%M:%S")) +
                    "," + EscapeCsv(entry.LevelUpper()) + "," +
                    EscapeCsv(entry.message));
  }
  if (WriteTextFile(path, lines)) {
    app_.Toast("导出成功",
               "已导出 " + std::to_string(lines.size()) + " 条日志。");
  } else {
    app_.Toast("导出失败", "无法写入文件。", true);
  }
}

}  // namespace ui
