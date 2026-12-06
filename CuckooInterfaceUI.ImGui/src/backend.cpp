// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "backend.h"

#include "text_util.h"

#include <windows.h>

#include <array>
#include <cwchar>
#include <memory>
#include <vector>

namespace backend {
namespace {

constexpr uint8_t kPacketMarker = 0x6F;
constexpr uint32_t kMaxPayload = 1024 * 1024;
constexpr DWORD kConnectTimeoutMs = 1500;
constexpr int kConnectAttempts = 3;
constexpr DWORD kIoTimeoutMs = 5000;

const std::array<uint32_t, 256>& CrcTable() {
  static const std::array<uint32_t, 256> table = [] {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; ++i) {
      uint32_t c = i;
      for (int k = 0; k < 8; ++k) {
        c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
      }
      t[i] = c;
    }
    return t;
  }();
  return table;
}

uint32_t Crc32(const uint8_t* data, size_t len) {
  const auto& table = CrcTable();
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; ++i) {
    crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
  }
  return ~crc;
}

std::wstring NormalizePipeName(const std::wstring& value,
                               const std::wstring& fallback) {
  std::wstring name = value;
  const size_t begin = name.find_first_not_of(L" \t\r\n");
  const size_t end = name.find_last_not_of(L" \t\r\n");
  if (begin == std::wstring::npos) {
    return fallback;
  }
  name = name.substr(begin, end - begin + 1);

  for (const wchar_t* prefix : {L"\\\\.\\pipe\\", L"\\\\?\\pipe\\"}) {
    const size_t len = wcslen(prefix);
    if (name.size() >= len && _wcsnicmp(name.c_str(), prefix, len) == 0) {
      name = name.substr(len);
      break;
    }
  }
  return name.empty() ? fallback : name;
}

HANDLE ConnectPipe(const std::wstring& name, DWORD timeoutMs) {
  const std::wstring full = L"\\\\.\\pipe\\" + name;
  if (!WaitNamedPipeW(full.c_str(), timeoutMs)) {
    return INVALID_HANDLE_VALUE;
  }
  return CreateFileW(full.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                     OPEN_EXISTING, 0, nullptr);
}

bool WriteAll(HANDLE handle, const void* data, size_t size) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  size_t offset = 0;
  while (offset < size) {
    DWORD written = 0;
    if (!WriteFile(handle, bytes + offset, static_cast<DWORD>(size - offset),
                   &written, nullptr)) {
      return false;
    }
    if (written == 0) {
      return false;
    }
    offset += written;
  }
  return true;
}

bool ReadAll(HANDLE handle, void* data, size_t size) {
  auto* bytes = static_cast<uint8_t*>(data);
  size_t offset = 0;
  while (offset < size) {
    DWORD read = 0;
    if (!ReadFile(handle, bytes + offset, static_cast<DWORD>(size - offset),
                  &read, nullptr)) {
      return false;
    }
    if (read == 0) {
      return false;
    }
    offset += read;
  }
  return true;
}

bool WritePacket(HANDLE handle, const std::string& payload) {
  if (payload.size() > kMaxPayload) {
    return false;
  }
  const uint32_t length = static_cast<uint32_t>(payload.size());
  const uint32_t crc =
      Crc32(reinterpret_cast<const uint8_t*>(payload.data()), payload.size());

  std::vector<uint8_t> packet;
  packet.reserve(1 + 4 + payload.size() + 4);
  packet.push_back(kPacketMarker);
  packet.push_back(static_cast<uint8_t>((length >> 24) & 0xFF));
  packet.push_back(static_cast<uint8_t>((length >> 16) & 0xFF));
  packet.push_back(static_cast<uint8_t>((length >> 8) & 0xFF));
  packet.push_back(static_cast<uint8_t>(length & 0xFF));
  packet.insert(packet.end(), payload.begin(), payload.end());
  packet.push_back(static_cast<uint8_t>((crc >> 24) & 0xFF));
  packet.push_back(static_cast<uint8_t>((crc >> 16) & 0xFF));
  packet.push_back(static_cast<uint8_t>((crc >> 8) & 0xFF));
  packet.push_back(static_cast<uint8_t>(crc & 0xFF));

  return WriteAll(handle, packet.data(), packet.size());
}

bool ReadPacket(HANDLE handle, std::string* payload) {
  uint8_t marker = 0;
  if (!ReadAll(handle, &marker, 1) || marker != kPacketMarker) {
    return false;
  }
  uint8_t lengthBytes[4];
  if (!ReadAll(handle, lengthBytes, 4)) {
    return false;
  }
  const uint32_t length = (static_cast<uint32_t>(lengthBytes[0]) << 24) |
                          (static_cast<uint32_t>(lengthBytes[1]) << 16) |
                          (static_cast<uint32_t>(lengthBytes[2]) << 8) |
                          static_cast<uint32_t>(lengthBytes[3]);
  if (length > kMaxPayload) {
    return false;
  }
  payload->resize(length);
  if (length > 0 && !ReadAll(handle, payload->data(), length)) {
    return false;
  }
  uint8_t crcBytes[4];
  if (!ReadAll(handle, crcBytes, 4)) {
    return false;
  }
  const uint32_t expected = (static_cast<uint32_t>(crcBytes[0]) << 24) |
                            (static_cast<uint32_t>(crcBytes[1]) << 16) |
                            (static_cast<uint32_t>(crcBytes[2]) << 8) |
                            static_cast<uint32_t>(crcBytes[3]);
  const uint32_t actual = Crc32(
      reinterpret_cast<const uint8_t*>(payload->data()), payload->size());
  return expected == actual;
}

}  // namespace

