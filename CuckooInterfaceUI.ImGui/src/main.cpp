// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
#include "app.h"
#include "text_util.h"
#include "theme.h"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <objbase.h>
#include <shellapi.h>
#include <tchar.h>
#include <windows.h>

#include <string>

// Direct3D 全局对象
static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static UINT g_ResizeWidth = 0;
static UINT g_ResizeHeight = 0;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
// 系统 DPI 缩放：字体与初始窗口尺寸按比例放大（ImGui 1.90 无自动 DPI 缩放）。
static float g_dpiScale = 1.0f;

static bool CreateDeviceD3D(HWND hWnd);
static void CleanupDeviceD3D();
static void CreateRenderTarget();
static void CleanupRenderTarget();
static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd,
                                                            UINT msg,
                                                            WPARAM wParam,
                                                            LPARAM lParam);

// 支持 "-name value" 与 "-name=value" 两种写法。
static std::wstring TakeArgValue(int& index, int argc, wchar_t** argv,
                                const wchar_t* name) {
  const std::wstring arg = argv[index];
  if (_wcsicmp(arg.c_str(), name) == 0) {
    if (index + 1 < argc) {
      return argv[++index];
    }
    return L"";
  }
  const std::wstring prefix = std::wstring(name) + L"=";
  if (arg.size() > prefix.size() &&
      _wcsnicmp(arg.c_str(), prefix.c_str(), prefix.size()) == 0) {
    return arg.substr(prefix.size());
  }
  return L"";
}

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
  std::wstring corePipe;
  std::wstring daemonPipe;
  {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
      for (int i = 1; i < argc; ++i) {
        std::wstring value = TakeArgValue(i, argc, argv, L"-corepipe");
        if (!value.empty()) {
          corePipe = value;
          continue;
        }
        value = TakeArgValue(i, argc, argv, L"-daemonpipe");
        if (!value.empty()) {
          daemonPipe = value;
          continue;
        }
      }
      LocalFree(argv);
    }
  }

  ImGui_ImplWin32_EnableDpiAwareness();
  // WebView2 与文件对话框都需要 COM；UI 线程使用 STA。
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  g_dpiScale = GetDpiForSystem() / 96.0f;
  if (g_dpiScale < 1.0f) {
    g_dpiScale = 1.0f;
  }

  WNDCLASSEXW wc = {sizeof(wc),
                    CS_CLASSDC,
                    WndProc,
                    0L,
                    0L,
                    hInstance,
                    LoadIconW(nullptr, IDI_APPLICATION),
                    LoadCursorW(nullptr, IDC_ARROW),
                    nullptr,
                    nullptr,
                    L"CuckooInterfaceUIImgui",
                    nullptr};
  RegisterClassExW(&wc);

  const int width = static_cast<int>(1180 * g_dpiScale);
  const int height = static_cast<int>(740 * g_dpiScale);
  RECT workArea{};
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
  const int x = workArea.left + ((workArea.right - workArea.left) - width) / 2;
  const int y = workArea.top + ((workArea.bottom - workArea.top) - height) / 2;

  HWND hwnd = CreateWindowW(wc.lpszClassName, L"CuckooInterface",
                            WS_OVERLAPPEDWINDOW, x, y, width, height, nullptr,
                            nullptr, wc.hInstance, nullptr);
  if (!hwnd) {
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    CoUninitialize();
    return 1;
  }

  BOOL useDarkTitleBar = TRUE;
  // DWMWA_USE_IMMERSIVE_DARK_MODE = 20
  DwmSetWindowAttribute(hwnd, 20, &useDarkTitleBar, sizeof(useDarkTitleBar));

  if (!CreateDeviceD3D(hwnd)) {
    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    CoUninitialize();
    return 1;
  }

  ShowWindow(hwnd, SW_SHOWDEFAULT);
  UpdateWindow(hwnd);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
  io.IniFilename = nullptr;

  ImGui_ImplWin32_Init(hwnd);
  ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

  {
    ui::App app;
    app.Init(hwnd, corePipe, daemonPipe);

    bool done = false;
    while (!done) {
      MSG msg;
      while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        if (msg.message == WM_QUIT) {
          done = true;
        }
      }
      if (done) {
        break;
      }

      if (g_ResizeWidth != 0 && g_ResizeHeight != 0) {
        CleanupRenderTarget();
        g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight,
                                   DXGI_FORMAT_UNKNOWN, 0);
        g_ResizeWidth = g_ResizeHeight = 0;
        CreateRenderTarget();
      }

      if (app.ConsumeFontReload()) {
        theme::ApplyFonts(app.FontScale() / 100.0f * g_dpiScale);
        ImGui_ImplDX11_InvalidateDeviceObjects();
        ImGui_ImplDX11_CreateDeviceObjects();
      }

      ImGui_ImplDX11_NewFrame();
      ImGui_ImplWin32_NewFrame();
      ImGui::NewFrame();

      app.Frame();

      ImGui::Render();
      const float clearColor[4] = {0.10f, 0.10f, 0.11f, 1.0f};
      g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView,
                                             nullptr);
      g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView,
                                                clearColor);
      ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

      g_pSwapChain->Present(1, 0);
    }

    app.Shutdown();
  }

  ImGui_ImplDX11_Shutdown();
  ImGui_ImplWin32_Shutdown();
  ImGui::DestroyContext();

  CleanupDeviceD3D();
  DestroyWindow(hwnd);
  UnregisterClassW(wc.lpszClassName, wc.hInstance);
  CoUninitialize();
  return 0;
}

