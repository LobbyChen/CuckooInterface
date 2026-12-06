// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace models {

using json = nlohmann::json;

enum class StatusKind { Neutral, Success, Warning, Danger, Starting };

// ===== JSON helpers =====

inline std::string JStr(const json& j, const char* key,
                        const std::string& fallback = "") {
  if (!j.is_object()) {
    return fallback;
  }
  auto it = j.find(key);
  if (it == j.end() || it->is_null()) {
    return fallback;
  }
  if (it->is_string()) {
    return it->get<std::string>();
  }
  return it->dump();
}

inline bool JBool(const json& j, const char* key, bool fallback = false) {
  if (!j.is_object()) {
    return fallback;
  }
  auto it = j.find(key);
  if (it == j.end() || !it->is_boolean()) {
    return fallback;
  }
  return it->get<bool>();
}

inline double JNum(const json& j, const char* key, double fallback = 0.0) {
  if (!j.is_object()) {
    return fallback;
  }
  auto it = j.find(key);
  if (it == j.end() || !it->is_number()) {
    return fallback;
  }
  return it->get<double>();
}

inline int64_t JInt(const json& j, const char* key, int64_t fallback = 0) {
  if (!j.is_object()) {
    return fallback;
  }
  auto it = j.find(key);
  if (it == j.end() || !it->is_number()) {
    return fallback;
  }
  return it->get<int64_t>();
}

inline std::vector<std::string> JStrArray(const json& j, const char* key) {
  std::vector<std::string> out;
  if (!j.is_object()) {
    return out;
  }
  auto it = j.find(key);
  if (it == j.end() || !it->is_array()) {
    return out;
  }
  for (const auto& item : *it) {
    if (item.is_string()) {
      out.push_back(item.get<std::string>());
    }
  }
  return out;
}

// 把任意 JSON 值转换为可显示文本。
inline std::string ValueToString(const json& v) {
  if (v.is_null()) {
    return "";
  }
  if (v.is_string()) {
    return v.get<std::string>();
  }
  if (v.is_boolean()) {
    return v.get<bool>() ? "true" : "false";
  }
  if (v.is_number()) {
    return v.dump();
  }
  return v.dump();
}

// ===== 概览 =====

struct SystemOverview {
  int totalPlugins = 0;
  int activePlugins = 0;
  int totalKernels = 0;
  int activeKernels = 0;
  int eventCountToday = 0;
  int errorCountToday = 0;
  double cpuUsage = 0;
  double memoryUsageMB = 0;
  std::string uptime;
};

inline SystemOverview ParseOverview(const json& j) {
  SystemOverview o;
  o.totalPlugins = static_cast<int>(JInt(j, "totalPlugins"));
  o.activePlugins = static_cast<int>(JInt(j, "activePlugins"));
  o.totalKernels = static_cast<int>(JInt(j, "totalKernels"));
  o.activeKernels = static_cast<int>(JInt(j, "activeKernels"));
  o.eventCountToday = static_cast<int>(JInt(j, "eventCountToday"));
  o.errorCountToday = static_cast<int>(JInt(j, "errorCountToday"));
  o.cpuUsage = JNum(j, "cpuUsage");
  o.memoryUsageMB = JNum(j, "memoryUsageMB");
  o.uptime = JStr(j, "uptime");
  return o;
}

// ===== 插件 =====

struct PluginInfo {
  std::string id;
  std::string name;
  std::string version = "1.0.0";
  std::string description;
  std::string runtimeType;
  std::string type = "base";  // kernel / base / active
  std::string author;
  bool isEnabled = false;
  bool isLoaded = false;
  bool hasConfigPage = false;
  std::vector<std::string> providedEvents;
  std::vector<std::string> listeners;
};

inline PluginInfo ParsePlugin(const json& j) {
  PluginInfo p;
  p.id = JStr(j, "id");
  p.name = JStr(j, "name");
  p.version = JStr(j, "version", "1.0.0");
  p.description = JStr(j, "description");
  p.runtimeType = JStr(j, "runtimeType");
  p.type = JStr(j, "type", "base");
  p.author = JStr(j, "author");
  p.isEnabled = JBool(j, "isEnabled");
  p.isLoaded = JBool(j, "isLoaded");
  p.hasConfigPage = JBool(j, "hasConfigPage");
  p.providedEvents = JStrArray(j, "providedEvents");
  p.listeners = JStrArray(j, "listeners");
  return p;
}

inline std::vector<PluginInfo> ParsePlugins(const json& j) {
  std::vector<PluginInfo> out;
  if (!j.is_array()) {
    return out;
  }
  for (const auto& item : j) {
    out.push_back(ParsePlugin(item));
  }
  return out;
}