Client& Client::Instance() {
  static Client client;
  return client;
}

void Client::ConfigurePipeNames(const std::wstring& core,
                                const std::wstring& daemon) {
  corePipe_ = NormalizePipeName(core, L"CuckooCoreInterfaceBridge");
  daemonPipe_ = NormalizePipeName(daemon, L"CuckooDaemonInterfaceBridge");
}

void Client::Start() {
  if (worker_.joinable()) {
    return;
  }
  stopping_ = false;
  worker_ = std::thread(&Client::WorkerMain, this);
}

void Client::Stop() {
  {
    std::lock_guard<std::mutex> lock(jobMu_);
    stopping_ = true;
  }
  jobCv_.notify_all();
  if (worker_.joinable()) {
    worker_.join();
  }
  std::lock_guard<std::mutex> lock(uiMu_);
  uiQueue_.clear();
}

void Client::Submit(std::function<void(Client&)> job) {
  {
    std::lock_guard<std::mutex> lock(jobMu_);
    jobs_.push_back(std::move(job));
  }
  jobCv_.notify_one();
}

void Client::Post(std::function<void()> fn) {
  std::lock_guard<std::mutex> lock(uiMu_);
  uiQueue_.push_back(std::move(fn));
}

void Client::DrainUiQueue() {
  std::deque<std::function<void()>> queue;
  {
    std::lock_guard<std::mutex> lock(uiMu_);
    queue.swap(uiQueue_);
  }
  for (auto& fn : queue) {
    if (fn) {
      fn();
    }
  }
}

void Client::WorkerMain() {
  for (;;) {
    std::function<void(Client&)> job;
    {
      std::unique_lock<std::mutex> lock(jobMu_);
      jobCv_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
      if (stopping_ && jobs_.empty()) {
        return;
      }
      job = std::move(jobs_.front());
      jobs_.pop_front();
    }
    if (job) {
      try {
        job(*this);
      } catch (const std::exception&) {
        // 单个任务失败不应终止工作线程；调用方的 done 回调不会执行，
        // 由页面自身的加载状态超时恢复。
      }
    }
  }
}

void Client::SetConnected(bool daemonPipe, bool connected) {
  if (daemonPipe) {
    daemonConnected_.store(connected);
  } else {
    coreConnected_.store(connected);
  }
}

Result Client::InvokeSync(bool daemon, const std::string& method,
                          const json& params) {
  Result result;

  const std::wstring& pipeName = daemon ? daemonPipe_ : corePipe_;
  const int64_t id = ++requestId_;

  json request;
  request["id"] = id;
  request["method"] = method;
  if (!params.is_null()) {
    request["params"] = params;
  }
  const std::string payload = request.dump();
  if (payload.size() > kMaxPayload) {
    result.error = "IPC 请求过大";
    return result;
  }

  HANDLE handle = INVALID_HANDLE_VALUE;
  for (int attempt = 1; attempt <= kConnectAttempts; ++attempt) {
    handle = ConnectPipe(pipeName, kConnectTimeoutMs);
    if (handle != INVALID_HANDLE_VALUE) {
      break;
    }
    if (attempt < kConnectAttempts) {
      Sleep(150 * static_cast<DWORD>(attempt));
    }
  }

  if (handle == INVALID_HANDLE_VALUE) {
    SetConnected(daemon, false);
    result.connectionError = true;
    result.error = daemon ? "无法连接到 Cuckoo Daemon。" : "无法连接到 Cuckoo Core。";
    return result;
  }

  COMMTIMEOUTS timeouts{};
  timeouts.ReadTotalTimeoutConstant = kIoTimeoutMs;
  timeouts.WriteTotalTimeoutConstant = kIoTimeoutMs;
  SetCommTimeouts(handle, &timeouts);

  std::string response;
  const bool exchange = WritePacket(handle, payload) && ReadPacket(handle, &response);
  CloseHandle(handle);

  if (!exchange) {
    SetConnected(daemon, false);
    result.connectionError = true;
    result.error = daemon ? "无法连接到 Cuckoo Daemon。" : "无法连接到 Cuckoo Core。";
    return result;
  }

  SetConnected(daemon, true);

  json parsed = json::parse(response.begin(), response.end(), nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) {
    result.error = "IPC 响应无效";
    return result;
  }
  if (!parsed.contains("id") || !parsed["id"].is_number() ||
      parsed["id"].get<int64_t>() != id) {
    result.error = "IPC 响应 id 不匹配";
    return result;
  }
  if (!parsed.value("success", false)) {
    result.error = "后端请求失败";
    if (parsed.contains("error") && parsed["error"].is_string()) {
      result.error = parsed["error"].get<std::string>();
    }
    return result;
  }

  result.ok = true;
  if (parsed.contains("data")) {
    result.data = parsed["data"];
  }
  return result;
}

void Client::CallCore(const std::string& method, json params,
                      std::function<void(const Result&)> done) {
  Submit([this, method, params = std::move(params),
          done = std::move(done)](Client& client) {
    Result result = client.InvokeSync(false, method, params);
    auto boxed = std::make_shared<Result>(std::move(result));
    client.Post([done = std::move(done), boxed]() {
      if (done) {
        done(*boxed);
      }
    });
  });
}

void Client::CallDaemon(const std::string& method, json params,
                        std::function<void(const Result&)> done) {
  Submit([this, method, params = std::move(params),
          done = std::move(done)](Client& client) {
    Result result = client.InvokeSync(true, method, params);
    auto boxed = std::make_shared<Result>(std::move(result));
    client.Post([done = std::move(done), boxed]() {
      if (done) {
        done(*boxed);
      }
    });
  });
}

}  // namespace backend
