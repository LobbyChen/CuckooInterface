// 浏览器预览用数据。仅在未宿主环境（WebView2 宿主缺失）或显式 ?demo=1 时启用，
// 目的是让设计评审不必启动 Go Core 与 Daemon。
import type {
  EventOption,
  EventRecord,
  LogEntry,
  PluginConfig,
  PluginInfo,
  RegisteredEvent,
  RuntimeInfo,
  RuntimeOperation,
  SettingPanel,
  SystemOverview,
} from './types'

const now = Date.now()

const plugins: PluginInfo[] = [
  {
    id: 'cuckoo.kernel.python',
    name: 'PythonKernel',
    version: '1.2.0',
    description: '基于 CPython 稳定 ABI 的插件运行时，支持在目标机器上选择解释器。',
    runtimeType: 'python',
    type: 'kernel',
    author: 'LobbyChen',
    providedEvents: [],
    listeners: [],
    hasConfigPage: false,
    isEnabled: true,
    isLoaded: true,
  },
  {
    id: 'cuckoo.kernel.lua',
    name: 'LuaKernel',
    version: '1.2.0',
    description: '静态链接 Lua VM 的轻量运行时，无需外部依赖。',
    runtimeType: 'lua',
    type: 'kernel',
    author: 'LobbyChen',
    providedEvents: [],
    listeners: [],
    hasConfigPage: false,
    isEnabled: true,
    isLoaded: true,
  },
  {
    id: 'cuckoo.island.bridge',
    name: 'ClassIslandBridge',
    version: '1.0.0',
    description: '把 ClassIsland 的课表事件接入事件总线，并在上下课时给出提醒。',
    runtimeType: 'python',
    type: 'base',
    author: 'tangyuan9325',
    providedEvents: ['cuckoo.island.state', 'cuckoo.island.lesson.started', 'cuckoo.island.lesson.ended'],
    listeners: ['core.ready'],
    hasConfigPage: true,
    isEnabled: true,
    isLoaded: true,
  },
  {
    id: 'cuckoo.base.weather',
    name: 'WeatherWidget',
    version: '0.4.1',
    description: '从和风天气拉取实况，提供 weather.updated 事件。',
    runtimeType: 'python',
    type: 'base',
    author: 'community',
    providedEvents: ['weather.updated'],
    listeners: [],
    hasConfigPage: true,
    isEnabled: false,
    isLoaded: false,
  },
  {
    id: 'cuckoo.active.bell',
    name: 'AutoBell',
    version: '1.1.3',
    description: '收到上下课事件后驱动打铃器与广播。',
    runtimeType: 'lua',
    type: 'active',
    author: 'community',
    providedEvents: [],
    listeners: ['cuckoo.island.lesson.started', 'cuckoo.island.lesson.ended'],
    hasConfigPage: true,
    isEnabled: true,
    isLoaded: true,
  },
  {
    id: 'cuckoo.active.lockscreen',
    name: 'ScreenLock',
    version: '0.9.0',
    description: '教室无人时段锁定桌面，防止误操作。',
    runtimeType: 'python',
    type: 'active',
    author: 'community',
    providedEvents: [],
    listeners: ['cuckoo.island.break.started'],
    hasConfigPage: false,
    isEnabled: false,
    isLoaded: false,
  },
]

const events: EventRecord[] = [
  { timestamp: now - 1000 * 42, eventName: 'cuckoo.island.lesson.started', payload: '{"subject":"英语","room":"高一(3)班","period":2}', level: 'normal' },
  { timestamp: now - 1000 * 60 * 3, eventName: 'cuckoo.island.state', payload: '{"state":"in_class","remaining":1180}', level: 'normal' },
  { timestamp: now - 1000 * 60 * 9, eventName: 'weather.updated', payload: '{"temp":18.5,"text":"多云"}', level: 'normal' },
  { timestamp: now - 1000 * 60 * 14, eventName: 'cuckoo.island.lesson.ended', payload: '{"subject":"数学"}', level: 'normal' },
  { timestamp: now - 1000 * 60 * 21, eventName: 'plugin.load.failed', payload: '{"id":"cuckoo.active.lockscreen","error":"缺少 pywin32"}', level: 'error' },
  { timestamp: now - 1000 * 60 * 33, eventName: 'cuckoo.island.break.started', payload: '{"duration":600}', level: 'normal' },
  { timestamp: now - 1000 * 60 * 41, eventName: 'core.settings.applied', payload: '{"changed":["appearance.theme"]}', level: 'warning' },
  { timestamp: now - 1000 * 60 * 58, eventName: 'cuckoo.island.lesson.started', payload: '{"subject":"数学","period":1}', level: 'normal' },
]

