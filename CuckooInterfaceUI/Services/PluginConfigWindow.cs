// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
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
    /// </summary>
    public sealed class PluginConfigWindow : Window
    {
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
        }

        public static bool Show(Window owner, string pluginId, PluginConfig config)
        {
            var window = new PluginConfigWindow(pluginId, config) { Owner = owner };
            window.ShowDialog();
            return true;
        }

        protected override void OnContentRendered(EventArgs e)
        {
            base.OnContentRendered(e);
            BuildWebView();
        }

        private async void BuildWebView()
        {
            _webView = new WebView2();
            Content = _webView;

            try
            {
                await _webView.EnsureCoreWebView2Async();
                var core = _webView.CoreWebView2;
                core.Settings.IsStatusBarEnabled = false;
                core.NavigationCompleted += (_, args) =>
                {
                    if (!args.IsSuccess) return;
                    _ = InjectConfigAsync(core);
                };
                core.WebMessageReceived += async (_, args) => await OnWebMessageAsync(core, args.WebMessageAsJson);

                core.Navigate(new Uri(_config.ConfigPage).AbsoluteUri);
            }
            catch (Exception ex)
            {
                Content = new System.Windows.Controls.TextBlock
                {
                    Text = $"无法加载配置页：{ex.Message}",
                    Margin = new Thickness(24),
                    TextWrapping = TextWrapping.Wrap,
                };
            }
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
