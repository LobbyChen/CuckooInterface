// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "imgui.h"
#include "models.h"

#include <windows.h>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace ui {

// ===== 按钮 =====
bool PrimaryButton(const char* label, const ImVec2& size = ImVec2(0, 0));
bool SecondaryButton(const char* label, const ImVec2& size = ImVec2(0, 0));
bool DangerButton(const char* label, const ImVec2& size = ImVec2(0, 0));

// ===== 容器 =====
void CardBegin(const char* id, const ImVec2& size = ImVec2(0, 0),
               ImGuiWindowFlags flags = 0, float padding = 14.0f);
void CardEnd();

// ===== 小部件 =====
void StatusDot(ImU32 color, float radius = 4.0f);
void Badge(const char* text, ImU32 bg, ImU32 fg);
// severity: 0 = info, 1 = success, 2 = warning, 3 = error
void InfoBar(const char* id, const char* title, const std::string& message,
             int severity);
bool Toggle(const char* id, bool* value);

// ===== 文本输入（std::string 版本） =====
bool InputTextString(const char* label, std::string* value,
                     ImGuiInputTextFlags flags = 0);
bool InputTextStringWithHint(const char* label, const char* hint,
                             std::string* value,
                             ImGuiInputTextFlags flags = 0);
bool InputTextMultilineString(const char* label, std::string* value,
                              const ImVec2& size,
                              ImGuiInputTextFlags flags = 0);

// 渲染一个后端下发的 Setting。返回 true 表示值发生变化。
// onAction 用于处理 text 编辑器的 Browse / Reset 等动作按钮。
bool DrawSettingEditor(
    const models::Setting& setting, models::json& value,
    const std::function<void(const models::SettingAction&)>& onAction = nullptr);

// ===== 文件对话框 =====
// filter.first = 显示名，filter.second = 通配符（如 L"*.zip"）
std::string OpenFileDialog(
    HWND owner, const std::vector<std::pair<std::wstring, std::wstring>>& filters);
std::string SaveFileDialog(
    HWND owner, const std::vector<std::pair<std::wstring, std::wstring>>& filters,
    const std::wstring& defaultName);
std::string PickFolder(HWND owner, const std::string& initial);

// ===== 杂项 =====
std::string EscapeCsv(const std::string& value);
bool WriteTextFile(const std::string& path, const std::vector<std::string>& lines);

std::string FormatUnixTime(int64_t seconds, const char* fmt);
std::string FormatDouble(double value, int precision = 2);

ImU32 ColorForStatus(models::StatusKind kind);

std::string Join(const std::vector<std::string>& parts, const char* sep);

}  // namespace ui
