import { createContext, useContext } from 'react'
import type { ConnectionState } from './types'

export type ThemeMode = 'light' | 'dark' | 'system'

export interface AppState {
  demo: boolean
  /** 宿主程序集版本（host.info），未取到时为空串。 */
  version: string
  connection: ConnectionState
  checking: boolean
  refreshConnection: () => void
  theme: ThemeMode
  setTheme: (theme: ThemeMode) => void
  accent: string
  setAccent: (accent: string) => void
  fontScale: number
  setFontScale: (scale: number) => void
  navigate: (page: string) => void
}

export const AppContext = createContext<AppState | null>(null)

export function useApp(): AppState {
  const value = useContext(AppContext)
  if (!value) throw new Error('AppContext 未挂载')
  return value
}

export const ACCENTS = [
  { name: '靛蓝', value: '#3291FF' },
  { name: '薄荷', value: '#39C6A0' },
  { name: '琥珀', value: '#E8A33D' },
  { name: '玫瑰', value: '#F5588A' },
  { name: '紫罗兰', value: '#8B7CF6' },
] as const