inline std::string PluginTypeText(const std::string& type) {
  if (type == "kernel") return "内核";
  if (type == "base") return "基础";
  if (type == "active") return "应用";
  return "未知";
}

inline std::string PluginRuntimeText(const PluginInfo& p) {
  if (p.runtimeType.empty()) return "—";
  if (p.runtimeType == "python") return "Python";
  if (p.runtimeType == "lua") return "Lua";
  return p.runtimeType;
}

inline std::string PluginStatusText(const PluginInfo& p) {
  if (!p.isEnabled) return "已禁用";
  if (p.isLoaded) return "运行中";
  return "加载失败";
}

inline StatusKind PluginStatusKind(const PluginInfo& p) {
  if (!p.isEnabled) return StatusKind::Neutral;
  if (p.isLoaded) return StatusKind::Success;
  return StatusKind::Danger;
}

inline bool PluginCanToggle(const PluginInfo& p) { return p.type != "kernel"; }
inline bool PluginCanUninstall(const PluginInfo& p) { return p.type != "kernel"; }
inline bool PluginCanOpenSettings(const PluginInfo& p) {
  return p.type == "kernel" || p.hasConfigPage;
}

// ===== 事件 =====

struct EventRecord {
  int64_t timestamp = 0;
  std::string eventName;
  std::string payload = "{}";
  std::string level = "normal";

  StatusKind LevelKind() const {
    if (level == "warning") return StatusKind::Warning;
    if (level == "error") return StatusKind::Danger;
    return StatusKind::Success;
  }

  std::string LevelText() const {
    if (level == "warning") return "警告";
    if (level == "error") return "错误";
    return "正常";
  }
};

inline EventRecord ParseEvent(const json& j) {
  EventRecord e;
  e.timestamp = JInt(j, "timestamp");
  e.eventName = JStr(j, "eventName");
  e.payload = JStr(j, "payload", "{}");
  if (e.payload.empty()) e.payload = "{}";
  e.level = JStr(j, "level", "normal");
  return e;
}

inline std::vector<EventRecord> ParseEvents(const json& j) {
  std::vector<EventRecord> out;
  if (!j.is_array()) {
    return out;
  }
  for (const auto& item : j) {
    out.push_back(ParseEvent(item));
  }
  return out;
}

struct RegisteredEvent {
  std::string eventName;
  std::string provider;
  int listenerCount = 0;
};

inline std::vector<RegisteredEvent> ParseRegisteredEvents(const json& j) {
  std::vector<RegisteredEvent> out;
  if (!j.is_array()) {
    return out;
  }
  for (const auto& item : j) {
    RegisteredEvent e;
    e.eventName = JStr(item, "eventName");
    e.provider = JStr(item, "provider");
    e.listenerCount = static_cast<int>(JInt(item, "listenerCount"));
    out.push_back(std::move(e));
  }
  return out;
}

struct EventOption {
  std::string name;
  std::string defaultPayload = "{}";
};

inline std::vector<EventOption> ParseEventOptions(const json& j) {
  std::vector<EventOption> out;
  if (!j.is_array()) {
    return out;
  }
  for (const auto& item : j) {
    EventOption o;
    o.name = JStr(item, "name");
    o.defaultPayload = JStr(item, "defaultPayload", "{}");
    out.push_back(std::move(o));
  }
  return out;
}

// ===== 日志 =====

struct LogEntry {
  int64_t timestamp = 0;
  std::string level = "INFO";
  std::string message;
  std::string logger;

  std::string LevelUpper() const {
    std::string out = level;
    for (auto& c : out) {
      c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    }
    return out;
  }

  StatusKind LevelKind() const {
    std::string l = LevelUpper();
    if (l == "DEBUG") return StatusKind::Neutral;
    if (l == "WARN") return StatusKind::Warning;
    if (l == "ERROR") return StatusKind::Danger;
    return StatusKind::Success;
  }
};

inline LogEntry ParseLog(const json& j) {
  LogEntry e;
  e.timestamp = JInt(j, "timestamp");
  e.level = JStr(j, "level", "INFO");
  e.message = JStr(j, "message");
  e.logger = JStr(j, "logger");
  return e;
}

inline std::vector<LogEntry> ParseLogs(const json& j) {
  std::vector<LogEntry> out;
  if (!j.is_array()) {
    return out;
  }
  for (const auto& item : j) {
    out.push_back(ParseLog(item));
  }
  return out;
}

// ===== 运行时 =====

struct RuntimeInfo {
  std::string kernelId;
  std::string name;
  std::string kernelVersion;
  std::string runtime;
  std::string status = "stopped";
  bool initialized = false;
  bool loopStarted = false;
  std::string runtimeVersion;
  std::string home;
  std::string source;
  bool embedded = false;
  int pluginCount = 0;
  std::vector<std::string> capabilities;
  std::string lastError;

