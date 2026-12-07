// Copyright (C) 2026 LobbyChen
// SPDX-License-Identifier: AGPL-3.0-only
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Microsoft.Web.WebView2.Core;
using CuckooInterfaceUI.Models;

namespace CuckooInterfaceUI.Services
{
    /// <summary>
    /// WebView2 ↔ WPF 的宿主桥。React 界面通过 <c>window.chrome.webview.postMessage({id, method, params})</c>
    /// 调用本类；本类把方法路由到 <see cref="CoreBackend"/>（Go Core / Daemon 的命名管道客户端），
    /// 并以 <c>{id, ok, data}</c> 回传。原始 IPC 协议与 Go 端保持不变。
    /// </summary>
    public sealed class UiBridge
    {
        private readonly CoreBackend _backend;
        private readonly Func<Task> _onConnectionChanged; // 由 MainWindow 注入：连接状态变化后向 JS 推送
        private readonly MainWindow _window;

        private static readonly JsonSerializerOptions JsonOptions = CreateJsonOptions();

        public UiBridge(MainWindow window, Func<Task> onConnectionChanged)
        {
            _window = window;
            _backend = CoreBackend.Instance;
            _onConnectionChanged = onConnectionChanged;
        }

        /// <summary>
        /// 处理来自前端的一条消息，返回要回传的 JSON 字符串（id 与结果已封装）。
        /// 返回值可能为 null（表示无需回传，例如窗口拖动）。
        /// </summary>
        public async Task<string?> HandleMessageAsync(string webMessageAsJson)
        {
            JsRequest request;
            try
            {
                request = JsonSerializer.Deserialize<JsRequest>(webMessageAsJson, JsonOptions)
                          ?? throw new JsonException("empty message");
            }
            catch (Exception ex)
            {
                return Respond(0, false, null, $"请求解析失败：{ex.Message}");
            }

            try
            {
                var data = await DispatchAsync(request.Method, request.Params);
                return Respond(request.Id, true, data, null);
            }
            catch (Exception ex)
            {
                return Respond(request.Id, false, null, ex.Message);
            }
        }

