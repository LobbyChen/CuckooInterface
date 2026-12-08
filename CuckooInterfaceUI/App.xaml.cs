// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
using System.Threading;
using System.Windows;
using CuckooInterfaceUI.Services;

namespace CuckooInterfaceUI
{
    /// <summary>
    /// Interaction logic for App.xaml
    /// </summary>
    public partial class App : System.Windows.Application
    {
        /// <summary>
        /// 界面单实例互斥体。与 Daemon（daemon/ui_presence.go）使用同一名称：
        /// Daemon 据此判断界面是否在运行，决定托盘「退出」是否需要交给界面确认。
        /// </summary>
        private const string SingleInstanceMutexName = @"Local\CuckooInterfaceUI.SingleInstance";

        private Mutex? _singleInstance;

        protected override void OnStartup(StartupEventArgs e)
        {
            // 单实例：重复启动会叠加多个窗口、每个窗口各自轮询后端，既浪费资源也让
            // 托盘退出的确认对象不明确。第二个实例直接退出，由已有实例继续服务。
            _singleInstance = new Mutex(true, SingleInstanceMutexName, out var createdNew);
            if (!createdNew)
            {
                Shutdown();
                return;
            }

            // 支持 -corepipe / -daemonpipe 指定命名管道，参数可为完整管道路径或裸管道名。
            CoreBackend.Instance.ConfigurePipeNames(
                GetArgumentValue(e.Args, "-corepipe"),
                GetArgumentValue(e.Args, "-daemonpipe"));

            base.OnStartup(e);
        }

        protected override void OnExit(ExitEventArgs e)
        {
            _singleInstance?.ReleaseMutex();
            _singleInstance?.Dispose();
            _singleInstance = null;
            base.OnExit(e);
        }

        // 支持 "-name value" 与 "-name=value" 两种写法。
        private static string? GetArgumentValue(string[] args, string name)
        {
            for (var i = 0; i < args.Length; i++)
            {
                var arg = args[i];
                if (arg.Equals(name, StringComparison.OrdinalIgnoreCase))
                    return i + 1 < args.Length ? args[i + 1] : null;

                var prefix = name + "=";
                if (arg.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
                    return arg[prefix.Length..];
            }
            return null;
        }
    }

}
