// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "imgui.h"

#include <string>

namespace theme {

// 状态色，与 WPF 前端保持一致。
ImU32 Success();
ImU32 Warning();
ImU32 Starting();
ImU32 Danger();
ImU32 Neutral();

// 当前强调色与主题派生色。
ImU32 Accent();
ImU32 Text();
ImU32 TextSecondary();
ImU32 TextTertiary();
ImU32 Border();
ImU32 CardBg();
ImU32 FrameBg();
bool IsDark();

// 解析 "#RRGGBB"，失败时返回 fallback。
ImU32 ParseColor(const std::string& hex, ImU32 fallback);
std::string ColorToHex(ImU32 color);

bool SystemIsDark();

// 应用主题（light / dark / system）与强调色。
void Apply(const std::string& themeValue, const std::string& accentHex);
// 只更新强调色。
void ApplyAccent(const std::string& accentHex);

// 字体：按缩放比例重建字体集（50% - 200%）。
void ApplyFonts(float scale);
float CurrentFontScale();

ImFont* FontRegular();
ImFont* FontTitle();
ImFont* FontSmall();
ImFont* FontMono();

}  // namespace theme
