// 宿主桥：WebView2 ↔ WPF。宿主以 postMessage 收发 JSON，与 Go Core 的命名管道协议解耦。
// 未检测到宿主时（浏览器内直接打开），退回 demo 数据，便于设计评审。
import { demoRpc } from './demo'
import type { HostEvent, HostInfo } from './types'

type Incoming =
  | { id: number; ok: true; data?: unknown }
  | { id: number; ok: false; error: string }
  | { type: 'event'; name: HostEvent['type']; data: unknown }

interface WebViewBridge {
  postMessage: (message: unknown) => void
  addEventListener: (type: 'message', handler: (e: { data: unknown }) => void) => void
}

const webview = (window as unknown as { chrome?: { webview?: WebViewBridge } }).chrome?.webview
const forceDemo = new URLSearchParams(window.location.search).get('demo') === '1'

export const isDemo = !webview || forceDemo

/** 单次调用的最长等待时间。宿主异常（如后端挂死）时不让 UI 无限等待。 */
const RPC_TIMEOUT = 20000

let sequence = 0
const pending = new Map<number, { resolve: (v: unknown) => void; reject: (e: Error) => void }>()
const subscribers = new Set<(event: HostEvent) => void>()

if (webview) {
  webview.addEventListener('message', (event) => {
    const message = event.data as Incoming
    if (!message || typeof message !== 'object') return
    if ('type' in message && message.type === 'event') {
      const payload = { type: message.name, data: message.data } as HostEvent
      subscribers.forEach((fn) => fn(payload))
      return
    }
    if ('id' in message) {
      const entry = pending.get(message.id)
      if (!entry) return
      pending.delete(message.id)
      if (message.ok) entry.resolve(message.data)
      else entry.reject(new Error(message.error || '宿主调用失败'))
    }
  })
}

export function onHostEvent(handler: (event: HostEvent) => void): () => void {
  subscribers.add(handler)
  return () => subscribers.delete(handler)
}

/* ── 后端就绪通知 ───────────────────────────────────────────────────────
   Core 与界面是并行启动的，界面通常先就绪：首屏请求会落在 Core 尚未监听
   管道的窗口里而全部失败。之后心跳虽然能把状态改回“在线”，但页面数据不会
   自己回来。这里把“离线 → 在线”的跳变广播出去，数据加载统一重新执行。 */

const backendReadySubs = new Set<() => void>()

export function notifyBackendReady(): void {
  backendReadySubs.forEach((fn) => {
    try {
      fn()
    } catch {
      // 单个订阅失败不影响其它页面。
    }
  })
}

export function onBackendReady(handler: () => void): () => void {
  backendReadySubs.add(handler)
  return () => backendReadySubs.delete(handler)
}

/* ── 结果归一化 ─────────────────────────────────────────────────────────
   Go 端某些字段是 nil 切片，JSON 里就是 null；C# 反序列化后同样是 null。
   前端若直接 .slice() / .length 会抛 TypeError，React 会卸载整棵树 —— 表现为
   整窗黑屏（插件页、配置页即为此原因）。这里在唯一的入口处收敛成可靠形状，
   页面代码即可安全假设数组与字符串始终存在。 */

const list = (value: unknown): string[] =>
  Array.isArray(value) ? value.map((item) => (typeof item === 'string' ? item : String(item ?? ''))).filter((item) => item.length > 0) : []

const text = (value: unknown, fallback = ''): string =>
  typeof value === 'string' ? value : value === null || value === undefined ? fallback : String(value)

const bool = (value: unknown): boolean => value === true

const num = (value: unknown, fallback = 0): number => {
  const parsed = typeof value === 'number' ? value : Number(value)
  return Number.isFinite(parsed) ? parsed : fallback
}