const logs: LogEntry[] = [
  { timestamp: now - 900, level: 'info', message: 'Core 已就绪，命名管道 CuckooCoreInterfaceBridge 正在监听。', logger: 'core' },
  { timestamp: now - 2400, level: 'info', message: '已加载插件 cuckoo.island.bridge（Base / python）', logger: 'plugin_manager' },
  { timestamp: now - 2600, level: 'debug', message: 'PythonKernel: 选择解释器 C:\\Python311\\python.exe (3.11.9)', logger: 'runtime' },
  { timestamp: now - 5000, level: 'warn', message: '插件 cuckoo.active.lockscreen 加载失败：缺少 pywin32', logger: 'plugin_manager' },
  { timestamp: now - 8000, level: 'info', message: '事件 cuckoo.island.lesson.started 已分发至 2 个监听者', logger: 'event_bus' },
  { timestamp: now - 12000, level: 'error', message: 'Daemon 保活探测超时一次，已自动重试成功。', logger: 'daemon' },
  { timestamp: now - 18000, level: 'info', message: '配置已写入 configs/core.json', logger: 'config' },
]

const runtimeList: RuntimeInfo[] = [
  {
    kernelId: 'cuckoo.kernel.python',
    name: 'PythonKernel',
    kernelVersion: '1.2.0',
    runtime: 'python',
    status: 'running',
    initialized: true,
    loopStarted: true,
    runtimeVersion: '3.11.9',
    home: 'C:\\Python311',
    source: 'system',
    embedded: false,
    pluginCount: 3,
    capabilities: ['status', 'restart', 'selectHome'],
    lastError: '',
  },
  {
    kernelId: 'cuckoo.kernel.lua',
    name: 'LuaKernel',
    kernelVersion: '1.2.0',
    runtime: 'lua',
    status: 'running',
    initialized: true,
    loopStarted: true,
    runtimeVersion: 'Lua 5.4.6',
    home: '',
    source: 'embedded',
    embedded: true,
    pluginCount: 1,
    capabilities: [],
    lastError: '',
  },
]

const pluginConfigs: Record<string, PluginConfig> = {
  'cuckoo.island.bridge': {
    pluginId: 'cuckoo.island.bridge',
    config: JSON.stringify({ classisland_dir: 'I:\\私人\\02_软件应用\\课表', poll_seconds: 15, notify_break: true }, null, 2),
    configPage: 'C:\\CuckooInterface\\user\\Base\\CuckooIslandBase\\config.html',
    hasConfigPage: true,
  },
  'cuckoo.active.bell': {
    pluginId: 'cuckoo.active.bell',
    config: JSON.stringify({ device: 'COM3', baud: 9600, ring_seconds: 8 }, null, 2),
    configPage: '',
    hasConfigPage: false,
  },
}