        private async Task<object?> DispatchAsync(string method, JsonElement? parameters)
        {
            var p = parameters ?? default;
            switch (method)
            {
                // ===== 概览 =====
                case "getOverview":
                    return await _backend.GetOverviewAsync();

                // ===== 插件 =====
                case "getPlugins":
                    return (await _backend.GetPluginsAsync()).Select(ToPluginDto).ToList();

                case "togglePlugin":
                    return await _backend.TogglePluginAsync(Str(p, "id"), Bool(p, "enabled"));

                case "removePlugin":
                    return await _backend.RemovePluginAsync(Str(p, "id"));

                case "loadPlugin":
                    return await _backend.LoadPluginAsync(Str(p, "id"), Str(p, "type"));

                case "unloadPlugin":
                    return await _backend.UnloadPluginAsync(Str(p, "id"), Str(p, "type"));

                case "installPlugin":
                    return await _backend.InstallPluginAsync(Str(p, "path"));

                // ===== 插件配置 =====
                case "getPluginConfig":
                    return await _backend.GetPluginConfigAsync(Str(p, "id"));

                case "savePluginConfig":
                    return await _backend.SavePluginConfigAsync(Str(p, "id"), Str(p, "config"));

                // ===== 事件 =====
                case "getRecentEvents":
                    return (await _backend.GetRecentEventsAsync()).Select(ToEventDto).ToList();

                case "getRegisteredEvents":
                    return await _backend.GetRegisteredEventsAsync();

                case "getEventOptions":
                    return await _backend.GetEventOptionsAsync();

                case "publishEvent":
                    return ToEventDto(await _backend.PublishEventAsync(Str(p, "name"), Str(p, "payload")));

                // ===== 日志 =====
                case "getLogs":
                    return (await _backend.GetLogsAsync()).Select(ToLogDto).ToList();

                case "clearLogs":
                    return await _backend.ClearLogsAsync();

                // ===== 设置 =====
                case "getSettingsPanel":
                    return await _backend.GetSettingsPanelAsync();

                case "getAppearanceSettings":
                    return await _backend.GetAppearanceSettingsAsync();

                case "saveSettings":
                    return await _backend.SaveSettingsAsync(ToDict(p), default);

                // ===== 运行时 =====
                case "getRuntimes":
                    return (await _backend.GetRuntimesAsync()).Select(ToRuntimeDto).ToList();

                case "getRuntimeSettingsPanel":
                    return await _backend.GetRuntimeSettingsPanelAsync(Str(p, "kernelId"));

                case "getRuntimeState":
                    return await _backend.GetRuntimeStateAsync(Str(p, "kernelId"));

                case "setRuntimeSetting":
                    return await _backend.SetRuntimeSettingAsync(Str(p, "kernelId"), Str(p, "key"), Raw(p, "value") ?? string.Empty);

                case "getRuntimeOperations":
                    return await _backend.GetRuntimeOperationsAsync(Str(p, "kernelId"));

                case "invokeRuntimeOperation":
                    return await _backend.InvokeRuntimeOperationAsync(Str(p, "kernelId"), Str(p, "operationId"), Raw(p, "request"));

                case "getRuntimeSelectionPanel":
                    return await _backend.GetRuntimeSelectionPanelAsync(Str(p, "kernelId"), Bool(p, "refresh"));

                case "selectRuntime":
                    return await _backend.SelectRuntimeAsync(Str(p, "kernelId"), Str(p, "home"));

                // ===== Daemon =====
                case "pingDaemon":
                    return await _backend.PingDaemonAsync();

                case "startCore":
                    return await _backend.StartCoreAsync();

                case "stopCore":
                    return await _backend.StopCoreAsync();

                case "restartCore":
                    return await _backend.RestartCoreAsync();

                // ===== 宿主本地能力 =====
                case "host.info":
                    return new
                    {
                        version = ThisVersion,
                        corePipe = _backend.CorePipeName,
                        daemonPipe = _backend.DaemonPipeName,
                        dataDir = AppContext.BaseDirectory,
                        demo = false,
                    };

                case "host.status":
                    return new { core = _backend.IsCoreConnected, daemon = _backend.IsDaemonConnected };

                // 托盘「退出」的二次确认：由界面弹窗后回执。
                case "host.quitState":
                    return new { pending = await _backend.GetQuitStateAsync() };

                case "host.quitConfirm":
                {
                    var confirmed = await _backend.ConfirmQuitAsync();
                    // 守护进程随后退出，界面没有继续存在的理由。
                    // 留出一小段时间让本次响应先送回前端，再关闭窗口。
                    ScheduleWindowClose();
                    return confirmed;
                }

                case "host.quitCancel":
                    return await _backend.CancelQuitAsync();

                case "host.window.drag":
                    _window.BeginWindowDrag();
                    return null;

                case "host.window.minimize":
                    _window.MinimizeWindow();
                    return null;

                case "host.window.toggleMaximize":
                    _window.ToggleMaximizeWindow();
                    return null;

                case "host.window.close":
                    _window.CloseWindow();
                    return null;

                case "host.window.theme":
                    return true;

                case "host.browseFile":
                    return _window.BrowseFile(Str(p, "filter"), Str(p, "title"));

                case "host.browseDirectory":
                    return _window.BrowseDirectory(Str(p, "title"));

                case "host.openExternal":
                    OpenExternal(Str(p, "url"));
                    return true;

                case "host.openPluginConfig":
                    return await OpenPluginConfigAsync(Str(p, "id"));

                default:
                    throw new InvalidOperationException($"未知的宿主方法：{method}");
            }
        }

        private async Task<bool> OpenPluginConfigAsync(string id)
        {
            var config = await _backend.GetPluginConfigAsync(id);
            if (!config.HasConfigPage || string.IsNullOrWhiteSpace(config.ConfigPage))
                throw new InvalidOperationException("该插件没有声明配置页。");

            if (!System.IO.File.Exists(config.ConfigPage))
                throw new InvalidOperationException($"配置页文件不存在：{config.ConfigPage}");

            return PluginConfigWindow.Open(_window, id, config);
        }

        /// <summary>
        /// 退出确认后关闭界面窗口。延迟执行是为了让 quitConfirm 的响应先送出去；
        /// 即使前端没来得及自行关闭，窗口也会收起。
        /// </summary>
        private void ScheduleWindowClose()
        {
            _ = Task.Delay(600).ContinueWith(_ =>
            {
                try
                {
                    _window.Dispatcher.Invoke(() => _window.CloseWindow());
                }
                catch
                {
                    // 窗口可能已经关闭。
                }
            }, TaskScheduler.Default);
        }

