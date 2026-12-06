# CuckooInterfaceUI (Dear ImGui)

CuckooInterface 的新前端：C++17 + Dear ImGui，使用 Win32 窗口与 Direct3D 11 渲染，
通过命名管道与 Core / Daemon 通信，并使用嵌入式 WebView2 承载插件配置页
（协议见仓库根目录的 `config.md`）。

## 功能对齐（与旧 WPF 前端一致）

- 概览：插件列表、最近动态、服务状态与启动 / 重启 / 停止
- 插件：搜索、类型过滤、启停、设置入口、卸载、安装
- 配置：插件配置页（WebView2）与 Kernel 运行时管理（状态 / 选择 / 设置 / 操作）
- 事件：历史事件、分页、重发、导出、发布事件、已注册事件
- 日志：搜索、级别过滤、分页、导出、清空
- 设置：外观（主题 / 强调色 / 字号）与 Core 动态设置面板
- 关于：项目信息与链接

## IPC

与 Go 端一致的数据包格式：

```text
[0x6F][uint32 payload length, big endian][JSON payload][CRC32]
```

Core 管道默认 `\\.\pipe\CuckooCoreInterfaceBridge`，Daemon 管道默认
`\\.\pipe\CuckooDaemonInterfaceBridge`，可由 `-corepipe` / `-daemonpipe`
覆盖（Daemon 启动 UI 时会传入本次会话的随机 Daemon 管道名）。

## 构建

需要 Visual Studio 2022（MSVC）与 CMake 3.20+：

```bat
cmake -B build -S . -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

首次配置会通过 FetchContent 下载 Dear ImGui v1.90.9、nlohmann/json v3.11.3，
并从 NuGet 下载 Microsoft.Web.WebView2 原生 SDK。

产物：`build\Release\CuckooInterfaceUI.exe`。

> 目标机器需要 WebView2 Runtime（Windows 10/11 通常已预装）。