const panel: SettingPanel = {
  pages: [
    {
      key: 'general',
      name: '通用',
      sections: [
        {
          key: 'startup',
          name: '启动',
          settings: [
            {
              key: 'startup.autoStartCore',
              name: '随界面启动 Core',
              description: '打开界面时自动请求 Daemon 启动 Core。',
              displayName: true,
              displayDescription: true,
              editor: { type: 'switch', states: [] },
              actions: [],
              value: true,
              defaultValue: true,
            },
            {
              key: 'startup.minimizeToTray',
              name: '关闭窗口时最小化到托盘',
              description: '保持 Daemon 与 Core 继续运行。',
              displayName: true,
              displayDescription: true,
              editor: { type: 'switch', states: [] },
              actions: [],
              value: true,
              defaultValue: true,
            },
          ],
        },
        {
          key: 'storage',
          name: '存储',
          settings: [
            {
              key: 'storage.dataDir',
              name: '数据目录',
              description: '插件、配置与日志的根目录。',
              displayName: true,
              displayDescription: true,
              editor: { type: 'text', readOnly: false, placeholder: '选择目录…', multiLine: false },
              actions: [{ key: 'storage.dataDir', type: 'browseDirectory', text: '浏览' }],
              value: 'C:\\CuckooInterface',
              defaultValue: '',
            },
            {
              key: 'storage.logRetentionDays',
              name: '日志保留天数',
              description: '超过该天数的日志会在启动时清理。',
              displayName: true,
              displayDescription: true,
              editor: { type: 'slider', min: 1, max: 30, step: 1, unit: '天' },
              actions: [],
              value: 7,
              defaultValue: 7,
            },
          ],
        },
      ],
    },
  ],
}

const registered: RegisteredEvent[] = [
  { eventName: 'cuckoo.island.lesson.started', provider: 'ClassIslandBridge', listenerCount: 2 },
  { eventName: 'cuckoo.island.lesson.ended', provider: 'ClassIslandBridge', listenerCount: 2 },
  { eventName: 'cuckoo.island.break.started', provider: 'ClassIslandBridge', listenerCount: 1 },
  { eventName: 'weather.updated', provider: 'WeatherWidget', listenerCount: 0 },
  { eventName: 'core.ready', provider: 'core', listenerCount: 3 },
]

const eventOptions: EventOption[] = [
  { name: 'cuckoo.island.lesson.started', defaultPayload: '{"subject":"英语","period":1}' },
  { name: 'cuckoo.island.lesson.ended', defaultPayload: '{"subject":"英语"}' },
  { name: 'cuckoo.island.break.started', defaultPayload: '{"duration":600}' },
  { name: 'weather.updated', defaultPayload: '{"temp":20,"text":"晴"}' },
]

const runtimeOperations: RuntimeOperation[] = [
  { id: 'status', name: '查询状态', description: '返回运行时当前的初始化与循环状态。' },
  { id: 'restart', name: '重启运行时', description: '重新初始化解释器并重载插件。' },
  { id: 'selectHome', name: '切换解释器', description: '在已发现的 CPython 安装之间切换。' },
]

const overview: SystemOverview = {
  totalPlugins: plugins.length,
  activePlugins: plugins.filter((p) => p.isEnabled && p.isLoaded).length,
  totalKernels: 2,
  activeKernels: 2,
  eventCountToday: 128,
  errorCountToday: 1,
  cpuUsage: 12.4,
  memoryUsageMB: 210.6,
  uptime: '3h 42m',
}

let eventSeq = 0