        private static void OpenExternal(string url)
        {
            if (string.IsNullOrWhiteSpace(url)) return;

            // 只放行 http/https：避免界面被注入后通过自定义协议或 file:// 触发本机程序。
            if (!Uri.TryCreate(url, UriKind.Absolute, out var uri) ||
                (uri.Scheme != Uri.UriSchemeHttp && uri.Scheme != Uri.UriSchemeHttps))
            {
                throw new InvalidOperationException("只允许打开 http 或 https 链接。");
            }

            Process.Start(new ProcessStartInfo(uri.AbsoluteUri) { UseShellExecute = true });
        }

        private string ThisVersion =>
            System.Reflection.Assembly.GetExecutingAssembly().GetName().Version?.ToString(3) ?? "1.0.0";

        // ===== 请求参数解析 =====

        private static string Str(JsonElement root, string key) =>
            root.ValueKind == JsonValueKind.Object && root.TryGetProperty(key, out var value) && value.ValueKind == JsonValueKind.String
                ? value.GetString() ?? string.Empty
                : string.Empty;

        private static bool Bool(JsonElement root, string key) =>
            root.ValueKind == JsonValueKind.Object && root.TryGetProperty(key, out var value) &&
            (value.ValueKind == JsonValueKind.True || (value.ValueKind == JsonValueKind.False && value.GetBoolean() == false))
                ? (value.ValueKind == JsonValueKind.True)
                : false;

        private static object? Raw(JsonElement root, string key)
        {
            if (root.ValueKind != JsonValueKind.Object || !root.TryGetProperty(key, out var value))
                return null;
            return ConvertElement(value);
        }

        private static Dictionary<string, object> ToDict(JsonElement root)
        {
            var result = new Dictionary<string, object>(StringComparer.OrdinalIgnoreCase);
            if (root.ValueKind != JsonValueKind.Object) return result;
            foreach (var property in root.EnumerateObject())
            {
                result[property.Name] = ConvertElement(property.Value) ?? new object();
            }
            return result;
        }

        private static object? ConvertElement(JsonElement element) => element.ValueKind switch
        {
            JsonValueKind.String => element.GetString(),
            JsonValueKind.True => true,
            JsonValueKind.False => false,
            JsonValueKind.Null => null,
            JsonValueKind.Number when element.TryGetInt64(out var l) => l,
            JsonValueKind.Number => element.GetDouble(),
            JsonValueKind.Object => ToDict(element),
            JsonValueKind.Array => element.EnumerateArray().Select(ConvertElement).ToList(),
            _ => element.GetRawText(),
        };

        // ===== DTO 投影（去除 WPF Brush 等 UI 专属字段，输出与 Go 端一致的 JSON） =====
        // 所有集合字段都用 ?? 兜底：Go 的 nil 切片会序列化成 null，
        // System.Text.Json 反序列化时又会覆盖 C# 的初始化器，最终传到前端就是 null。
        private static object ToPluginDto(PluginInfo plugin) => new
        {
            id = plugin.Id ?? string.Empty,
            name = plugin.Name ?? string.Empty,
            version = plugin.Version ?? string.Empty,
            description = plugin.Description ?? string.Empty,
            runtimeType = plugin.RuntimeType ?? string.Empty,
            type = plugin.Type.ToString().ToLowerInvariant(),
            author = plugin.Author ?? string.Empty,
            providedEvents = plugin.ProvidedEvents ?? new List<string>(),
            listeners = plugin.Listeners ?? new List<string>(),
            hasConfigPage = plugin.HasConfigPage,
            isEnabled = plugin.IsEnabled,
            isLoaded = plugin.IsLoaded,
        };

        private static object ToEventDto(EventRecord record) => new
        {
            timestamp = new DateTimeOffset(record.Timestamp).ToUnixTimeSeconds(),
            eventName = record.EventName,
            payload = record.Payload,
            level = record.Level.ToString().ToLowerInvariant(),
        };

        private static object ToLogDto(LogEntry entry) => new
        {
            timestamp = new DateTimeOffset(entry.Timestamp).ToUnixTimeSeconds(),
            level = entry.Level.ToString().ToLowerInvariant(),
            message = entry.Message,
            logger = entry.Logger,
        };

