// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
using System.Collections.Generic;
using System.Text.Json;
using System.Threading.Tasks;
using System.Windows;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.Wpf;
using CuckooInterfaceUI.Models;

namespace CuckooInterfaceUI.Services
{
    /// <summary>
    /// 独立的插件配置页窗口。保持 config.md 定义的协议不变：
    /// 加载后下发 <c>cuckoo:init</c> 并注入 <c>__cuckooConfig</c>，收到 <c>cuckoo:saveConfig</c> 时写回并回复 <c>cuckoo:saved</c>。
    ///
    /// 窗口以非模态方式打开：之前用 ShowDialog，会让宿主消息处理一直阻塞到窗口关闭，
    /// 前端拿不到 host.openPluginConfig 的响应，最终报“调用超时”，看起来像启动失败。
    ///
    /// 使用系统原生边框而非 FluentWindow：WebView2 是子 HWND，绘制在 WPF 合成层之上，
    /// FluentWindow 自绘的标题栏会被它整块盖住，窗口因此没有关闭按钮。
    /// </summary>
    public sealed class PluginConfigWindow : Window
    {
        /// <summary>同一插件只保留一个配置窗口，重复点击时把它带到前台。</summary>
        private const string ConfigHost = "plugin.local";
        private static readonly string ConfigHostUrl = $"https://{ConfigHost}/";

        private static readonly Dictionary<string, PluginConfigWindow> OpenWindows = new(StringComparer.OrdinalIgnoreCase);

        private readonly CoreBackend _backend = CoreBackend.Instance;
        private readonly string _pluginId;
        private readonly PluginConfig _config;
        private WebView2 _webView = null!;

        private PluginConfigWindow(string pluginId, PluginConfig config)
        {
            _pluginId = pluginId;
            _config = config;

            Title = $"插件配置 · {pluginId}";
            Width = 760;
            Height = 620;
            MinWidth = 480;
            MinHeight = 360;
            WindowStartupLocation = WindowStartupLocation.CenterOwner;
            Background = new System.Windows.Media.SolidColorBrush(System.Windows.Media.Color.FromRgb(12, 12, 14));

            // WebView2 必须在窗口显示前就进入可视化树：EnsureCoreWebView2Async 依赖
            // 控件已拥有 HWND，否则内部等待 Loaded 永不返回（表现为窗口一片黑、无日志）。
            _webView = new WebView2
            {
                DefaultBackgroundColor = System.Drawing.Color.FromArgb(255, 12, 12, 14),
            };
            Content = _webView;
            Loaded += async (_, _) => await InitializeWebViewAsync();
        }

        public static bool Open(Window owner, string pluginId, PluginConfig config)
        {
            if (OpenWindows.TryGetValue(pluginId, out var existing) && existing.IsVisible)
            {
                if (existing.WindowState == WindowState.Minimized) existing.WindowState = WindowState.Normal;
                existing.Activate();
                return true;
            }

            var window = new PluginConfigWindow(pluginId, config) { Owner = owner };
            OpenWindows[pluginId] = window;
            window.Closed += (_, _) =>
            {
                if (OpenWindows.TryGetValue(pluginId, out var current) && ReferenceEquals(current, window))
                    OpenWindows.Remove(pluginId);
            };

            window.Show();
            window.Activate();
            return true;
        }

