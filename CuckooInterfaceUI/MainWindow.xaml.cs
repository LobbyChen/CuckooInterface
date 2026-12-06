// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Interop;
using System.Windows.Threading;
using Microsoft.Web.WebView2.Core;
using Microsoft.Win32;
using Wpf.Ui.Controls;
using CuckooInterfaceUI.Services;

namespace CuckooInterfaceUI
{
    /// <summary>
    /// 主窗口：一个承载 React 界面的 WebView2，外加命名管道后端与原生窗口能力。
    /// 标题栏、导航、页面均由前端自绘；WPF 只保留窗口框架、IPC 桥与原生对话框。
    /// </summary>
    public partial class MainWindow : FluentWindow
    {
        private const string VirtualHost = "app.local";

        private readonly CoreBackend _backend = CoreBackend.Instance;
        private UiBridge _bridge = null!;
        private DispatcherTimer _connectionTimer = null!;
        private readonly SemaphoreSlim _connectionCheckGate = new(1, 1);
        private bool _isCheckingConnection;

        public MainWindow()
        {
            InitializeComponent();
            Loaded += MainWindow_Loaded;
            Closed += MainWindow_Closed;
        }

        private async void MainWindow_Loaded(object sender, RoutedEventArgs e)
        {
            _bridge = new UiBridge(this, PushConnectionStateAsync);

            _backend.ConnectionStateChanged += Backend_ConnectionStateChanged;

            _connectionTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(4) };
            _connectionTimer.Tick += async (_, _) => await RefreshConnectionStateAsync();
            _connectionTimer.Start();

            await InitializeWebViewAsync();
            await RefreshConnectionStateAsync();
        }

        private void MainWindow_Closed(object? sender, EventArgs e)
        {
            _connectionTimer?.Stop();
            _backend.ConnectionStateChanged -= Backend_ConnectionStateChanged;
            _connectionCheckGate.Dispose();
        }

        private async Task InitializeWebViewAsync()
        {
            try
            {
                await WebView.EnsureCoreWebView2Async();
                var core = WebView.CoreWebView2;
                core.Settings.AreDefaultContextMenusEnabled = true;
                core.Settings.IsStatusBarEnabled = false;
                core.Settings.AreDevToolsEnabled = true;

                var dist = Path.Combine(AppContext.BaseDirectory, "WebUI");
                if (Directory.Exists(dist))
                {
                    core.SetVirtualHostNameToFolderMapping(VirtualHost, dist, CoreWebView2HostResourceAccessKind.Allow);
                }

                core.WebMessageReceived += async (_, args) => await OnWebMessageAsync(args);

                // 托管环境（带宿主桥）下，去掉 URL 里的演示参数。
                core.Navigate($"https://{VirtualHost}/index.html");
            }
            catch (Exception ex)
            {
                System.Windows.MessageBox.Show($"初始化界面失败：{ex.Message}", "CuckooInterface", System.Windows.MessageBoxButton.OK, System.Windows.MessageBoxImage.Error);
            }
        }

        private async Task OnWebMessageAsync(CoreWebView2WebMessageReceivedEventArgs args)
        {
            try
            {
                var response = await _bridge.HandleMessageAsync(args.WebMessageAsJson);
                if (response != null && WebView.CoreWebView2 != null)
                {
                    WebView.CoreWebView2.PostWebMessageAsJson(response);
                }
            }
            catch
            {
                // 单条消息失败不拖垮宿主。
            }
        }

        private void Backend_ConnectionStateChanged(object? sender, BackendConnectionStateChangedEventArgs e)
        {
            _ = PushConnectionStateAsync();
        }

        private async Task RefreshConnectionStateAsync()
        {
            if (_isCheckingConnection || !await _connectionCheckGate.WaitAsync(0))
                return;

            try
            {
                _isCheckingConnection = true;
                await _backend.CheckConnectionAsync();
            }
            finally
            {
                _isCheckingConnection = false;
                _connectionCheckGate.Release();
            }

            await PushConnectionStateAsync();
        }

        private async Task PushConnectionStateAsync()
        {
            if (WebView.CoreWebView2 == null) return;
            var payload = JsonSerializer.Serialize(new
            {
                type = "event",
                name = "connection",
                data = new { core = _backend.IsCoreConnected, daemon = _backend.IsDaemonConnected },
            });
            try
            {
                WebView.CoreWebView2.PostWebMessageAsJson(payload);
            }
            catch
            {
                // 忽略尚未就绪的 WebView。
            }
        }

        // ===== 原生窗口能力（由前端标题栏调用） =====

        [DllImport("user32.dll")]
        private static extern bool ReleaseCapture();

        [DllImport("user32.dll")]
        private static extern IntPtr SendMessage(IntPtr hWnd, int msg, IntPtr wParam, IntPtr lParam);

        private const int WM_NCLBUTTONDOWN = 0xA1;
        private const int HTCAPTION = 0x2;

        public void BeginWindowDrag()
        {
            var handle = new WindowInteropHelper(this).Handle;
            ReleaseCapture();
            SendMessage(handle, WM_NCLBUTTONDOWN, (IntPtr)HTCAPTION, IntPtr.Zero);
        }

        public void MinimizeWindow() => WindowState = WindowState.Minimized;

        public void ToggleMaximizeWindow() =>
            WindowState = WindowState == WindowState.Maximized ? WindowState.Normal : WindowState.Maximized;

        public void CloseWindow() => Close();

        // ===== 原生文件对话框 =====

        public string? BrowseFile(string? filter, string? title)
        {
            var dialog = new OpenFileDialog
            {
                Title = string.IsNullOrWhiteSpace(title) ? "选择文件" : title,
                Filter = string.IsNullOrWhiteSpace(filter) ? "所有文件|*.*" : filter,
            };
            return dialog.ShowDialog(this) == true ? dialog.FileName : null;
        }

        public string? BrowseDirectory(string? title)
        {
            var dialog = new OpenFolderDialog
            {
                Title = string.IsNullOrWhiteSpace(title) ? "选择文件夹" : title,
                Multiselect = false,
            };
            return dialog.ShowDialog(this) == true ? dialog.FolderName : null;
        }
    }
}
