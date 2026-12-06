import { toast } from '@/components/liquid-glass/glass-toast'

export type NotifyKind = 'success' | 'error' | 'info' | 'warning'

/** 统一的通知出口：全部走 kit 的玻璃 toast，不做自定义动效。 */
export function notify(kind: NotifyKind, message: string, description?: string) {
  const options = description ? { description } : undefined
  try {
    toast[kind](message, options)
  } catch {
    // 宿主尚未挂载 toaster 时静默失败，避免打断主流程。
  }
}

export function notifyError(error: unknown, fallback = '操作失败') {
  const message = error instanceof Error ? error.message : String(error)
  notify('error', fallback, message)
}