        private async Task InitializeWebViewAsync()
        {
            try
            {
                // 复用主窗口的 WebView2 环境：等价于复用已有浏览器进程，省掉 1~2 秒冷启动。
                var environment = await WebViewEnvironment.GetAsync();
                await _webView.EnsureCoreWebView2Async(environment);

                var core = _webView.CoreWebView2;
                core.Settings.IsStatusBarEnabled = false;
                core.Settings.AreDevToolsEnabled = false;

                // 配置页只允许停留在插件自己的虚拟主机上：拦住页面内的链接、脚本跳转
                // 与重定向，避免本地页面把注入的配置带到外部站点。
                core.NavigationStarting += (_, args) =>
                {
                    if (!args.Uri.StartsWith(ConfigHostUrl, StringComparison.OrdinalIgnoreCase)) args.Cancel = true;
                };

                core.NavigationCompleted += (_, args) =>
                {
                    Log($"navigation completed: success={args.IsSuccess} status={args.WebErrorStatus} url={core.Source}");
                    if (!args.IsSuccess)
                    {
                        Title = $"插件配置 · {_pluginId}（加载失败 {args.WebErrorStatus}）";
                        return;
                    }
                    _ = InjectConfigAsync(core);
                };
                core.WebMessageReceived += async (_, args) => await OnWebMessageAsync(core, args.WebMessageAsJson);

                // 用虚拟主机加载配置页，而不是 file://：与主界面一致的加载路径，
                // 也避免 file 协议在 WebView2 里因安全策略被拦。
                var pagePath = _config.ConfigPage;
                var pageDir = System.IO.Path.GetDirectoryName(pagePath);
                var pageFile = System.IO.Path.GetFileName(pagePath);
                if (string.IsNullOrWhiteSpace(pageDir) || string.IsNullOrWhiteSpace(pageFile))
                    throw new InvalidOperationException($"配置页路径无效：{pagePath}");

                core.SetVirtualHostNameToFolderMapping(ConfigHost, pageDir, CoreWebView2HostResourceAccessKind.Allow);
                Log($"mapping {ConfigHost} -> {pageDir}; navigate to {ConfigHostUrl}{Uri.EscapeDataString(pageFile)}");
                core.Navigate($"{ConfigHostUrl}{Uri.EscapeDataString(pageFile)}");
            }
            catch (Exception ex)
            {
                Log($"initialization failed: {ex}");
                Content = new System.Windows.Controls.TextBlock
                {
                    Text = $"无法加载配置页：{ex.Message}",
                    Foreground = new System.Windows.Media.SolidColorBrush(System.Windows.Media.Color.FromRgb(245, 138, 166)),
                    Margin = new Thickness(24),
                    TextWrapping = TextWrapping.Wrap,
                };
            }
        }

        private static void Log(string message)
        {
            try
            {
                var dir = System.IO.Path.Combine(AppContext.BaseDirectory, "logs");
                System.IO.Directory.CreateDirectory(dir);
                System.IO.File.AppendAllText(
                    System.IO.Path.Combine(dir, "ui-config-page.log"),
                    $"[{DateTime.Now:HH:mm:ss.fff}] {message}{Environment.NewLine}");
            }
            catch
            {
                // 日志失败不影响功能。
            }
        }

        protected override void OnClosed(EventArgs e)
        {
            try
            {
                _webView?.Dispose();
            }
            catch
            {
                // 释放失败不影响关闭。
            }
            base.OnClosed(e);
        }

        private async Task InjectConfigAsync(CoreWebView2 core)
        {
            var config = _config.Config ?? string.Empty;
            var safe = JsonSerializer.Serialize(config); // 作为字符串字面量注入，转义引号
            try
            {
                await core.ExecuteScriptAsync(
                    $"window.__cuckooConfig = {safe}; window.dispatchEvent(new Event('cuckoo-config-ready'));");
                core.PostWebMessageAsJson(JsonSerializer.Serialize(new { type = "cuckoo:init", config }));
            }
            catch
            {
                // 注入失败不阻塞页面。
            }
        }

        private async Task OnWebMessageAsync(CoreWebView2 core, string webMessageAsJson)
        {
            try
            {
                using var document = JsonDocument.Parse(webMessageAsJson);
                var root = document.RootElement;
                var type = root.TryGetProperty("type", out var typeProperty) ? typeProperty.GetString() : null;
                if (type != "cuckoo:saveConfig") return;

                var config = root.TryGetProperty("config", out var configProperty) ? configProperty.GetString() ?? string.Empty : string.Empty;

                var ok = true;
                string? error = null;
                try
                {
                    await _backend.SavePluginConfigAsync(_pluginId, config);
                }
                catch (Exception ex)
                {
                    ok = false;
                    error = ex.Message;
                }

                core.PostWebMessageAsJson(JsonSerializer.Serialize(new { type = "cuckoo:saved", ok, error }));
            }
            catch
            {
                // 忽略无法解析的消息。
            }
        }
    }
}
