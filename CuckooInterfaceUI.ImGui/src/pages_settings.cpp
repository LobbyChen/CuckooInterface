// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "pages.h"

#include "backend.h"
#include "models.h"
#include "theme.h"
#include "widgets.h"

#include <algorithm>
#include <string>
#include <vector>

namespace ui {
namespace {

ImVec4 ToVec4(ImU32 color) { return ImGui::ColorConvertU32ToFloat4(color); }

}  // namespace

void SettingsPage::OnShow() {
  if (pages_.empty()) {
    Refresh();
  }
}

void SettingsPage::OnCoreConnection(bool connected) {
  if (connected) {
    Refresh();
  } else {
    pages_.clear();
    values_.clear();
    initial_.clear();
    dirty_ = false;
  }
}

void SettingsPage::MarkDirty() { dirty_ = true; }

void SettingsPage::Refresh() {
  if (loading_ || !app_.Backend().CoreConnected()) {
    return;
  }
  loading_ = true;

  app_.Backend().CallCore(
      "getSettingsPanel", models::json(),
      [this](const backend::Result& result) {
        loading_ = false;
        if (!result.ok) {
          if (!result.connectionError) {
            app_.Toast("加载设置失败", result.error, true);
          }
          return;
        }

        const auto panel = models::ParseSettingPanel(result.data);
        pages_.clear();
        pages_.push_back(BuildAppearancePage());
        for (const auto& page : panel.pages) {
          pages_.push_back(page);
        }

        values_.clear();
        initial_.clear();
        for (const auto& page : pages_) {
          for (const auto& section : page.sections) {
            for (const auto& setting : section.settings) {
              values_[setting.key] = setting.value;
              initial_[setting.key] = setting.value;
            }
          }
        }

        const bool selectedExists =
            std::any_of(pages_.begin(), pages_.end(),
                        [this](const models::SettingPage& page) {
                          return page.key == selectedKey_;
                        });
        if (selectedKey_.empty() || !selectedExists) {
          selectedKey_ = pages_.empty() ? "" : pages_.front().key;
        }
        dirty_ = false;
      });
}

models::SettingPage SettingsPage::BuildAppearancePage() {
  models::SettingPage page;
  page.key = "appearance";
  page.name = "外观";

  models::SettingSection themeSection;
  themeSection.key = "theme";
  themeSection.name = "主题";
  models::Setting themeSetting;
  themeSetting.key = "theme";
  themeSetting.name = "应用主题";
  themeSetting.description = "选择浅色或深色模式";
  themeSetting.displayName = true;
  themeSetting.displayDescription = true;
  themeSetting.editor.type = "select";
  themeSetting.editor.options = {{models::json("light"), "浅色"},
                                 {models::json("dark"), "深色"},
                                 {models::json("system"), "跟随系统"}};
  themeSetting.value = app_.ThemeValue();
  themeSetting.defaultValue = "system";
  themeSection.settings.push_back(themeSetting);
  page.sections.push_back(themeSection);

  models::SettingSection accentSection;
  accentSection.key = "accentColor";
  accentSection.name = "强调色";
  models::Setting accentSetting;
  accentSetting.key = "accentColor";
  accentSetting.name = "强调色";
  accentSetting.description = "选择界面的主要强调颜色";
  accentSetting.displayName = true;
  accentSetting.editor.type = "color";
  accentSetting.editor.colors = {"#0078D4", "#E81123", "#107C10", "#FFB900",
                                 "#881798"};
  accentSetting.editor.columns = 5;
  accentSetting.value = app_.AccentValue();
  accentSetting.defaultValue = "#0078D4";
  accentSection.settings.push_back(accentSetting);
  page.sections.push_back(accentSection);

  models::SettingSection fontSection;
  fontSection.key = "fontScale";
  fontSection.name = "字号";
  models::Setting fontSetting;
  fontSetting.key = "fontScale";
  fontSetting.name = "字号缩放";
  fontSetting.description = "缩放整个界面（50% - 200%，立即生效）";
  fontSetting.displayName = true;
  fontSetting.editor.type = "slider";
  fontSetting.editor.min = 50;
  fontSetting.editor.max = 200;
  fontSetting.editor.step = 5;
  fontSetting.editor.unit = "%";
  fontSetting.value = app_.FontScale();
  fontSetting.defaultValue = 100.0;
  fontSection.settings.push_back(fontSetting);
  page.sections.push_back(fontSection);

  return page;
}

void SettingsPage::HandleAction(const models::Setting& setting,
                                const models::SettingAction& action) {
  auto it = values_.find(setting.key);
  if (it == values_.end()) {
    return;
  }

  if (action.type == "browse-directory") {
    const std::string picked =
        PickFolder(app_.WindowHandle(), models::ValueToString(it->second));
    if (!picked.empty()) {
      it->second = picked;
      MarkDirty();
    }
  } else if (action.type == "browse-file") {
    const std::string picked =
        OpenFileDialog(app_.WindowHandle(), {{L"所有文件", L"*.*"}});
    if (!picked.empty()) {
      it->second = picked;
      MarkDirty();
    }
  } else if (action.type == "reset") {
    it->second = setting.defaultValue;
    MarkDirty();
  }
}

void SettingsPage::Save() {
  if (!app_.Backend().CoreConnected()) {
    return;
  }

  models::json payload = models::json::object();
  for (const auto& entry : values_) {
    payload[entry.first] = entry.second;
  }

  app_.Backend().CallCore(
      "saveSettings", payload,
      [this](const backend::Result& result) {
        if (!result.ok) {
          app_.Toast("保存设置失败", result.error, true);
          return;
        }

        const auto apply = models::ParseSettingsApplyResult(result.data);
        if (apply.saved) {
          if (values_.count("theme")) {
            app_.ApplyTheme(models::ValueToString(values_["theme"]));
          }
          if (values_.count("accentColor")) {
            app_.ApplyAccent(models::ValueToString(values_["accentColor"]));
          }
          if (values_.count("fontScale") && values_["fontScale"].is_number()) {
            app_.ApplyFontScale(values_["fontScale"].get<float>());
          }
        }
        dirty_ = false;

        if (apply.HasErrors()) {
          std::string message;
          for (const auto& error : apply.errors) {
            message += models::SettingLabel(error.first) + "：" + error.second +
                       "\n";
          }
          app_.Message("部分设置未保存", message);
        }

        if (!apply.requiresRestart.empty()) {
          std::string names;
          for (size_t i = 0; i < apply.requiresRestart.size(); ++i) {
            if (i) {
              names += "、";
            }
            names += models::SettingLabel(apply.requiresRestart[i]);
          }
          app_.Confirm(
              "需要重启 Core",
              "以下设置已保存，重启 Core 后生效：\n" + names + "\n\n是否立即重启？",
              "立即重启", [this] {
                if (!app_.Backend().DaemonConnected()) {
                  app_.Toast("无法自动重启", "Daemon 未连接，无法自动重启 Core。",
                             true);
                  return;
                }
                app_.Backend().CallDaemon(
                    "restartCore", models::json(),
                    [this](const backend::Result& restart) {
                      if (!restart.ok) {
                        app_.Toast("重启 Core 失败", restart.error, true);
                      } else {
                        app_.Toast("正在重启 Core", "设置将在连接恢复后生效。");
                      }
                    });
              });
        } else if (!apply.HasErrors()) {
          app_.Toast("设置已保存", "修改已经应用到 Core。");
        }

        Refresh();
      });
}

void SettingsPage::Draw() {
  ImGui::BeginChild("##settingspage", ImVec2(0, 0));

  const float lineStart = ImGui::GetCursorPosX();
  const float fullWidth = ImGui::GetContentRegionAvail().x;
  ImGui::PushFont(theme::FontTitle());
  ImGui::TextUnformatted("设置");
  ImGui::PopFont();

  const float saveWidth = 88.0f;
  float rightX = lineStart + fullWidth - saveWidth;
  if (dirty_) {
    rightX -= 118.0f;
  }
  ImGui::SameLine(rightX);
  if (dirty_) {
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Warning()));
    ImGui::TextUnformatted("有未保存更改");
    ImGui::PopStyleColor();
    ImGui::SameLine();
  }
  ImGui::BeginDisabled(!dirty_ || !app_.Backend().CoreConnected());
  if (PrimaryButton("保存", ImVec2(saveWidth, 0))) {
    Save();
  }
  ImGui::EndDisabled();

  ImGui::Dummy(ImVec2(0, 10));

  ImGui::BeginChild("##settingsnav", ImVec2(158, 0));
  CardBegin("##navcard", ImVec2(0, 0), 0, 8);
  for (const auto& page : pages_) {
    if (ImGui::Selectable(page.name.c_str(), page.key == selectedKey_,
                          ImGuiSelectableFlags_None, ImVec2(0, 34))) {
      selectedKey_ = page.key;
    }
  }
  if (pages_.empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted("未加载设置");
    ImGui::PopStyleColor();
  }
  CardEnd();
  ImGui::EndChild();

  ImGui::SameLine();

  ImGui::BeginChild("##settingscontent", ImVec2(0, 0));
  CardBegin("##contentcard", ImVec2(0, 0), 0, 18);

  models::SettingPage* selected = nullptr;
  for (auto& page : pages_) {
    if (page.key == selectedKey_) {
      selected = &page;
      break;
    }
  }

  if (selected == nullptr) {
    ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::TextSecondary()));
    ImGui::TextUnformatted(app_.Backend().CoreConnected()
                               ? "请选择左侧的设置页。"
                               : "Core 未连接，恢复连接后会自动重新加载设置。");
    ImGui::PopStyleColor();
  } else {
    ImGui::BeginChild("##settingsscroll", ImVec2(0, 0));
    for (const auto& section : selected->sections) {
      if (section.settings.empty()) {
        continue;
      }
      ImGui::PushStyleColor(ImGuiCol_Text, ToVec4(theme::Text()));
      ImGui::TextUnformatted(section.name.c_str());
      ImGui::PopStyleColor();
      ImGui::Dummy(ImVec2(0, 2));

      for (const auto& setting : section.settings) {
        ImGui::PushID(setting.key.c_str());
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 4));
        auto& value = values_[setting.key];
        const bool changed = DrawSettingEditor(
            setting, value,
            [this, setting](const models::SettingAction& action) {
              HandleAction(setting, action);
            });
        if (changed) {
          MarkDirty();
        }
        ImGui::Dummy(ImVec2(0, 6));
        ImGui::PopID();
      }
      ImGui::Dummy(ImVec2(0, 12));
    }
    ImGui::EndChild();
  }

  CardEnd();
  ImGui::EndChild();

  ImGui::EndChild();
}

}  // namespace ui