        private static object ToRuntimeDto(RuntimeInfo info) => new
        {
            kernelId = info.KernelId ?? string.Empty,
            name = info.Name ?? string.Empty,
            kernelVersion = info.KernelVersion ?? string.Empty,
            runtime = info.Runtime ?? string.Empty,
            status = info.Status ?? "stopped",
            initialized = info.Initialized,
            loopStarted = info.LoopStarted,
            runtimeVersion = info.RuntimeVersion ?? string.Empty,
            home = info.Home ?? string.Empty,
            source = info.Source ?? string.Empty,
            embedded = info.Embedded,
            pluginCount = info.PluginCount,
            capabilities = info.Capabilities ?? new List<string>(),
            lastError = info.LastError ?? string.Empty,
        };

        // ===== 响应封装 =====

        private static string Respond(long id, bool ok, object? data, string? error)
        {
            var payload = new { id, ok, data, error };
            return JsonSerializer.Serialize(payload, JsonOptions);
        }

        private sealed class JsRequest
        {
            [JsonPropertyName("id")] public long Id { get; set; }

            [JsonPropertyName("method")] public string Method { get; set; } = string.Empty;

            [JsonPropertyName("params")] public JsonElement? Params { get; set; }
        }

        private static JsonSerializerOptions CreateJsonOptions()
        {
            var options = new JsonSerializerOptions
            {
                PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
                PropertyNameCaseInsensitive = true,
            };
            options.Converters.Add(new JsonStringEnumConverter(JsonNamingPolicy.CamelCase));
            options.Converters.Add(new EditorJsonConverter());
            options.Converters.Add(new ActionTypeJsonConverter());
            return options;
        }

        /// <summary>让抽象的 <see cref="Editor"/> 按运行时类型序列化，保留 text/slider/switch/select/color 的具体字段。</summary>
        private sealed class EditorJsonConverter : JsonConverter<Editor>
        {
            public override Editor? Read(ref Utf8JsonReader reader, Type typeToConvert, JsonSerializerOptions options)
            {
                using var document = JsonDocument.ParseValue(ref reader);
                var type = document.RootElement.TryGetProperty("type", out var typeProperty)
                    ? typeProperty.GetString()?.ToLowerInvariant()
                    : "text";
                return type switch
                {
                    "slider" => JsonSerializer.Deserialize<SliderEditor>(document.RootElement.GetRawText(), options),
                    "switch" => JsonSerializer.Deserialize<SwitchEditor>(document.RootElement.GetRawText(), options),
                    "select" => JsonSerializer.Deserialize<SelectEditor>(document.RootElement.GetRawText(), options),
                    "color" => JsonSerializer.Deserialize<ColorEditor>(document.RootElement.GetRawText(), options),
                    _ => JsonSerializer.Deserialize<TextEditor>(document.RootElement.GetRawText(), options),
                };
            }

            public override void Write(Utf8JsonWriter writer, Editor value, JsonSerializerOptions options)
            {
                JsonSerializer.Serialize(writer, value, value.GetType(), options);
            }
        }

        private sealed class ActionTypeJsonConverter : JsonConverter<ActionType>
        {
            public override ActionType Read(ref Utf8JsonReader reader, Type typeToConvert, JsonSerializerOptions options)
            {
                var value = reader.GetString()?.Replace("-", string.Empty).ToLowerInvariant();
                return value switch
                {
                    "browsefile" => ActionType.BrowseFile,
                    "browsedirectory" => ActionType.BrowseDirectory,
                    "reset" => ActionType.Reset,
                    "refreshruntime" => ActionType.RefreshRuntime,
                    "browseruntime" => ActionType.BrowseRuntime,
                    "applyruntime" => ActionType.ApplyRuntime,
                    _ => throw new JsonException($"Unknown action type '{value}'."),
                };
            }

            public override void Write(Utf8JsonWriter writer, ActionType value, JsonSerializerOptions options)
            {
                var text = value switch
                {
                    ActionType.BrowseFile => "browseFile",
                    ActionType.BrowseDirectory => "browseDirectory",
                    ActionType.Reset => "reset",
                    ActionType.RefreshRuntime => "refreshRuntime",
                    ActionType.BrowseRuntime => "browseRuntime",
                    ActionType.ApplyRuntime => "applyRuntime",
                    _ => throw new JsonException($"Unknown action type '{value}'."),
                };
                writer.WriteStringValue(text);
            }
        }
    }
}
