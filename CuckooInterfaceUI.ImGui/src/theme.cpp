// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "theme.h"

#include "text_util.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace theme {
namespace {

bool g_dark = true;
ImU32 g_accent = IM_COL32(0x00, 0x78, 0xD4, 0xFF);
float g_fontScale = 1.0f;

ImFont* g_fontRegular = nullptr;
ImFont* g_fontTitle = nullptr;
ImFont* g_fontSmall = nullptr;
ImFont* g_fontMono = nullptr;

constexpr ImU32 kSuccess = IM_COL32(0x63, 0xD3, 0x8B, 0xFF);
constexpr ImU32 kWarning = IM_COL32(0xF2, 0xC3, 0x5E, 0xFF);
constexpr ImU32 kStarting = IM_COL32(0xFF, 0xB9, 0x00, 0xFF);
constexpr ImU32 kDanger = IM_COL32(0xFF, 0x72, 0x72, 0xFF);
constexpr ImU32 kNeutral = IM_COL32(0x9A, 0xA0, 0xA6, 0xFF);

ImU32 Rgb(int r, int g, int b) {
  return IM_COL32(r, g, b, 255);
}

ImU32 Lighten(ImU32 color, float amount) {
  ImVec4 v = ImGui::ColorConvertU32ToFloat4(color);
  v.x = v.x + (1.0f - v.x) * amount;
  v.y = v.y + (1.0f - v.y) * amount;
  v.z = v.z + (1.0f - v.z) * amount;
  return ImGui::ColorConvertFloat4ToU32(v);
}

ImU32 WithAlpha(ImU32 color, int alpha) {
  return (color & 0x00FFFFFFu) | (static_cast<ImU32>(alpha) << 24);
}

void ApplyStyleColors() {
  ImGuiStyle& s = ImGui::GetStyle();

  s.WindowRounding = 10.0f;
  s.ChildRounding = 10.0f;
  s.FrameRounding = 6.0f;
  s.PopupRounding = 10.0f;
  s.ScrollbarRounding = 8.0f;
  s.GrabRounding = 10.0f;
  s.TabRounding = 6.0f;
  s.WindowBorderSize = 0.0f;
  s.ChildBorderSize = 1.0f;
  s.PopupBorderSize = 1.0f;
  s.FrameBorderSize = 0.0f;
  s.FramePadding = ImVec2(10, 5);
  s.ItemSpacing = ImVec2(8, 8);
  s.WindowPadding = ImVec2(14, 14);
  s.ScrollbarSize = 12.0f;

  auto set = [&](ImGuiCol idx, ImU32 c) {
    s.Colors[idx] = ImGui::ColorConvertU32ToFloat4(c);
  };

  const bool dark = g_dark;
  const ImU32 windowBg = dark ? Rgb(0x1A, 0x1A, 0x1D) : Rgb(0xF2, 0xF2, 0xF4);
  const ImU32 childBg = dark ? Rgb(0x23, 0x23, 0x27) : Rgb(0xFF, 0xFF, 0xFF);
  const ImU32 popupBg = dark ? Rgb(0x26, 0x26, 0x2B) : Rgb(0xFF, 0xFF, 0xFF);
  const ImU32 border = dark ? Rgb(0x34, 0x34, 0x3A) : Rgb(0xE3, 0xE3, 0xE8);
  const ImU32 frameBg = dark ? Rgb(0x2B, 0x2B, 0x30) : Rgb(0xEB, 0xEB, 0xEF);
  const ImU32 frameHover = dark ? Rgb(0x34, 0x34, 0x3B) : Rgb(0xE2, 0xE2, 0xE8);
  const ImU32 frameActive = dark ? Rgb(0x3B, 0x3B, 0x43) : Rgb(0xDA, 0xDA, 0xE0);
  const ImU32 text = dark ? Rgb(0xF2, 0xF2, 0xF3) : Rgb(0x1B, 0x1B, 0x1F);
  const ImU32 textDisabled = dark ? Rgb(0x6E, 0x6E, 0x76) : Rgb(0x8A, 0x8A, 0x92);
  const ImU32 header = dark ? Rgb(0x30, 0x30, 0x37) : Rgb(0xE8, 0xE8, 0xEE);
  const ImU32 headerHover = dark ? Rgb(0x3A, 0x3A, 0x42) : Rgb(0xE0, 0xE0, 0xE7);
  const ImU32 scrollbarBg = dark ? Rgb(0x1E, 0x1E, 0x22) : Rgb(0xEC, 0xEC, 0xF0);

  set(ImGuiCol_Text, text);
  set(ImGuiCol_TextDisabled, textDisabled);
  set(ImGuiCol_WindowBg, windowBg);
  set(ImGuiCol_ChildBg, childBg);
  set(ImGuiCol_PopupBg, popupBg);
  set(ImGuiCol_Border, border);
  set(ImGuiCol_BorderShadow, 0);
  set(ImGuiCol_FrameBg, frameBg);
  set(ImGuiCol_FrameBgHovered, frameHover);
  set(ImGuiCol_FrameBgActive, frameActive);
  set(ImGuiCol_TitleBg, windowBg);
  set(ImGuiCol_TitleBgActive, windowBg);
  set(ImGuiCol_TitleBgCollapsed, windowBg);
  set(ImGuiCol_MenuBarBg, windowBg);
  set(ImGuiCol_ScrollbarBg, scrollbarBg);
  set(ImGuiCol_ScrollbarGrab, frameHover);
  set(ImGuiCol_ScrollbarGrabHovered, frameActive);
  set(ImGuiCol_ScrollbarGrabActive, g_accent);
  set(ImGuiCol_CheckMark, g_accent);
  set(ImGuiCol_SliderGrab, g_accent);
  set(ImGuiCol_SliderGrabActive, Lighten(g_accent, 0.2f));
  set(ImGuiCol_Button, frameBg);
  set(ImGuiCol_ButtonHovered, frameHover);
  set(ImGuiCol_ButtonActive, frameActive);
  set(ImGuiCol_Header, header);
  set(ImGuiCol_HeaderHovered, headerHover);
  set(ImGuiCol_HeaderActive, WithAlpha(g_accent, dark ? 160 : 120));
  set(ImGuiCol_Separator, border);
  set(ImGuiCol_SeparatorHovered, g_accent);
  set(ImGuiCol_SeparatorActive, g_accent);
  set(ImGuiCol_ResizeGrip, 0);
  set(ImGuiCol_ResizeGripHovered, g_accent);
  set(ImGuiCol_ResizeGripActive, g_accent);
  set(ImGuiCol_Tab, frameBg);
  set(ImGuiCol_TabHovered, frameHover);
  set(ImGuiCol_TabActive, header);
  set(ImGuiCol_TabUnfocused, frameBg);
  set(ImGuiCol_TabUnfocusedActive, header);
  set(ImGuiCol_TableHeaderBg, dark ? Rgb(0x2A, 0x2A, 0x2F) : Rgb(0xEC, 0xEC, 0xF1));
  set(ImGuiCol_TableBorderStrong, border);
  set(ImGuiCol_TableBorderLight, border);
  set(ImGuiCol_TableRowBg, 0);
  set(ImGuiCol_TableRowBgAlt, dark ? Rgb(0x26, 0x26, 0x2A) : Rgb(0xF7, 0xF7, 0xFA));
  set(ImGuiCol_TextSelectedBg, WithAlpha(g_accent, 90));
  set(ImGuiCol_DragDropTarget, g_accent);
  set(ImGuiCol_NavHighlight, g_accent);
  set(ImGuiCol_ModalWindowDimBg, dark ? IM_COL32(0, 0, 0, 150) : IM_COL32(0, 0, 0, 80));
}

std::string FindFontFile(const std::vector<const char*>& names) {
  const std::wstring dir = util::GetWindowsFontsDir();
  for (const char* name : names) {
    const std::wstring path = dir + util::Utf8ToWide(name);
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
      return util::WideToUtf8(path);
    }
  }
  return std::string();
}

}  // namespace

