// 跨页选择：插件页“打开配置”把目标插件交给配置页。
let pendingPluginId: string | null = null

export function setPendingPlugin(id: string) {
  pendingPluginId = id
}

export function takePendingPlugin(): string | null {
  const value = pendingPluginId
  pendingPluginId = null
  return value
}
