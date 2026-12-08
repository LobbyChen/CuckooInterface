// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
using System.IO;
using System.Threading.Tasks;
using Microsoft.Web.WebView2.Core;

namespace CuckooInterfaceUI.Services
{
    /// <summary>
    /// 进程内共享的 WebView2 环境。
    ///
    /// 每次 <c>EnsureCoreWebView2Async()</c> 不带环境时会新建一套浏览器进程与
    /// user-data-dir，冷启动约 1~2 秒，多个控件还会争用同一目录。主窗口与插件配置页
    /// 共用同一个环境实例即可复用浏览器进程，配置页几乎瞬时可用。
    /// </summary>
    internal static class WebViewEnvironment
    {
        private static readonly object Gate = new();
        private static Task<CoreWebView2Environment>? _environment;

        public static Task<CoreWebView2Environment> GetAsync()
        {
            lock (Gate)
            {
                return _environment ??= CreateAsync();
            }
        }

        private static Task<CoreWebView2Environment> CreateAsync()
        {
            // 用独立子目录，而不是 exe 同级的历史目录：便携版升级时旧进程可能仍
            // 持有原目录的锁，复用会让 CreateAsync 一直等待。
            var userDataFolder = Path.Combine(AppContext.BaseDirectory, "WebView2Data");
            Directory.CreateDirectory(userDataFolder);

            var options = new CoreWebView2EnvironmentOptions
            {
                // 去掉内置 PDF / 工具栏等与本应用无关的界面，减少启动负担。
                AdditionalBrowserArguments = "--disable-features=msWebOOUI,msPdfOOUI",
            };

            return CoreWebView2Environment.CreateAsync(null, userDataFolder, options);
        }
    }
}