static bool CreateDeviceD3D(HWND hWnd) {
  DXGI_SWAP_CHAIN_DESC sd;
  ZeroMemory(&sd, sizeof(sd));
  sd.BufferCount = 2;
  sd.BufferDesc.Width = 0;
  sd.BufferDesc.Height = 0;
  sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  sd.BufferDesc.RefreshRate.Numerator = 60;
  sd.BufferDesc.RefreshRate.Denominator = 1;
  sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
  sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  sd.OutputWindow = hWnd;
  sd.SampleDesc.Count = 1;
  sd.SampleDesc.Quality = 0;
  sd.Windowed = TRUE;
  sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

  UINT createDeviceFlags = 0;
  D3D_FEATURE_LEVEL featureLevel;
  const D3D_FEATURE_LEVEL featureLevelArray[2] = {D3D_FEATURE_LEVEL_11_0,
                                                 D3D_FEATURE_LEVEL_10_0};
  HRESULT res = D3D11CreateDeviceAndSwapChain(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
      featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
      &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
  if (res == DXGI_ERROR_UNSUPPORTED) {
    res = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags,
        featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain,
        &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
  }
  if (res != S_OK) {
    return false;
  }

  CreateRenderTarget();
  return true;
}

static void CleanupDeviceD3D() {
  CleanupRenderTarget();
  if (g_pSwapChain) {
    g_pSwapChain->Release();
    g_pSwapChain = nullptr;
  }
  if (g_pd3dDeviceContext) {
    g_pd3dDeviceContext->Release();
    g_pd3dDeviceContext = nullptr;
  }
  if (g_pd3dDevice) {
    g_pd3dDevice->Release();
    g_pd3dDevice = nullptr;
  }
}

static void CreateRenderTarget() {
  ID3D11Texture2D* backBuffer = nullptr;
  g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
  if (backBuffer) {
    g_pd3dDevice->CreateRenderTargetView(backBuffer, nullptr,
                                        &g_mainRenderTargetView);
    backBuffer->Release();
  }
}

static void CleanupRenderTarget() {
  if (g_mainRenderTargetView) {
    g_mainRenderTargetView->Release();
    g_mainRenderTargetView = nullptr;
  }
}

static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam,
                             LPARAM lParam) {
  if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) {
    return true;
  }

  switch (msg) {
    case WM_SIZE:
      if (wParam == SIZE_MINIMIZED) {
        return 0;
      }
      g_ResizeWidth = static_cast<UINT>(LOWORD(lParam));
      g_ResizeHeight = static_cast<UINT>(HIWORD(lParam));
      return 0;
    case WM_GETMINMAXINFO: {
      auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
      info->ptMinTrackSize.x = static_cast<LONG>(960 * g_dpiScale);
      info->ptMinTrackSize.y = static_cast<LONG>(600 * g_dpiScale);
      return 0;
    }
    case WM_SYSCOMMAND:
      if ((wParam & 0xfff0) == SC_KEYMENU) {
        return 0;
      }
      break;
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hWnd, msg, wParam, lParam);
}
