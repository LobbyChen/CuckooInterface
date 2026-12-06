// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "widgets.h"

#include "text_util.h"
#include "theme.h"

#include <shobjidl.h>
#include <objbase.h>
#include <wrl/client.h>

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <ctime>
#include <cwchar>
#include <mutex>
#include <string>

namespace ui {
namespace {

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

ImU32 Lighten(ImU32 color, float amount) {
  ImVec4 v = ToVec4(color);
  v.x += (1.0f - v.x) * amount;
  v.y += (1.0f - v.y) * amount;
  v.z += (1.0f - v.z) * amount;
  return ImGui::ColorConvertFloat4ToU32(v);
}

ImU32 Darken(ImU32 color, float amount) {
  ImVec4 v = ToVec4(color);
  v.x *= (1.0f - amount);
  v.y *= (1.0f - amount);
  v.z *= (1.0f - amount);
  return ImGui::ColorConvertFloat4ToU32(v);
}

void SettingLabel(const models::Setting& setting) {
  const std::string label =
      (setting.displayName && !setting.name.empty()) ? setting.name : setting.key;
  ImGui::TextUnformatted(label.c_str());
  if (setting.displayDescription && !setting.description.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(setting.description.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
  }
}

std::wstring ShowFileDialog(
    HWND owner, bool save, bool folder,
    const std::vector<std::pair<std::wstring, std::wstring>>& filters,
    const std::wstring& defaultName = L"",
    const std::wstring& initialDir = L"") {
  Microsoft::WRL::ComPtr<IFileDialog> dialog;
  const CLSID clsid = save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog;
  const HRESULT hr = CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER,
                                     IID_PPV_ARGS(&dialog));
  if (FAILED(hr)) {
    return L"";
  }

  FILEOPENDIALOGOPTIONS options = 0;
  dialog->GetOptions(&options);
  options |= FOS_FORCEFILESYSTEM;
  if (folder) options |= FOS_PICKFOLDERS;
  if (save) options |= FOS_OVERWRITEPROMPT;
  dialog->SetOptions(options);

  std::vector<COMDLG_FILTERSPEC> specs;
  specs.reserve(filters.size());
  for (const auto& filter : filters) {
    specs.push_back({filter.first.c_str(), filter.second.c_str()});
  }
  if (!specs.empty()) {
    dialog->SetFileTypes(static_cast<UINT>(specs.size()), specs.data());
  }
  if (!defaultName.empty()) {
    dialog->SetFileName(defaultName.c_str());
  }
  if (!initialDir.empty()) {
    Microsoft::WRL::ComPtr<IShellItem> folderItem;
    if (SUCCEEDED(SHCreateItemFromParsingName(initialDir.c_str(), nullptr,
                                             IID_PPV_ARGS(&folderItem)))) {
      dialog->SetFolder(folderItem.Get());
    }
  }

  if (FAILED(dialog->Show(owner))) {
    return L"";
  }

  Microsoft::WRL::ComPtr<IShellItem> item;
  IShellItem* rawItem = nullptr;
  if (FAILED(dialog->GetResult(&rawItem)) || rawItem == nullptr) {
    return L"";
  }
  item.Attach(rawItem);
  PWSTR path = nullptr;
  if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
    return L"";
  }
  std::wstring result(path);
  CoTaskMemFree(path);
  return result;
}

int ResizeCallback(ImGuiInputTextCallbackData* data) {
  if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
    auto* str = static_cast<std::string*>(data->UserData);
    str->resize(static_cast<size_t>(data->BufTextLen));
    data->Buf = str->data();
  }
  return 0;
}

}  // namespace

bool PrimaryButton(const char* label, const ImVec2& size) {
  const ImU32 accent = theme::Accent();
  ImGui::PushStyleColor(ImGuiCol_Button, ToVec4(accent));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ToVec4(Lighten(accent, 0.15f)));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, ToVec4(Darken(accent, 0.15f)));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
  const bool pressed = ImGui::Button(label, size);
  ImGui::PopStyleColor(4);
  return pressed;
}