function normalizePlugin(raw: unknown) {
  const item = (raw ?? {}) as Record<string, unknown>
  const type = text(item.type).toLowerCase()
  return {
    id: text(item.id),
    name: text(item.name, text(item.id)),
    version: text(item.version, '1.0.0'),
    description: text(item.description),
    runtimeType: text(item.runtimeType),
    type: (type === 'kernel' || type === 'base' || type === 'active' ? type : 'unknown') as
      | 'kernel'
      | 'base'
      | 'active'
      | 'unknown',
    author: text(item.author),
    providedEvents: list(item.providedEvents),
    listeners: list(item.listeners),
    hasConfigPage: bool(item.hasConfigPage),
    isEnabled: bool(item.isEnabled),
    isLoaded: bool(item.isLoaded),
  }
}

function normalizeRuntime(raw: unknown) {
  const item = (raw ?? {}) as Record<string, unknown>
  return {
    kernelId: text(item.kernelId),
    name: text(item.name, text(item.kernelId)),
    kernelVersion: text(item.kernelVersion),
    runtime: text(item.runtime),
    status: text(item.status, 'stopped'),
    initialized: bool(item.initialized),
    loopStarted: bool(item.loopStarted),
    runtimeVersion: text(item.runtimeVersion),
    home: text(item.home),
    source: text(item.source),
    embedded: bool(item.embedded),
    pluginCount: num(item.pluginCount),
    capabilities: list(item.capabilities),
    lastError: text(item.lastError),
  }
}

function normalizeEvent(raw: unknown) {
  const item = (raw ?? {}) as Record<string, unknown>
  const level = text(item.level).toLowerCase()
  return {
    timestamp: num(item.timestamp),
    eventName: text(item.eventName),
    payload: text(item.payload, '{}'),
    level: (level === 'warning' || level === 'error' ? level : 'normal') as 'normal' | 'warning' | 'error',
  }
}

function normalizeLog(raw: unknown) {
  const item = (raw ?? {}) as Record<string, unknown>
  const level = text(item.level).toLowerCase()
  return {
    timestamp: num(item.timestamp),
    level: (level === 'debug' || level === 'warn' || level === 'error' ? level : 'info') as 'debug' | 'info' | 'warn' | 'error',
    message: text(item.message),
    logger: text(item.logger),
  }
}

/** 设置面板是深层结构，页面会对 pages/sections/settings/actions 直接做 map。 */
function normalizePanel(raw: unknown) {
  const panel = (raw ?? {}) as Record<string, unknown>
  const pages = Array.isArray(panel.pages) ? panel.pages : []
  return {
    pages: pages.map((page, pageIndex) => {
      const p = (page ?? {}) as Record<string, unknown>
      const sections = Array.isArray(p.sections) ? p.sections : []
      return {
        key: text(p.key, `page-${pageIndex}`),
        name: text(p.name, '设置'),
        sections: sections.map((section, sectionIndex) => {
          const s = (section ?? {}) as Record<string, unknown>
          const settings = Array.isArray(s.settings) ? s.settings : []
          return {
            key: text(s.key, `section-${sectionIndex}`),
            name: text(s.name),
            settings: settings.map((setting, settingIndex) => {
              const item = (setting ?? {}) as Record<string, unknown>
              const editor = (item.editor ?? { type: 'text' }) as Record<string, unknown>
              return {
                key: text(item.key, `setting-${settingIndex}`),
                name: text(item.name, text(item.key)),
                description: text(item.description),
                displayName: item.displayName !== false,
                displayDescription: item.displayDescription !== false,
                editor: {
                  ...editor,
                  type: text(editor.type, 'text').toLowerCase(),
                  options: Array.isArray(editor.options) ? editor.options : [],
                  states: Array.isArray(editor.states) ? editor.states : [],
                  colors: list(editor.colors),
                },
                actions: Array.isArray(item.actions) ? item.actions : [],
                value: item.value,
                defaultValue: item.defaultValue,
              }
            }),
          }
        }),
      }
    }),
  }
}