  std::string RuntimeText() const {
    if (runtime == "python") return "Python";
    if (runtime == "lua") return "Lua";
    return runtime.empty() ? "未知运行时" : runtime;
  }

  std::string StatusText() const {
    if (status == "running") return "运行中";
    if (status == "starting") return "启动中";
    if (status == "stopped") return "已停止";
    if (status == "error") return "异常";
    return status;
  }

  StatusKind StatusKindValue() const {
    if (status == "running") return StatusKind::Success;
    if (status == "starting") return StatusKind::Starting;
    if (status == "error") return StatusKind::Danger;
    return StatusKind::Neutral;
  }

  std::string SourceText() const {
    if (source == "embedded") return "内置运行时";
    if (source == "system") return "系统安装";
    if (source == "config") return "手动选择";
    return "—";
  }

  std::string VersionText() const {
    if (runtimeVersion.empty()) return "Kernel " + kernelVersion;
    return RuntimeText() + " " + runtimeVersion + " · Kernel " + kernelVersion;
  }

  bool SupportsControlPlane() const { return !capabilities.empty(); }

  std::string CapabilitiesText() const {
    if (capabilities.empty()) return "未实现 Runtime Control Plane";
    std::string out;
    for (size_t i = 0; i < capabilities.size(); ++i) {
      if (i) out += " / ";
      out += capabilities[i];
    }
    return out;
  }

  std::string Signature() const {
    return kernelId + ":" + status + ":" + runtimeVersion + ":" + home + ":" +
           std::to_string(pluginCount) + ":" + (loopStarted ? "1" : "0");
  }
};

inline RuntimeInfo ParseRuntime(const json& j) {
  RuntimeInfo r;
  r.kernelId = JStr(j, "kernelId");
  r.name = JStr(j, "name");
  r.kernelVersion = JStr(j, "kernelVersion");
  r.runtime = JStr(j, "runtime");
  r.status = JStr(j, "status", "stopped");
  r.initialized = JBool(j, "initialized");
  r.loopStarted = JBool(j, "loopStarted");
  r.runtimeVersion = JStr(j, "runtimeVersion");
  r.home = JStr(j, "home");
  r.source = JStr(j, "source");
  r.embedded = JBool(j, "embedded");
  r.pluginCount = static_cast<int>(JInt(j, "pluginCount"));
  r.capabilities = JStrArray(j, "capabilities");
  r.lastError = JStr(j, "lastError");
  return r;
}

inline std::vector<RuntimeInfo> ParseRuntimes(const json& j) {
  std::vector<RuntimeInfo> out;
  if (!j.is_array()) {
    return out;
  }
  for (const auto& item : j) {
    out.push_back(ParseRuntime(item));
  }
  return out;
}

struct RuntimeOperation {
  std::string id;
  std::string name;
  std::string description;
};

inline std::vector<RuntimeOperation> ParseRuntimeOperations(const json& j) {
  std::vector<RuntimeOperation> out;
  if (!j.is_array()) {
    return out;
  }
  for (const auto& item : j) {
    RuntimeOperation o;
    o.id = JStr(item, "id");
    o.name = JStr(item, "name");
    o.description = JStr(item, "description");
    out.push_back(std::move(o));
  }
  return out;
}

// ===== 设置面板 =====

struct SettingAction {
  std::string key;
  std::string type;  // browse-file / browse-directory / reset / refresh-runtime / browse-runtime / apply-runtime
  std::string text;
};

struct Editor {
  std::string type = "text";  // text / slider / switch / select / color
  bool readOnly = false;
  bool multiLine = false;
  std::string placeholder;
  std::string unit;
  double min = 0;
  double max = 100;
  double step = 0;
  int columns = 0;
  std::vector<std::pair<json, std::string>> options;  // value, text
  std::vector<std::string> colors;
};

inline Editor ParseEditor(const json& j) {
  Editor e;
  e.type = JStr(j, "type", "text");
  e.readOnly = JBool(j, "readOnly");
  e.multiLine = JBool(j, "multiLine");
  e.placeholder = JStr(j, "placeholder");
  e.unit = JStr(j, "unit");
  e.min = JNum(j, "min", 0);
  e.max = JNum(j, "max", 100);
  e.step = JNum(j, "step", 0);
  e.columns = static_cast<int>(JInt(j, "columns"));
  if (j.is_object() && j.contains("options") && j["options"].is_array()) {
    for (const auto& option : j["options"]) {
      e.options.emplace_back(option.contains("value") ? option["value"] : json(),
                             JStr(option, "text"));
    }
  }
  if (j.is_object() && j.contains("colors") && j["colors"].is_array()) {
    for (const auto& color : j["colors"]) {
      if (color.is_string()) {
        e.colors.push_back(color.get<std::string>());
      }
    }
  }
  return e;
}

