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

        private string BaseUrl => $"https://{VirtualHost}/index.html";

        /// <summary>
        /// 支持 <c>-page &lt;id&gt;</c> 直接打开指定页面（概览 / 插件 / 配置 / 事件 / 日志 / 设置 / 关于）。
        /// 托盘「打开界面」与排障时都可复用。
        /// </summary>
        private static string PageQuery()
        {
            var args = Environment.GetCommandLineArgs();
            for (var i = 0; i < args.Length; i++)
            {
                string? value = null;
                if (args[i].Equals("-page", StringComparison.OrdinalIgnoreCase) && i + 1 < args.Length)
                    value = args[i + 1];
                else if (args[i].StartsWith("-page=", StringComparison.OrdinalIgnoreCase))
                    value = args[i]["-page=".Length..];

                if (!string.IsNullOrWhiteSpace(value))
                    return $"?page={Uri.EscapeDataString(value.Trim())}";
            }
            return string.Empty;
        }

        private readonly CoreBackend _backend = CoreBackend.Instance;
        private UiBridge _bridge = null!;
        private DispatcherTimer _connectionTimer = null!;
        private readonly SemaphoreSlim _connectionCheckGate = new(1, 1);
        private readonly CancellationTokenSource _lifetime = new();

        /// <summary>上一轮读到的退出挂起状态，只在 false → true 的跳变时推送一次弹窗。</summary>
        private bool _lastQuitPending;

        /// <summary>首帧导航已重试的次数，只重试一次。</summary>
        private int _navigationRetries;

        /// <summary>兜底页是否已展示，避免导航持续失败时反复重入。</summary>
        private bool _loadFailureShown;

        private SplashWindow? _splash;

        public MainWindow()
        {
            InitializeComponent();
            Loaded += MainWindow_Loaded;
            Closed += MainWindow_Closed;
        }

        private async void MainWindow_Loaded(object sender, RoutedEventArgs e)
        {
            // 先立起启动画面：WebView2 冷启动 1~2 秒里窗口有内容，不是一片黑。
            ShowSplash();

            // 兜底计时器必须在这里启动：初始化过程本身可能挂住，晚启动就永远不会触发。
            var splashGuard = new DispatcherTimer { Interval = TimeSpan.FromSeconds(10) };
            splashGuard.Tick += (_, _) =>
            {
                splashGuard.Stop();
                HideSplash();
            };
            splashGuard.Start();

            _bridge = new UiBridge(this, PushConnectionStateAsync);
            _backend.ConnectionStateChanged += Backend_ConnectionStateChanged;

            _connectionTimer = new DispatcherTimer { Interval = TimeSpan.FromSeconds(3) };
            _connectionTimer.Tick += async (_, _) => await TickAsync();
            _connectionTimer.Start();

            await InitializeWebViewAsync();
            splashGuard.Stop();
            await TickAsync();
        }

        private void ShowSplash()
        {
            if (_splash != null) return;
            _splash = new SplashWindow { Owner = this };
            SyncSplashBounds();
            _splash.Show();
            LocationChanged += (_, _) => SyncSplashBounds();
            SizeChanged += (_, _) => SyncSplashBounds();
        }

        private void SyncSplashBounds()
        {
            if (_splash == null) return;
            _splash.Left = Left;
            _splash.Top = Top;
            _splash.Width = ActualWidth;
            _splash.Height = ActualHeight;
        }

        private void HideSplash()
        {
            var splash = _splash;
            _splash = null;
            if (splash == null) return;
            try
            {
                splash.FadeOutAndClose();
            }
            catch
            {
                // 淡出失败时直接关闭，不影响主界面。
                splash.Close();
            }
        }

        private void MainWindow_Closed(object? sender, EventArgs e)
        {
            // 先取消在途的探测，再停止定时器，避免回调落到已释放的窗口上。
            _connectionTimer?.Stop();
            _backend.ConnectionStateChanged -= Backend_ConnectionStateChanged;
            _lifetime.Cancel();
            _lifetime.Dispose();

            if (_splash != null)
            {
                var splash = _splash;
                _splash = null;
                try
                {
                    splash.Close();
                }
                catch
                {
                    // 忽略已关闭的启动画面。
                }
            }
        }

        private async Task InitializeWebViewAsync()
        {
            try
            {
                // 共享 WebView2 环境：插件配置页复用同一个浏览器进程，不必各自冷启动。
                var environment = await WebViewEnvironment.GetAsync();
                await WebView.EnsureCoreWebView2Async(environment);
                var core = WebView.CoreWebView2;
                core.Settings.AreDefaultContextMenusEnabled = true;
                core.Settings.IsStatusBarEnabled = false;
                core.Settings.AreDevToolsEnabled = true;
                core.Settings.IsSwipeNavigationEnabled = false;

                var dist = Path.Combine(AppContext.BaseDirectory, "WebUI");
                if (Directory.Exists(dist))
                {
                    core.SetVirtualHostNameToFolderMapping(VirtualHost, dist, CoreWebView2HostResourceAccessKind.Allow);
                }
                else
                {
                    throw new DirectoryNotFoundException($"未找到界面资源目录：{dist}");
                }

                core.WebMessageReceived += async (_, args) => await OnWebMessageAsync(args);

                // 与 index.html 的启动屏同色：窗口出现到首帧之间不会闪白。
                WebView.DefaultBackgroundColor = System.Drawing.Color.FromArgb(255, 7, 8, 10);

                var target = $"{BaseUrl}{PageQuery()}";
                core.NavigationStarting += (_, args) => LogNavigation($"starting {args.Uri}");
                core.NavigationCompleted += (_, args) =>
                {
                    LogNavigation($"completed ok={args.IsSuccess} status={args.WebErrorStatus} url={core.Source}");

                    // 文档已解析：撤掉启动画面，交给 index.html 的元素动画继续。
                    if (args.IsSuccess)
                    {
                        _loadFailureShown = false;
                        HideSplash();
                        return;
                    }

                    // 兜底页本身也可能渲染失败（渲染进程整个起不来时连 data: URL 都会 abort），
                    // 这时不能再走一次兜底，否则会无限重试并把日志刷爆。
                    if (core.Source?.StartsWith("data:", StringComparison.OrdinalIgnoreCase) == true) return;
                    if (_loadFailureShown) return;
                    _loadFailureShown = true;

                    // 首帧失败大多是渲染进程刚启动时的偶发中断（ConnectionAborted），
                    // 重试一次即可恢复；仍然失败才提示，避免用户看到一闪而过的错误框。
                    if (_navigationRetries++ == 0 && IsTransientNavigationFailure(args.WebErrorStatus))
                    {
                        var retry = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(700) };
                        retry.Tick += (_, _) =>
                        {
                            retry.Stop();
                            LogNavigation("retrying navigation");
                            core.Navigate(target);
                        };
                        retry.Start();
                        return;
                    }

                    HideSplash();
                    ShowLoadFailurePage(core, args.WebErrorStatus);
                };

                LogNavigation($"mapping {VirtualHost} -> {dist}; navigate {target}");
                core.Navigate(target);
            }
            catch (Exception ex)
            {
                // 启动画面是置顶窗口，会盖住错误对话框：先撤掉它再提示。
                HideSplash();
                LogStartupFailure(ex);
                System.Windows.MessageBox.Show(
                    $"初始化界面失败：{ex.Message}\n\n请确认 WebUI 目录与 WebView2 运行时已正确安装。",
                    "CuckooInterface",
                    System.Windows.MessageBoxButton.OK,
                    System.Windows.MessageBoxImage.Error);
                Close();
            }
        }

        /// <summary>
        /// 首帧导航彻底失败时的兜底页：不用 MessageBox（它会挡住整个空窗），
        /// 直接在 WebView 里给出原因、日志路径和「重新加载」，用户不必重开应用。
        /// </summary>
        private static void ShowLoadFailurePage(CoreWebView2 core, CoreWebView2WebErrorStatus status)
        {
            var logPath = Path.Combine(AppContext.BaseDirectory, "logs", "ui-nav.log");
            var html = """
<!doctype html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<style>
  html,body{height:100%}
  body{margin:0;display:grid;place-items:center;background:#07080A;color:#E8E6E1;
       font-family:'Segoe UI','Microsoft YaHei UI',system-ui,sans-serif}
  .box{max-width:560px;padding:28px}
  h1{font-size:16px;font-weight:600;margin:0 0 12px}
  p{font-size:12.5px;line-height:1.8;color:#9A9BA4;margin:0 0 4px}
  code{color:#ECE5D8;font-size:11.5px;word-break:break-all}
  button{margin-top:18px;padding:8px 18px;border-radius:8px;border:1px solid #3A3B42;
         background:#17181C;color:#E8E6E1;font-size:12.5px;cursor:pointer}
  button:hover{background:#202127}
</style>
</head>
<body>
<div class="box">
  <h1>界面资源加载失败（__STATUS__）</h1>
  <p>WebView2 未能加载 <code>https://app.local/index.html</code>，已自动重试一次。</p>
  <p>常见原因：WebView2 运行时被安全软件拦截或损坏；WebUI 目录不完整；上一次运行残留的浏览器进程仍占用配置目录。</p>
  <p>诊断日志：<code>__LOG__</code></p>
  <button onclick="location.href='https://app.local/index.html'">重新加载</button>
</div>
</body>
</html>
""";

            html = html
                .Replace("__STATUS__", status.ToString())
                .Replace("__LOG__", System.Security.SecurityElement.Escape(logPath) ?? logPath);

            core.NavigateToString(html);
        }

        /// <summary>
        /// 首帧导航的瞬时失败：渲染进程刚起来时的中断、超时，重试一次即可恢复。
        /// </summary>
        private static bool IsTransientNavigationFailure(CoreWebView2WebErrorStatus status) =>
            status is CoreWebView2WebErrorStatus.ConnectionAborted
                or CoreWebView2WebErrorStatus.ServerUnreachable
                or CoreWebView2WebErrorStatus.Timeout
                or CoreWebView2WebErrorStatus.CannotConnect;

        /// <summary>把导航过程写到 logs\ui-nav.log，便于排查"黑屏/加载失败"这类环境问题。</summary>
        private static void LogNavigation(string message)
        {
            try
            {
                var dir = Path.Combine(AppContext.BaseDirectory, "logs");
                Directory.CreateDirectory(dir);
                File.AppendAllText(
                    Path.Combine(dir, "ui-nav.log"),
                    $"[{DateTime.Now:HH:mm:ss.fff}] {message}{Environment.NewLine}");
            }
            catch
            {
                // 日志写不进去不影响界面启动。
            }
        }

        /// <summary>把启动异常写到 logs\ui-startup.log，便于没有控制台时排查。</summary>
        private static void LogStartupFailure(Exception ex)        {
            try
            {
                var dir = Path.Combine(AppContext.BaseDirectory, "logs");
                Directory.CreateDirectory(dir);
                File.AppendAllText(
                    Path.Combine(dir, "ui-startup.log"),
                    $"[{DateTime.Now:yyyy-MM-dd HH:mm:ss}] {ex}{Environment.NewLine}{Environment.NewLine}");
            }
            catch
            {
                // 日志写不进去也不影响后续处理。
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

        /// <summary>
        /// 每轮心跳：探测连接 + 检查托盘是否挂起了退出请求。
        /// 两者都走轻量 ping，不会让 Core 串行管道被重型请求占住。
        /// </summary>
        private async Task TickAsync()
        {
            var token = _lifetime.Token;
            if (token.IsCancellationRequested) return;
            if (!await _connectionCheckGate.WaitAsync(0, CancellationToken.None)) return;

            try
            {
                await _backend.CheckConnectionAsync(token);
                await PushConnectionStateAsync();

                // 只在「无挂起 → 有挂起」时弹一次：用户取消后 pending 复位，
                // 下次托盘点击会重新触发，不会因为一次性标志而再也弹不出来。
                var pending = await TryReadQuitRequestAsync(token);
                if (pending && !_lastQuitPending)
                {
                    BringToFront();
                    PushQuitRequest();
                }
                _lastQuitPending = pending;
            }
            catch (OperationCanceledException)
            {
                // 窗口正在关闭。
            }
            catch (Exception)
            {
                // 心跳失败不弹窗，状态由 PushConnectionStateAsync 反映。
            }
            finally
            {
                _connectionCheckGate.Release();
            }
        }

        private async Task<bool> TryReadQuitRequestAsync(CancellationToken token)
        {
            if (!_backend.IsDaemonConnected) return false;
            try
            {
                return await _backend.GetQuitStateAsync(token);
            }
            catch
            {
                return false;
            }
        }

        /// <summary>窗口最小化或在后台时，先恢复到前台，否则用户看不到确认框。</summary>
        private void BringToFront()
        {
            if (WindowState == WindowState.Minimized)
                WindowState = WindowState.Normal;

            Show();
            Activate();
            Topmost = true;
            Topmost = false;
            Focus();
        }

        private void PushQuitRequest()
        {
            if (WebView.CoreWebView2 == null) return;
            var payload = JsonSerializer.Serialize(new { type = "event", name = "quitRequest", data = new { } });
            try
            {
                WebView.CoreWebView2.PostWebMessageAsJson(payload);
            }
            catch
            {
                // 忽略尚未就绪的 WebView。
            }
        }

        private Task PushConnectionStateAsync()
        {
            if (WebView.CoreWebView2 == null) return Task.CompletedTask;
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

            return Task.CompletedTask;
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
