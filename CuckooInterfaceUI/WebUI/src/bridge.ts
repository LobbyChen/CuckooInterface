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

export function rpc<T>(method: string, params?: unknown): Promise<T> {
  if (isDemo) return demoRpc<T>(method, params)
  if (!webview) return Promise.reject(new Error('宿主不可用'))

  const id = ++sequence
  return new Promise<T>((resolve, reject) => {
    pending.set(id, { resolve: resolve as (v: unknown) => void, reject })
    try {
      webview.postMessage({ id, method, params: params ?? null })
    } catch (error) {
      pending.delete(id)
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
