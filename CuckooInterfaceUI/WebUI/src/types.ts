// 与 Go Core / C# CoreBackend 的 IPC DTO 对齐的前端类型定义。
// 字段名由宿主以 camelCase 序列化，与服务端原始 JSON 保持一致。

export type PluginKind = 'kernel' | 'base' | 'active' | 'unknown'

export interface SystemOverview {
  totalPlugins: number
  activePlugins: number
  totalKernels: number
  activeKernels: number
  eventCountToday: number
  errorCountToday: number
  cpuUsage: number
  memoryUsageMB: number
  uptime: string
}

export interface PluginInfo {
  id: string
  name: string
  version: string
  description: string
  runtimeType: string
  type: PluginKind
  author: string
  providedEvents: string[]
  listeners: string[]
  hasConfigPage: boolean
  isEnabled: boolean
  isLoaded: boolean
}

export type EventLevel = 'normal' | 'warning' | 'error'

export interface EventRecord {
  timestamp: number
  eventName: string
  payload: string
  level: EventLevel
}

export interface RegisteredEvent {
  eventName: string
  provider: string
  listenerCount: number
}

export interface EventOption {
  name: string
  defaultPayload: string
}

export type LogLevel = 'debug' | 'info' | 'warn' | 'error'

export interface LogEntry {
  timestamp: number
  level: LogLevel
  message: string
  logger: string
}

export interface PluginConfig {
  pluginId: string
  config: string
  configPage: string
  hasConfigPage: boolean
}

export type EditorType = 'text' | 'slider' | 'switch' | 'select' | 'color'

export interface TextEditor {
  type: 'text'
  readOnly: boolean
  placeholder: string
  multiLine: boolean
}

export interface SliderEditor {
  type: 'slider'
  min: number
  max: number
  step: number
  unit: string
}

export interface TextOption {
  value: unknown
  text: string
}

export interface SwitchEditor {
  type: 'switch'
  states: TextOption[]
}

export interface SelectEditor {
  type: 'select'
  options: TextOption[]
}

export interface ColorEditor {
  type: 'color'
  colors: string[]
  columns: number
}

export type Editor = TextEditor | SliderEditor | SwitchEditor | SelectEditor | ColorEditor

export type SettingActionType =
  | 'browseFile'
  | 'browseDirectory'
  | 'reset'
  | 'refreshRuntime'
  | 'browseRuntime'
  | 'applyRuntime'
  | 'browse-file'
  | 'browse-directory'
  | 'refresh-runtime'
  | 'browse-runtime'
  | 'apply-runtime'

export interface SettingAction {
  key: string
  type: SettingActionType
  text: string
}

export interface Setting {
  key: string
  name: string
  description: string
  displayName: boolean
  displayDescription: boolean
  editor: Editor
  actions: SettingAction[]
  value: unknown
  defaultValue: unknown
}

export interface SettingSection {
  key: string
  name: string
  settings: Setting[]
}

export interface SettingPage {
  key: string
  name: string
  sections: SettingSection[]
}

export interface SettingPanel {
  pages: SettingPage[]
}

export interface SettingsApplyResult {
  saved: boolean
  applied: string[]
  requiresRestart: string[]
  errors: Record<string, string>
}

export interface RuntimeInfo {
  kernelId: string
  name: string
  kernelVersion: string
  runtime: string
  status: 'running' | 'starting' | 'stopped' | 'error' | string
  initialized: boolean
  loopStarted: boolean
  runtimeVersion: string
  home: string
  source: string
  embedded: boolean
  pluginCount: number
  capabilities: string[]
  lastError: string
}

export interface RuntimeOperation {
  id: string
  name: string
  description: string
}

export interface RuntimeOperationResult {
  ok: boolean
  error: string
}

export interface RuntimeSelectionResult {
  ok: boolean
  requiresRestart: boolean
  selectedHome: string
  effectiveHome: string
  effectiveVersion: string
  effectiveSource: string
}

export interface HostInfo {
  version: string
  corePipe: string
  daemonPipe: string
  dataDir: string
  demo: boolean
}

export interface ConnectionState {
  core: boolean
  daemon: boolean
}

export type HostEvent =
  | { type: 'connection'; data: ConnectionState }
  | { type: 'quitRequest'; data?: unknown }
  | { type: 'theme'; data: { theme: 'light' | 'dark' | 'system'; accent: string; fontScale: number } }
  | { type: 'toast'; data: { kind: 'info' | 'success' | 'warning' | 'error'; title?: string; message: string } }