ImU32 Success() { return kSuccess; }
ImU32 Warning() { return kWarning; }
ImU32 Starting() { return kStarting; }
ImU32 Danger() { return kDanger; }
ImU32 Neutral() { return kNeutral; }
ImU32 Accent() { return g_accent; }
ImU32 Text() {
  return ImGui::ColorConvertFloat4ToU32(ImGui::GetStyleColorVec4(ImGuiCol_Text));
}
ImU32 TextSecondary() {
  return g_dark ? IM_COL32(0xA6, 0xA6, 0xAD, 0xFF) : IM_COL32(0x5B, 0x5B, 0x63, 0xFF);
}
ImU32 TextTertiary() {
  return g_dark ? IM_COL32(0x6E, 0x6E, 0x76, 0xFF) : IM_COL32(0x8A, 0x8A, 0x92, 0xFF);
}
ImU32 Border() {
  return g_dark ? IM_COL32(0x34, 0x34, 0x3A, 0xFF) : IM_COL32(0xE3, 0xE3, 0xE8, 0xFF);
}
ImU32 CardBg() {
  return g_dark ? IM_COL32(0x23, 0x23, 0x27, 0xFF) : IM_COL32(0xFF, 0xFF, 0xFF, 0xFF);
}
ImU32 FrameBg() {
  return g_dark ? IM_COL32(0x2B, 0x2B, 0x30, 0xFF) : IM_COL32(0xEB, 0xEB, 0xEF, 0xFF);
}
bool IsDark() { return g_dark; }

