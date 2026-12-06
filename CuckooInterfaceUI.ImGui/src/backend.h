// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <nlohmann/json.hpp>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace backend {

using json = nlohmann::json;

struct Result {
  bool ok = false;
  json data;
  std::string error;
  bool connectionError = false;
};

// 与 Core / Daemon 的命名管道客户端。
//
// 协议与 Go 端一致：
//   [0x6F][uint32 payload length, big endian][JSON payload][CRC32]
//
// 所有 IPC 调用都在单个工作线程上执行，结果通过 Post 回到 UI 线程，
// 保证 UI 永不阻塞。
class Client {
 public:
  static Client& Instance();

  void ConfigurePipeNames(const std::wstring& core, const std::wstring& daemon);

  void Start();
  void Stop();

  // 必须在 UI 线程每帧调用一次。
  void DrainUiQueue();

  void Submit(std::function<void(Client&)> job);
  void Post(std::function<void()> fn);

  void CallCore(const std::string& method, json params,
                std::function<void(const Result&)> done);
  void CallDaemon(const std::string& method, json params,
                  std::function<void(const Result&)> done);

  // 在工作线程上同步执行一次 IPC 调用。
  Result InvokeSync(bool daemon, const std::string& method, const json& params);

  bool CoreConnected() const { return coreConnected_.load(); }
  bool DaemonConnected() const { return daemonConnected_.load(); }

  const std::wstring& CorePipe() const { return corePipe_; }
  const std::wstring& DaemonPipe() const { return daemonPipe_; }

 private:
  Client() = default;

  void WorkerMain();
  void SetConnected(bool daemonPipe, bool connected);

  std::wstring corePipe_ = L"CuckooCoreInterfaceBridge";
  std::wstring daemonPipe_ = L"CuckooDaemonInterfaceBridge";

  std::atomic<bool> coreConnected_{false};
  std::atomic<bool> daemonConnected_{false};

  std::mutex jobMu_;
  std::condition_variable jobCv_;
  std::deque<std::function<void(Client&)>> jobs_;
  bool stopping_ = false;
  std::thread worker_;

  std::mutex uiMu_;
  std::deque<std::function<void()>> uiQueue_;

  std::atomic<int64_t> requestId_{0};
};

}  // namespace backend
