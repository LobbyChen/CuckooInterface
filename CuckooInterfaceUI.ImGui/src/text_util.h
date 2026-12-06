// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <windows.h>

#include <string>

namespace util {

inline std::wstring Utf8ToWide(const std::string& value) {
  if (value.empty()) {
    return std::wstring();
  }
  const int size = MultiByteToWideChar(CP_UTF8, 0, value.data(),
                                       static_cast<int>(value.size()), nullptr, 0);
  if (size <= 0) {
    return std::wstring();
  }
  std::wstring out(static_cast<size_t>(size), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                      out.data(), size);
  return out;
}

inline std::string WideToUtf8(const std::wstring& value) {
  if (value.empty()) {
    return std::string();
  }
  const int size = WideCharToMultiByte(CP_UTF8, 0, value.data(),
                                       static_cast<int>(value.size()), nullptr, 0,
                                       nullptr, nullptr);
  if (size <= 0) {
    return std::string();
  }
  std::string out(static_cast<size_t>(size), '\0');
  WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                      out.data(), size, nullptr, nullptr);
  return out;
}

inline std::wstring ExecutableDir() {
  wchar_t buffer[MAX_PATH] = {0};
  const DWORD len = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
  if (len == 0 || len == MAX_PATH) {
    return L".";
  }
  std::wstring path(buffer, len);
  const size_t pos = path.find_last_of(L"\\/");
  return pos == std::wstring::npos ? std::wstring(L".") : path.substr(0, pos);
}

inline std::wstring GetWindowsFontsDir() {
  wchar_t dir[MAX_PATH] = {0};
  const UINT len = GetWindowsDirectoryW(dir, MAX_PATH);
  if (len == 0) {
    return L"C:\\Windows\\Fonts\\";
  }
  return std::wstring(dir, len) + L"\\Fonts\\";
}

}  // namespace util