ImU32 ParseColor(const std::string& hex, ImU32 fallback) {
  std::string value = hex;
  if (!value.empty() && value[0] == '#') {
    value = value.substr(1);
  }
  if (value.size() != 6 && value.size() != 8) {
    return fallback;
  }
  try {
    const unsigned long parsed = std::stoul(value, nullptr, 16);
    if (value.size() == 6) {
      return IM_COL32((parsed >> 16) & 0xFF, (parsed >> 8) & 0xFF, parsed & 0xFF, 255);
    }
    return IM_COL32((parsed >> 16) & 0xFF, (parsed >> 8) & 0xFF, parsed & 0xFF,
                    (parsed >> 24) & 0xFF);
  } catch (...) {
    return fallback;
  }
}

std::string ColorToHex(ImU32 color) {
  char buffer[16];
  snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", (color >> 16) & 0xFF,
           (color >> 8) & 0xFF, color & 0xFF);
  return buffer;
}

bool SystemIsDark() {
  HKEY key = nullptr;
  const wchar_t* path = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
  if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
    return true;
  }
  DWORD value = 1;
  DWORD size = sizeof(value);
  DWORD type = 0;
  const LONG rc = RegQueryValueExW(key, L"AppsUseLightTheme", nullptr, &type,
                                   reinterpret_cast<LPBYTE>(&value), &size);
  RegCloseKey(key);
  if (rc != ERROR_SUCCESS) {
    return true;
  }
  return value == 0;
}

void Apply(const std::string& themeValue, const std::string& accentHex) {
  const bool dark = themeValue == "dark" ||
                    (themeValue != "light" && SystemIsDark());
  g_dark = dark;
  g_accent = ParseColor(accentHex, g_accent);
  ApplyStyleColors();
}

void ApplyAccent(const std::string& accentHex) {
  g_accent = ParseColor(accentHex, g_accent);
  ApplyStyleColors();
}

void ApplyFonts(float scale) {
  scale = std::clamp(scale, 0.25f, 4.0f);
  g_fontScale = scale;

  ImGuiIO& io = ImGui::GetIO();
  io.Fonts->Clear();

  ImVector<ImWchar> ranges;
  ImFontGlyphRangesBuilder builder;
  builder.AddRanges(io.Fonts->GetGlyphRangesChineseSimplifiedCommon());
  builder.AddText("·…—–“”‘’《》【】〈〉→←↑↓✓✗●○■□▲▼◆★☆");
  builder.BuildRanges(&ranges);

  const std::string regular = FindFontFile(
      {"msyh.ttc", "msyh.ttf", "simhei.ttf", "simsun.ttc", "simkai.ttf"});
  const std::string bold = FindFontFile({"msyhbd.ttc", "msyhbd.ttf", "simhei.ttf"});

  ImFontConfig cfg;
  cfg.OversampleH = 2;
  cfg.OversampleV = 2;
  cfg.PixelSnapH = true;

  auto add = [&](const std::string& path, float size) -> ImFont* {
    if (path.empty()) {
      return nullptr;
    }
    return io.Fonts->AddFontFromFileTTF(path.c_str(), size, &cfg, ranges.Data);
  };

  g_fontRegular = add(regular, 16.0f * scale);
  g_fontTitle = add(bold.empty() ? regular : bold, 26.0f * scale);
  g_fontSmall = add(regular, 12.0f * scale);

  const std::string mono =
      FindFontFile({"consola.ttf", "cour.ttf", "lucon.ttf"});
  g_fontMono = add(mono.empty() ? regular : mono, 13.0f * scale);

  if (!g_fontRegular) {
    g_fontRegular = io.Fonts->AddFontDefault();
  }
  if (!g_fontTitle) {
    g_fontTitle = g_fontRegular;
  }
  if (!g_fontSmall) {
    g_fontSmall = g_fontRegular;
  }
  if (!g_fontMono) {
    g_fontMono = g_fontRegular;
  }

  io.FontDefault = g_fontRegular;
  io.Fonts->Build();
}

float CurrentFontScale() { return g_fontScale; }
ImFont* FontRegular() { return g_fontRegular; }
ImFont* FontTitle() { return g_fontTitle; }
ImFont* FontSmall() { return g_fontSmall; }
ImFont* FontMono() { return g_fontMono; }

}  // namespace theme