struct Setting {
  std::string key;
  std::string name;
  std::string description;
  bool displayName = false;
  bool displayDescription = false;
  Editor editor;
  std::vector<SettingAction> actions;
  json value;
  json defaultValue;
};

inline Setting ParseSetting(const json& j) {
  Setting s;
  s.key = JStr(j, "key");
  s.name = JStr(j, "name");
  s.description = JStr(j, "description");
  s.displayName = JBool(j, "displayName");
  s.displayDescription = JBool(j, "displayDescription");
  if (j.is_object() && j.contains("editor")) {
    s.editor = ParseEditor(j["editor"]);
  }
  if (j.is_object() && j.contains("actions") && j["actions"].is_array()) {
    for (const auto& action : j["actions"]) {
      SettingAction a;
      a.key = JStr(action, "key");
      a.type = JStr(action, "type");
      a.text = JStr(action, "text");
      s.actions.push_back(std::move(a));
    }
  }
  s.value = j.is_object() && j.contains("value") ? j["value"] : json();
  s.defaultValue =
      j.is_object() && j.contains("defaultValue") ? j["defaultValue"] : json();
  return s;
}

struct SettingSection {
  std::string key;
  std::string name;
  std::vector<Setting> settings;
};

struct SettingPage {
  std::string key;
  std::string name;
  std::vector<SettingSection> sections;
};

struct SettingPanel {
  std::vector<SettingPage> pages;
};

inline SettingPanel ParseSettingPanel(const json& j) {
  SettingPanel panel;
  if (!j.is_object() || !j.contains("pages") || !j["pages"].is_array()) {
    return panel;
  }
  for (const auto& pageJson : j["pages"]) {
    SettingPage page;
    page.key = JStr(pageJson, "key");
    page.name = JStr(pageJson, "name");
    if (pageJson.contains("sections") && pageJson["sections"].is_array()) {
      for (const auto& sectionJson : pageJson["sections"]) {
        SettingSection section;
        section.key = JStr(sectionJson, "key");
        section.name = JStr(sectionJson, "name");
        if (sectionJson.contains("settings") && sectionJson["settings"].is_array()) {
          for (const auto& settingJson : sectionJson["settings"]) {
            section.settings.push_back(ParseSetting(settingJson));
          }
        }
        page.sections.push_back(std::move(section));
      }
    }
    panel.pages.push_back(std::move(page));
  }
  return panel;
}

// ===== 插件配置 =====

struct PluginConfig {
  std::string pluginId;
  std::string config;
  std::string configPage;

  bool HasConfigPage() const { return !configPage.empty(); }
};

inline PluginConfig ParsePluginConfig(const json& j) {
  PluginConfig c;
  c.pluginId = JStr(j, "pluginId");
  c.config = JStr(j, "config");
  c.configPage = JStr(j, "configPage");
  return c;
}

// ===== 设置保存结果 =====

// 设置 key 的中文显示名。
inline std::string SettingLabel(const std::string& key) {
  if (key == "autoStart") return "开机自启动";
  if (key == "singleInstance") return "单实例";
  if (key == "logLevel") return "日志级别";
  if (key == "logMaxSize") return "日志大小";
  if (key == "logCompress") return "日志压缩";
  if (key == "autoLoadPlugins") return "自动加载插件";
  if (key == "continueOnError") return "加载失败继续";
  if (key == "pluginDir") return "插件目录";
  if (key == "theme") return "主题";
  if (key == "accentColor") return "强调色";
  if (key == "fontScale") return "字号缩放";
  if (key == "config") return "配置";
  return key;
}

struct SettingsApplyResult {
  bool saved = false;
  std::vector<std::string> applied;
  std::vector<std::string> requiresRestart;
  std::vector<std::pair<std::string, std::string>> errors;

  bool HasErrors() const { return !errors.empty(); }
};

inline SettingsApplyResult ParseSettingsApplyResult(const json& j) {
  SettingsApplyResult r;
  r.saved = JBool(j, "saved");
  if (j.is_object() && j.contains("applied") && j["applied"].is_array()) {
    for (const auto& item : j["applied"]) {
      if (item.is_string()) r.applied.push_back(item.get<std::string>());
    }
  }
  if (j.is_object() && j.contains("requiresRestart") &&
      j["requiresRestart"].is_array()) {
    for (const auto& item : j["requiresRestart"]) {
      if (item.is_string()) r.requiresRestart.push_back(item.get<std::string>());
    }
  }
  if (j.is_object() && j.contains("errors") && j["errors"].is_object()) {
    for (auto it = j["errors"].begin(); it != j["errors"].end(); ++it) {
      r.errors.emplace_back(it.key(), it.value().is_string()
                                            ? it.value().get<std::string>()
                                            : it.value().dump());
    }
  }
  return r;
}

}  // namespace models