function normalizeResult(method: string, data: unknown): unknown {
  switch (method) {
    case 'getPlugins':
      return Array.isArray(data) ? data.map(normalizePlugin) : []
    case 'getRuntimes':
      return Array.isArray(data) ? data.map(normalizeRuntime) : []
    case 'getRecentEvents':
      return Array.isArray(data) ? data.map(normalizeEvent) : []
    case 'publishEvent':
      return data ? normalizeEvent(data) : null
    case 'getLogs':
      return Array.isArray(data) ? data.map(normalizeLog) : []
    case 'getSettingsPanel':
    case 'getRuntimeSettingsPanel':
    case 'getRuntimeSelectionPanel':
      return normalizePanel(data)
    case 'getPluginConfig': {
      const item = (data ?? {}) as Record<string, unknown>
      return {
        pluginId: text(item.pluginId),
        config: text(item.config, '{}'),
        configPage: text(item.configPage),
        hasConfigPage: bool(item.hasConfigPage),
      }
    }
    case 'getRegisteredEvents':
      return Array.isArray(data)
        ? data.map((raw) => {
            const item = (raw ?? {}) as Record<string, unknown>
            return {
              eventName: text(item.eventName),
              provider: text(item.provider),
              listenerCount: num(item.listenerCount),
            }
          })
        : []
    case 'getEventOptions':
      return Array.isArray(data)
        ? data.map((raw) => {
            const item = (raw ?? {}) as Record<string, unknown>
            return { name: text(item.name), defaultPayload: text(item.defaultPayload, '{}') }
          })
        : []
    case 'getRuntimeOperations':
      return Array.isArray(data)
        ? data.map((raw) => {
            const item = (raw ?? {}) as Record<string, unknown>
            return { id: text(item.id), name: text(item.name), description: text(item.description) }
          })
        : []
    case 'getOverview': {
      const item = (data ?? {}) as Record<string, unknown>
      return {
        totalPlugins: num(item.totalPlugins),
        activePlugins: num(item.activePlugins),
        totalKernels: num(item.totalKernels),
        activeKernels: num(item.activeKernels),
        eventCountToday: num(item.eventCountToday),
        errorCountToday: num(item.errorCountToday),
        cpuUsage: num(item.cpuUsage),
        memoryUsageMB: num(item.memoryUsageMB),
        uptime: text(item.uptime),
      }
    }
    case 'getAppearanceSettings': {
      const item = (data ?? {}) as Record<string, unknown>
      return {
        theme: text(item.theme, 'system'),
        accentColor: text(item.accentColor),
        fontScale: num(item.fontScale, 100),
      }
    }
    default:
      return data
  }
}

export function rpc<T>(method: string, params?: unknown): Promise<T> {
  if (isDemo) return demoRpc<T>(method, params).then((data) => normalizeResult(method, data) as T)
  if (!webview) return Promise.reject(new Error('宿主不可用'))

  const id = ++sequence
  return new Promise<T>((resolve, reject) => {
    const timer = window.setTimeout(() => {
      if (!pending.has(id)) return
      pending.delete(id)
      reject(new Error(`宿主调用超时（${method}）`))
    }, RPC_TIMEOUT)

    pending.set(id, {
      resolve: (value) => {
        window.clearTimeout(timer)
        resolve(normalizeResult(method, value) as T)
      },
      reject: (error) => {
        window.clearTimeout(timer)
        reject(error)
      },
    })

    try {
      webview.postMessage({ id, method, params: params ?? null })
    } catch (error) {
      pending.delete(id)
      window.clearTimeout(timer)
      reject(error instanceof Error ? error : new Error(String(error)))
    }
  })
}

export const hostInfo = () => rpc<HostInfo>('host.info')

/** 窗口控制：不等待返回值，避免拖动时产生额外延迟。 */
export const hostWindow = {
  drag: () => void rpc('host.window.drag').catch(() => undefined),
  minimize: () => void rpc('host.window.minimize').catch(() => undefined),
  toggleMaximize: () => void rpc('host.window.toggleMaximize').catch(() => undefined),
  close: () => void rpc('host.window.close').catch(() => undefined),
  setTheme: (theme: 'light' | 'dark' | 'system') => void rpc('host.window.theme', { theme }).catch(() => undefined),
}

export const hostDialog = {
  browseFile: (options?: { filter?: string; title?: string }) => rpc<string | null>('host.browseFile', options),
  browseDirectory: (options?: { title?: string }) => rpc<string | null>('host.browseDirectory', options),
  openExternal: (url: string) => rpc<boolean>('host.openExternal', { url }),
}