bool SecondaryButton(const char* label, const ImVec2& size) {
  return ImGui::Button(label, size);
}

bool DangerButton(const char* label, const ImVec2& size) {
  const ImU32 danger = theme::Danger();
  ImGui::PushStyleColor(ImGuiCol_Button, ToVec4(danger));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ToVec4(Lighten(danger, 0.15f)));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, ToVec4(Darken(danger, 0.15f)));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
  const bool pressed = ImGui::Button(label, size);
  ImGui::PopStyleColor(4);
  return pressed;
}

void CardBegin(const char* id, const ImVec2& size, ImGuiWindowFlags flags,
               float padding) {
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ToVec4(theme::CardBg()));
  ImGui::PushStyleColor(ImGuiCol_Border, ToVec4(theme::Border()));
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padding, padding));
  ImGui::BeginChild(id, size, ImGuiChildFlags_Border, flags);
}

void CardEnd() {
  ImGui::EndChild();
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor(2);
}

void StatusDot(ImU32 color, float radius) {
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const float lineHeight = ImGui::GetTextLineHeight();
  ImGui::GetWindowDrawList()->AddCircleFilled(
      ImVec2(pos.x + radius, pos.y + lineHeight * 0.5f), radius, color);
  ImGui::Dummy(ImVec2(radius * 2, lineHeight));
  ImGui::SameLine(0, 6);
}

void Badge(const char* text, ImU32 bg, ImU32 fg) {
  const ImVec2 textSize = ImGui::CalcTextSize(text);
  const ImVec2 padding(7, 2);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const ImVec2 size(textSize.x + padding.x * 2, textSize.y + padding.y * 2);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), bg, 4.0f);
  draw->AddText(ImVec2(pos.x + padding.x, pos.y + padding.y), fg, text);
  ImGui::Dummy(size);
  ImGui::SameLine(0, 6);
}

void InfoBar(const char* id, const char* title, const std::string& message,
             int severity) {
  const ImU32 color = severity == 3   ? theme::Danger()
                      : severity == 2 ? theme::Warning()
                      : severity == 1 ? theme::Success()
                                      : theme::Accent();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ToVec4(theme::CardBg()));
  ImGui::PushStyleColor(ImGuiCol_Border, ToVec4(color));
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 8.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 1.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12, 9));
  ImGui::BeginChild(id, ImVec2(0, 0),
                    ImGuiChildFlags_Border | ImGuiChildFlags_AutoResizeY,
                    ImGuiWindowFlags_NoScrollbar);
  ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(color));
  ImGui::TextUnformatted(title);
  ImGui::PopStyleColor();
  if (!message.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(message.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
  }
  ImGui::EndChild();
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor(2);
}

bool Toggle(const char* id, bool* value) {
  ImGui::PushID(id);
  const float height = ImGui::GetFrameHeight() * 0.86f;
  const float width = height * 1.9f;
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool pressed = ImGui::InvisibleButton("##toggle", ImVec2(width, height));
  if (pressed && value) {
    *value = !*value;
  }
  const bool hovered = ImGui::IsItemHovered();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImU32 bg = (value && *value)
                       ? theme::Accent()
                       : (hovered ? ImGui::GetColorU32(ImGuiCol_FrameBgHovered)
                                  : ImGui::GetColorU32(ImGuiCol_FrameBg));
  draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), bg,
                      height * 0.5f);
  const float radius = height * 0.5f - 2.0f;
  const float cx = (value && *value) ? pos.x + width - height * 0.5f
                                    : pos.x + height * 0.5f;
  draw->AddCircleFilled(ImVec2(cx, pos.y + height * 0.5f), radius,
                        IM_COL32(255, 255, 255, 255));
  ImGui::PopID();
  return pressed;
}

bool InputTextString(const char* label, std::string* value,
                     ImGuiInputTextFlags flags) {
  if (!value) {
    return false;
  }
  return ImGui::InputText(label, value->data(), static_cast<int>(value->capacity() + 1),
                          flags | ImGuiInputTextFlags_CallbackResize,
                          ResizeCallback, value);
}

