# Copyright (C) 2026 LobbyChen
# SPDX-License-Identifier: AGPL-3.0-only
#
# CuckooInterfaceUI -- Dear ImGui (Win32 + D3D11) frontend.
#
# First configure needs network access: Dear ImGui, nlohmann/json and the
# Microsoft.Web.WebView2 native SDK are downloaded automatically.
#
# Usage (Windows, from a VS Developer prompt):
#   cmake -B build -S .
#   cmake --build build --config Release

cmake_minimum_required(VERSION 3.20)
project(CuckooInterfaceUI LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# ---------------------------------------------------------------------------
# Dear ImGui
# ---------------------------------------------------------------------------
FetchContent_Declare(imgui
  URL https://github.com/ocornut/imgui/archive/refs/tags/v1.90.9.tar.gz
)
FetchContent_MakeAvailable(imgui)

add_library(imgui_lib STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)
target_include_directories(imgui_lib PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui_lib PUBLIC d3d11 dxgi d3dcompiler dwmapi)

# ---------------------------------------------------------------------------
# nlohmann/json
# ---------------------------------------------------------------------------
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
FetchContent_Declare(nlohmann_json
  URL https://github.com/nlohmann/json/archive/refs/tags/v3.11.3.tar.gz
)
FetchContent_MakeAvailable(nlohmann_json)

# ---------------------------------------------------------------------------
# Microsoft.Web.WebView2 native SDK (NuGet package)
# ---------------------------------------------------------------------------
set(WEBVIEW2_VERSION "1.0.4314.35" CACHE STRING "Microsoft.Web.WebView2 NuGet version")
set(WEBVIEW2_DIR "${CMAKE_BINARY_DIR}/_deps/webview2-${WEBVIEW2_VERSION}")

if(NOT EXISTS "${WEBVIEW2_DIR}/build/native/include/WebView2.h")
  message(STATUS "Downloading Microsoft.Web.WebView2 ${WEBVIEW2_VERSION} ...")
  file(DOWNLOAD
    "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/${WEBVIEW2_VERSION}"
    "${WEBVIEW2_DIR}/webview2.zip"
    TLS_VERIFY ON
    STATUS WEBVIEW2_DOWNLOAD_STATUS)
  list(GET WEBVIEW2_DOWNLOAD_STATUS 0 WEBVIEW2_DOWNLOAD_CODE)
  if(NOT WEBVIEW2_DOWNLOAD_CODE EQUAL 0)
    list(GET WEBVIEW2_DOWNLOAD_STATUS 1 WEBVIEW2_DOWNLOAD_MESSAGE)
    message(FATAL_ERROR "WebView2 SDK download failed: ${WEBVIEW2_DOWNLOAD_MESSAGE}")
  endif()
  file(ARCHIVE_EXTRACT INPUT "${WEBVIEW2_DIR}/webview2.zip" DESTINATION "${WEBVIEW2_DIR}")
endif()

# ---------------------------------------------------------------------------
# Application
# ---------------------------------------------------------------------------
add_executable(CuckooInterfaceUI WIN32
  src/main.cpp
  src/app.cpp
  src/backend.cpp
  src/theme.cpp
  src/widgets.cpp
  src/webview.cpp
  src/pages_home.cpp
  src/pages_plugins.cpp
  src/pages_config.cpp
  src/pages_events.cpp
  src/pages_logs.cpp
  src/pages_settings.cpp
  src/pages_about.cpp
)

set_target_properties(CuckooInterfaceUI PROPERTIES OUTPUT_NAME "CuckooInterfaceUI")

target_include_directories(CuckooInterfaceUI PRIVATE
  src
  "${WEBVIEW2_DIR}/build/native/include"
)

target_link_libraries(CuckooInterfaceUI PRIVATE
  imgui_lib
  nlohmann_json::nlohmann_json
  "${WEBVIEW2_DIR}/build/native/x64/WebView2LoaderStatic.lib"
  d3d11 dxgi d3dcompiler dwmapi
  shlwapi ole32 oleaut32 comdlg32 shell32 advapi32 version gdi32 user32 uuid
)

if(MSVC)
  target_compile_options(CuckooInterfaceUI PRIVATE /W3 /EHsc /utf-8)
  target_compile_definitions(CuckooInterfaceUI PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_compile_definitions(imgui_lib PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  # Static CRT: the UI is shipped as a single exe without the VC++ redist.
  set_property(TARGET CuckooInterfaceUI PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  set_property(TARGET imgui_lib PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
  target_compile_definitions(CuckooInterfaceUI PRIVATE
    NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_options(CuckooInterfaceUI PRIVATE -static -static-libgcc -static-libstdc++)
endif()
