// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "pages.h"

#include "theme.h"
#include "widgets.h"

#include <shellapi.h>

#include <string>

namespace ui {
namespace {

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

constexpr const wchar_t* kGitHubUrl =
    L"https://github.com/LobbyChen/CuckooInterface";

void Bullet(const char* text) {
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::TextUnformatted(("· " + std::string(text)).c_str());
  ImGui::PopStyleColor();
}

}  // namespace

void AboutPage::Draw() {
  ImGui::BeginChild("##aboutpage", ImVec2(0, 0));

  ImGui::PushFont(theme::FontTitle());
  ImGui::TextUnformatted("关于");
  ImGui::PopFont();
  ImGui::Dummy(ImVec2(0, 10));

  CardBegin("##aboutcard", ImVec2(0, 0), ImGuiWindowFlags_NoScrollbar, 20);
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Accent()));
  ImGui::TextUnformatted("CuckooInterface");
  ImGui::PopStyleColor();
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::TextUnformatted("面向电教场景的下一代插件平台。");
  ImGui::PopStyleColor();

  ImGui::Dummy(ImVec2(0, 6));
  if (PrimaryButton("访问 GitHub")) {
    ShellExecuteW(nullptr, L"open", kGitHubUrl, nullptr, nullptr, SW_SHOWNORMAL);
  }

  ImGui::Dummy(ImVec2(0, 12));
  ImGui::Separator();
  ImGui::Dummy(ImVec2(0, 12));

  ImGui::TextUnformatted("项目介绍");
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextUnformatted(
      "CuckooInterface 是一个面向电教场景的可扩展软件平台，也是一个 Windows "
      "插件运行时与宿主管理平台。");
  ImGui::TextUnformatted(
      "我们的目标是把零散的小工具收拢到一个可管理、可扩展的插件平台中，"
      "同时降低插件开发的语言门槛。");
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();

  ImGui::Dummy(ImVec2(0, 12));
  ImGui::TextUnformatted("主要能力");
  Bullet("多语言运行时，可通过统一 ABI 扩展");
  Bullet("分层插件：Kernel 提供运行时，Base 提供事件，Active 消费事件");
  Bullet("插件管理：扫描、解压、加载、卸载、删除与外部安装");
  Bullet("RuntimeManager：运行时状态、控制面设置与 Python 环境选择");
  Bullet("双 IPC 通道：Core 与 Daemon 各自提供命名管道控制接口");

  ImGui::Dummy(ImVec2(0, 12));
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextTertiary()));
  ImGui::TextUnformatted("开源协议：AGPL-3.0");
  ImGui::TextUnformatted("界面：Dear ImGui (Win32 + Direct3D 11)");
  ImGui::PopStyleColor();

  CardEnd();

  ImGui::EndChild();
}

}  // namespace ui