bool InputTextStringWithHint(const char* label, const char* hint,
                             std::string* value, ImGuiInputTextFlags flags) {
  if (!value) {
    return false;
  }
  return ImGui::InputTextWithHint(label, hint, value->data(),
                                  static_cast<int>(value->capacity() + 1),
                                  flags | ImGuiInputTextFlags_CallbackResize,
                                  ResizeCallback, value);
}

bool InputTextMultilineString(const char* label, std::string* value,
                              const ImVec2& size, ImGuiInputTextFlags flags) {
  if (!value) {
    return false;
  }
  return ImGui::InputTextMultiline(
      label, value->data(), static_cast<int>(value->capacity() + 1), size,
      flags | ImGuiInputTextFlags_CallbackResize, ResizeCallback, value);
}

bool DrawSettingEditor(
    const models::Setting& setting, models::json& value,
    const std::function<void(const models::SettingAction&)>& onAction) {
  bool changed = false;
  const models::Editor& editor = setting.editor;

  ImGui::PushID(setting.key.c_str());

  if (editor.type == "switch") {
    const std::string label =
        (setting.displayName && !setting.name.empty()) ? setting.name : setting.key;
    const float toggleWidth = ImGui::GetFrameHeight() * 0.86f * 1.9f;
    const float rightX =
        ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - toggleWidth;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label.c_str());
    ImGui::SameLine(rightX);
    bool checked = value.is_boolean() ? value.get<bool>() : false;
    if (Toggle("##value", &checked)) {
      value = checked;
      changed = true;
    }
    if (setting.displayDescription && !setting.description.empty()) {
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextUnformatted(setting.description.c_str());
      ImGui::PopTextWrapPos();
      ImGui::PopStyleColor();
    }
  } else if (editor.type == "select") {
    SettingLabel(setting);
    const std::string current = models::ValueToString(value);
    std::string preview = current;
    for (const auto& option : editor.options) {
      if (models::ValueToString(option.first) == current) {
        preview = option.second;
        break;
      }
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##value", preview.c_str())) {
      for (const auto& option : editor.options) {
        const bool selected = models::ValueToString(option.first) == current;
        if (ImGui::Selectable(option.second.c_str(), selected)) {
          value = option.first;
          changed = true;
        }
        if (selected) {
          ImGui::SetItemDefaultFocus();
        }
      }
      ImGui::EndCombo();
    }
  } else if (editor.type == "slider") {
    SettingLabel(setting);
    double v = value.is_number() ? value.get<double>() : 0.0;
    char format[64];
    if (editor.unit.empty()) {
      snprintf(format, sizeof(format), "%.2f");
    } else {
      snprintf(format, sizeof(format), "%%.2f %s", editor.unit.c_str());
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderScalar("##value", ImGuiDataType_Double, &v, &editor.min,
                            &editor.max, format)) {
      value = v;
      changed = true;
    }
  } else if (editor.type == "color") {
    SettingLabel(setting);
    const std::string current = models::ValueToString(value);
    int index = 0;
    for (const auto& hex : editor.colors) {
      ImGui::PushID(index++);
      const bool selected = hex == current;
      ImGui::PushStyleColor(ImGuiCol_Button, ToVec4(theme::ParseColor(hex, theme::Accent())));
      ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1, 1, 1, 1));
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, selected ? 2.0f : 0.0f);
      if (ImGui::Button("##swatch", ImVec2(30, 30))) {
        value = hex;
        changed = true;
      }
      ImGui::PopStyleVar();
      ImGui::PopStyleColor(2);
      if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", hex.c_str());
      }
      ImGui::PopID();
      ImGui::SameLine();
    }
    ImGui::NewLine();
  } else {  // text
    SettingLabel(setting);
    std::string text = models::ValueToString(value);
    bool textChanged = false;
    if (editor.readOnly) {
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
      ImGui::PushStyleColor(ImGuiCol_FrameBg, ToVec4(theme::FrameBg()));
      if (editor.multiLine) {
        ImGui::InputTextMultiline("##value", text.data(), static_cast<int>(text.capacity() + 1),
                                 ImVec2(-FLT_MIN, 90),
                                 ImGuiInputTextFlags_ReadOnly |
                                     ImGuiInputTextFlags_CallbackResize,
                                 ResizeCallback, &text);
      } else {
        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputText("##value", text.data(), static_cast<int>(text.capacity() + 1),
                         ImGuiInputTextFlags_ReadOnly |
                             ImGuiInputTextFlags_CallbackResize,
                         ResizeCallback, &text);
      }
      ImGui::PopStyleColor(2);
    } else {
      ImGui::SetNextItemWidth(-FLT_MIN);
      if (editor.multiLine) {
        textChanged = InputTextMultilineString("##value", &text,
                                               ImVec2(-FLT_MIN, 90));
      } else {
        textChanged = InputTextString("##value", &text);
      }
      if (textChanged) {
        value = text;
        changed = true;
      }
    }
    if (onAction && !setting.actions.empty()) {
      for (const auto& action : setting.actions) {
        if (SecondaryButton(action.text.c_str())) {
          onAction(action);
        }
        ImGui::SameLine();
      }
      ImGui::NewLine();
    }
  }

  ImGui::PopID();
  return changed;
}