export async function demoRpc<T>(method: string, params?: unknown): Promise<T> {
  const p = (params ?? {}) as Record<string, unknown>
  await new Promise((r) => setTimeout(r, 90))

  switch (method) {
    case 'host.info':
      return { version: '1.0.0', corePipe: 'CuckooCoreInterfaceBridge', daemonPipe: 'CuckooDaemonInterfaceBridge', dataDir: 'C:\\CuckooInterface', demo: true } as T
    case 'getOverview':
      return {
        ...overview,
        totalPlugins: plugins.length,
        activePlugins: plugins.filter((x) => x.isEnabled && x.isLoaded).length,
      } as T
    case 'getPlugins':
      return [...plugins] as T
    case 'togglePlugin': {
      const item = plugins.find((x) => x.id === p.id)
      if (item) {
        item.isEnabled = Boolean(p.enabled)
        item.isLoaded = Boolean(p.enabled)
      }
      return true as T
    }
    case 'removePlugin': {
      const idx = plugins.findIndex((x) => x.id === p.id)
      if (idx >= 0) plugins.splice(idx, 1)
      return true as T
    }
    case 'loadPlugin':
    case 'unloadPlugin':
      return true as T
    case 'installPlugin':
      return true as T
    case 'getPluginConfig':
      return (pluginConfigs[String(p.id)] ?? {
        pluginId: String(p.id),
        config: '{}',
        configPage: '',
        hasConfigPage: false,
      }) as T
    case 'savePluginConfig': {
      const id = String(p.id)
      pluginConfigs[id] = {
        pluginId: id,
        config: String(p.config ?? '{}'),
        configPage: pluginConfigs[id]?.configPage ?? '',
        hasConfigPage: pluginConfigs[id]?.hasConfigPage ?? false,
      }
      return true as T
    }
    case 'getRecentEvents':
      return [...events] as T
    case 'getRegisteredEvents':
      return [...registered] as T
    case 'getEventOptions':
      return [...eventOptions] as T
    case 'publishEvent': {
      const record: EventRecord = {
        timestamp: Date.now() / 1000,
        eventName: String(p.name),
        payload: String(p.payload ?? '{}'),
        level: 'normal',
      }
      events.unshift(record)
      eventSeq += 1
      return record as T
    }
    case 'getLogs':
      return [...logs] as T
    case 'clearLogs':
      logs.length = 0
      return true as T
    case 'getSettingsPanel':
      return structuredClone(panel) as T
    case 'getAppearanceSettings':
      return { theme: 'dark', accentColor: '#3291FF', fontScale: 1 } as T
    case 'saveSettings':
      return { saved: true, applied: Object.keys(p), requiresRestart: [], errors: {} } as T
    case 'getRuntimes':
      return structuredClone(runtimeList) as T
    case 'getRuntimeSettingsPanel':
      return {
        pages: [
          {
            key: 'runtime',
            name: '运行时',
            sections: [
              {
                key: 'interp',
                name: '解释器',
                settings: [
                  {
                    key: 'runtime.home',
                    name: '解释器目录',
                    description: '选择 PythonKernel 使用的 CPython 安装。',
                    displayName: true,
                    displayDescription: true,
                    editor: { type: 'text', readOnly: true, placeholder: '未选择', multiLine: false },
                    actions: [
                      { key: 'runtime.home', type: 'browseRuntime', text: '刷新' },
                      { key: 'runtime.home', type: 'applyRuntime', text: '应用' },
                    ],
                    value: 'C:\\Python311',
                    defaultValue: '',
                  },
                ],
              },
            ],
          },
        ],
      } as T
    case 'getRuntimeState':
      return { initialized: true, loopStarted: true, threadAlive: true, activePlugins: 3 } as T
    case 'setRuntimeSetting':
      return { ok: true, error: '' } as T
    case 'getRuntimeOperations':
      return [...runtimeOperations] as T
    case 'invokeRuntimeOperation':
      return { ok: true, message: `已执行 ${String(p.operationId)}` } as T
    case 'getRuntimeSelectionPanel':
      return { pages: [] } as T
    case 'selectRuntime':
      return { ok: true, requiresRestart: true, selectedHome: String(p.home), effectiveHome: String(p.home), effectiveVersion: '3.11.9', effectiveSource: 'config' } as T
    case 'pingDaemon':
      return 'pong' as T
    case 'startCore':
    case 'stopCore':
    case 'restartCore':
      return true as T
    case 'host.status':
      return { core: true, daemon: true } as T
    case 'host.openPluginConfig':
      return true as T
    case 'host.window.drag':
    case 'host.window.minimize':
    case 'host.window.toggleMaximize':
    case 'host.window.close':
    case 'host.window.theme':
      return true as T
    case 'host.browseFile':
      return 'C:\\CuckooInterface\\user\\Base\\demo.zip' as T
    case 'host.browseDirectory':
      return 'C:\\CuckooInterface\\user' as T
    case 'host.openExternal':
      return true as T
    default:
      if (eventSeq > 0 && method === 'noop') return true as T
      throw new Error(`demo 模式未实现的方法：${method}`)
  }
}
