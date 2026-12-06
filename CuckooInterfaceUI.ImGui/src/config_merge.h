// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <string>
#include <vector>

namespace config_merge {

using json = nlohmann::json;

inline bool IsBlank(const std::string& value) {
  return value.find_first_not_of(" \t\r\n") == std::string::npos;
}

// 与旧 WPF 前端 MergeConfigPageUpdate 保持一致：
// 页面保存时以 Core 最新配置为底稿，保留插件运行时维护的字段，并合并命令队列。
inline std::string MergeConfigPageUpdate(const std::string& latestJson,
                                         const std::string& submittedJson) {
  auto parseObject = [](const std::string& text) {
    json parsed = json::parse(IsBlank(text) ? "{}" : text, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
      return json::object();
    }
    return parsed;
  };

  json latest = parseObject(latestJson);
  const json submitted = parseObject(submittedJson);

  static const char* kRuntimeOwned[] = {"runtime_state", "automation_state",
                                        "ui_results", "ui_commands"};
  for (auto it = submitted.begin(); it != submitted.end(); ++it) {
    bool owned = false;
    for (const char* key : kRuntimeOwned) {
      if (it.key() == key) {
        owned = true;
        break;
      }
    }
    if (!owned) {
      latest[it.key()] = it.value();
    }
  }

  std::vector<std::string> completed;
  if (latest.contains("ui_results") && latest["ui_results"].is_array()) {
    for (const auto& item : latest["ui_results"]) {
      if (!item.is_object() || !item.contains("id") || !item["id"].is_string()) {
        continue;
      }
      const std::string id = item["id"].get<std::string>();
      if (!IsBlank(id)) {
        completed.push_back(id);
      }
    }
  }

  json merged = json::array();
  std::vector<std::string> seen;
  auto append = [&](const json& node) {
    if (!node.is_array()) {
      return;
    }
    for (const auto& item : node) {
      if (!item.is_object() || !item.contains("id") ||
          !item["id"].is_string()) {
        continue;
      }
      const std::string id = item["id"].get<std::string>();
      if (IsBlank(id) ||
          std::find(completed.begin(), completed.end(), id) !=
              completed.end() ||
          std::find(seen.begin(), seen.end(), id) != seen.end()) {
        continue;
      }
      seen.push_back(id);
      merged.push_back(item);
    }
  };
  if (latest.contains("ui_commands")) {
    append(latest["ui_commands"]);
  }
  if (submitted.contains("ui_commands")) {
    append(submitted["ui_commands"]);
  }
  latest["ui_commands"] = merged;
  return latest.dump();
}

}  // namespace config_merge