std::string OpenFileDialog(
    HWND owner,
    const std::vector<std::pair<std::wstring, std::wstring>>& filters) {
  return util::WideToUtf8(ShowFileDialog(owner, false, false, filters));
}

std::string SaveFileDialog(
    HWND owner,
    const std::vector<std::pair<std::wstring, std::wstring>>& filters,
    const std::wstring& defaultName) {
  return util::WideToUtf8(
      ShowFileDialog(owner, true, false, filters, defaultName));
}

std::string PickFolder(HWND owner, const std::string& initial) {
  return util::WideToUtf8(ShowFileDialog(owner, false, true, {}, L"",
                                        util::Utf8ToWide(initial)));
}

std::string EscapeCsv(const std::string& value) {
  if (value.find_first_of(",\"\r\n") == std::string::npos) {
    return value;
  }
  std::string out = "\"";
  for (char c : value) {
    if (c == '"') {
      out += "\"\"";
    } else {
      out += c;
    }
  }
  out += '"';
  return out;
}

bool WriteTextFile(const std::string& path,
                   const std::vector<std::string>& lines) {
  const std::wstring widePath = util::Utf8ToWide(path);
  FILE* fp = _wfopen(widePath.c_str(), L"wb");
  if (!fp) {
    return false;
  }
  bool ok = true;
  for (const auto& line : lines) {
    if (fwrite(line.data(), 1, line.size(), fp) != line.size() ||
        fwrite("\r\n", 1, 2, fp) != 2) {
      ok = false;
      break;
    }
  }
  fclose(fp);
  return ok;
}

std::string FormatUnixTime(int64_t seconds, const char* fmt) {
  static std::mutex mutex;
  std::lock_guard<std::mutex> lock(mutex);
  const std::time_t t = static_cast<std::time_t>(seconds);
  std::tm* tmv = std::localtime(&t);
  if (!tmv) {
    return std::string();
  }
  char buffer[128] = {0};
  std::strftime(buffer, sizeof(buffer), fmt, tmv);
  return buffer;
}

std::string FormatDouble(double value, int precision) {
  char buffer[64];
  snprintf(buffer, sizeof(buffer), "%.*f", precision, value);
  return buffer;
}

ImU32 ColorForStatus(models::StatusKind kind) {
  switch (kind) {
    case models::StatusKind::Success:
      return theme::Success();
    case models::StatusKind::Warning:
      return theme::Warning();
    case models::StatusKind::Starting:
      return theme::Starting();
    case models::StatusKind::Danger:
      return theme::Danger();
    default:
      return theme::Neutral();
  }
}

std::string Join(const std::vector<std::string>& parts, const char* sep) {
  std::string out;
  for (size_t i = 0; i < parts.size(); ++i) {
    if (i) {
      out += sep;
    }
    out += parts[i];
  }
  return out;
}

}  // namespace ui
