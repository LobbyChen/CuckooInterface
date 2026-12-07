import { useEffect, useMemo, useState } from 'react'

import {
  GlassActionButton,
  GlassBadge,
  GlassButton,
  GlassButtonGroup,
  GlassButtonGroupItem,
  GlassButtonGroupSeparator,
} from '@/components/liquid-glass'
import { rpc } from '@/bridge'
import { useApp } from '@/state'
import { Icon } from '@/ui/icons'
import { Empty, KindTag, KV, PageHeader, Panel, SectionTitle, Skeleton, cn } from '@/ui/kit'
import { notify, notifyError } from '@/ui/notify'
import { takePendingPlugin } from '@/ui/selection'
import { SettingsForm, changedKeys, initialValues, type SettingValues } from '@/ui/settings'
import { useAsync } from '@/ui/useAsync'
import type {
  PluginConfig,
  PluginInfo,
  RuntimeInfo,
  RuntimeOperation,
  SettingPanel,
  SettingActionType,
} from '@/types'

export default function ConfigPage() {
  const plugins = useAsync<PluginInfo[]>(() => rpc('getPlugins'), [])
  const [selected, setSelected] = useState<string | null>(() => takePendingPlugin())

  const list = useMemo(() => {
    const items = plugins.data ?? []
    return items.filter((plugin) => plugin.type === 'kernel' || plugin.hasConfigPage)
  }, [plugins.data])

  useEffect(() => {
    if (selected || list.length === 0) return
    setSelected(list[0].id)
  }, [list, selected])

  const current = list.find((item) => item.id === selected)

  return (
    <div>
      <PageHeader title="配置" description="插件配置页与 Kernel 运行时管理。" />

      <div className="grid grid-cols-[264px_minmax(0,1fr)] gap-3">
        <Panel className="flex max-h-[calc(100vh-190px)] flex-col p-2">
          <div className="mb-1 flex items-center justify-between px-2 py-1.5">
            <span className="text-[11px] font-medium uppercase tracking-[0.07em] text-faint">插件列表</span>
            <button
              type="button"
              aria-label="刷新插件列表"
              onClick={plugins.reload}
              className="press flex size-6 items-center justify-center rounded-md text-foreground/50 hover:bg-black/6 hover:text-foreground dark:hover:bg-white/10"
            >
              <Icon name="refresh" size={13} />
            </button>
          </div>

          <div className="min-h-0 flex-1 overflow-y-auto">
            {plugins.loading ? (
              <div className="space-y-1 p-1">
                {[0, 1, 2].map((index) => (
                  <Skeleton key={index} className="h-10 w-full" />
                ))}
              </div>
            ) : list.length === 0 ? (
              <p className="px-2 py-6 text-center text-[12px] text-muted-foreground">没有可配置的插件。</p>
            ) : (
              <div className="flex flex-col gap-0.5">
                {list.map((plugin) => (
                  <button
                    key={plugin.id}
                    type="button"
                    onClick={() => setSelected(plugin.id)}
                    className={cn(
                      'press flex items-center gap-2.5 rounded-[10px] px-2 py-2 text-left transition-colors',
                      selected === plugin.id
                        ? 'bg-white/72 shadow-[0_1px_2px_rgba(0,0,0,0.05)] dark:bg-white/12'
                        : 'hover:bg-black/4 dark:hover:bg-white/6',
                    )}
                  >
                    <span
                      className={cn(
                        'flex size-7 shrink-0 items-center justify-center rounded-[8px] border border-border',
                        plugin.type === 'kernel' ? 'bg-[#8b7cf6]/10 text-[#8b7cf6]' : 'bg-[#3ea8ff]/10 text-[#3ea8ff]',
                      )}
                    >
                      <Icon name={plugin.type === 'kernel' ? 'layers' : 'sliders'} size={13} />
                    </span>
                    <span className="min-w-0 flex-1">
                      <span className="block truncate text-[12.5px] font-medium">{plugin.name}</span>
                      <span className="block truncate text-[10.5px] text-muted-foreground">
                        {plugin.type === 'kernel' ? '运行时' : plugin.runtimeType || '插件'}
                      </span>
                    </span>
                  </button>
                ))}
              </div>
            )}
          </div>
        </Panel>

        <div className="min-w-0">
          {!current ? (
            <Panel className="p-0">
              <Empty icon="sliders" title="请选择左侧插件" description="从左侧列表选择一个插件以查看其配置项。" />
            </Panel>
          ) : current.type === 'kernel' ? (
            <KernelDetail kernel={current} />
          ) : (
            <PluginDetail plugin={current} />
          )}
        </div>
      </div>
    </div>
  )
}

/* ── 插件配置（由插件自带的 HTML 配置页负责） ─────────────────────── */

function PluginDetail({ plugin }: { plugin: PluginInfo }) {
  const config = useAsync<PluginConfig>(() => rpc('getPluginConfig', { id: plugin.id }), [plugin.id])
  const [editing, setEditing] = useState(false)
  const [draft, setDraft] = useState('')

  useEffect(() => {
    if (!editing && config.data) setDraft(pretty(config.data.config))
  }, [config.data, editing])

  const openPage = async () => {
    try {
      await rpc('host.openPluginConfig', { id: plugin.id })
      notify('info', '已打开插件配置页', plugin.name)
    } catch (error) {
      notifyError(error, '无法打开配置页')
    }
  }

  const save = async () => {
    try {
      JSON.parse(draft)
    } catch {
      notify('error', 'JSON 格式有误', '请检查括号与引号后重试。')
      return
    }
    await rpc('savePluginConfig', { id: plugin.id, config: draft })
    notify('success', '插件配置已保存')
    setEditing(false)
    config.reload()
  }

  return (
    <div className="flex flex-col gap-3">
      <Panel className="p-5">
        <div className="flex items-start justify-between gap-4">
          <div className="min-w-0">
            <div className="flex items-center gap-2">
              <h2 className="text-[17px] font-semibold">{plugin.name}</h2>
              <KindTag kind={plugin.type} />
              <span className="rounded-full border border-border px-1.5 py-[1px] font-mono text-[10px] text-muted-foreground">
                {plugin.version}
              </span>
            </div>
            <p className="mt-1 truncate font-mono text-[11px] text-muted-foreground">{plugin.id}</p>
          </div>
          <div className="flex shrink-0 items-center gap-2">
            <GlassButton size="sm" onClick={config.reload} icon={<Icon name="refresh" size={13} />}>
              刷新
            </GlassButton>
            <GlassButton
              size="sm"
              onClick={openPage}
              disabled={!plugin.hasConfigPage}
              icon={<Icon name="external" size={13} />}
            >
              打开配置页
            </GlassButton>
          </div>
        </div>

        <p className="mt-3 text-[12.5px] leading-relaxed text-muted-foreground">{plugin.description || '该插件没有提供描述。'}</p>

        <div className="mt-4 grid grid-cols-3 gap-2">
          <MiniFact label="运行时" value={plugin.runtimeType ? plugin.runtimeType.toUpperCase() : '—'} />
          <MiniFact label="配置页" value={config.data?.hasConfigPage ? '已声明' : '未提供'} />
          <MiniFact label="事件" value={`↑ ${plugin.providedEvents.length} / ↓ ${plugin.listeners.length}`} />
        </div>
      </Panel>

      <Panel className="p-5">
        <SectionTitle
          icon="code"
          title="配置快照"
          hint="由 Core 保存的原始 JSON，配置页保存后会同步刷新。"
          actions={
            <>
              {editing ? (
                <GlassButton size="sm" onClick={() => setEditing(false)}>
                  取消
                </GlassButton>
              ) : null}
              <GlassButton size="sm" onClick={() => (editing ? void save() : setEditing(true))} icon={<Icon name={editing ? 'check' : 'code'} size={13} />}>
                {editing ? '保存' : '编辑 JSON'}
              </GlassButton>
            </>
          }
        />

        {config.loading ? (
          <Skeleton className="h-40 w-full" />
        ) : editing ? (
          <textarea
            value={draft}
            onChange={(event) => setDraft(event.target.value)}
            spellCheck={false}
            className="h-[240px] w-full resize-y rounded-[12px] border border-border bg-white/45 p-3 font-mono text-[11.5px] leading-relaxed outline-none transition-colors focus:border-[color:var(--ring)] dark:bg-black/30"
          />
        ) : (
          <pre className="max-h-[280px] overflow-auto rounded-[12px] border border-border bg-black/3 p-3 font-mono text-[11.5px] leading-relaxed dark:bg-black/30">
            {pretty(config.data?.config ?? '{}')}
          </pre>
        )}
      </Panel>
    </div>
  )
}

/* ── Kernel 运行时 ─────────────────────────────────────────────────── */

function KernelDetail({ kernel }: { kernel: PluginInfo }) {
  const runtimes = useAsync<RuntimeInfo[]>(() => rpc('getRuntimes'), [])
  const runtime = runtimes.data?.find((item) => item.kernelId === kernel.id)
  const panel = useAsync<SettingPanel>(() => rpc('getRuntimeSettingsPanel', { kernelId: kernel.id }), [kernel.id])
  const operations = useAsync<RuntimeOperation[]>(() => rpc('getRuntimeOperations', { kernelId: kernel.id }), [kernel.id])
  const state = useAsync<Record<string, unknown>>(() => rpc('getRuntimeState', { kernelId: kernel.id }), [kernel.id])

  const [values, setValues] = useState<SettingValues>({})
  const [baseline, setBaseline] = useState<SettingValues>({})

  useEffect(() => {
    if (!panel.data) return
    const initial = initialValues(panel.data)
    setValues(initial)
    setBaseline(initial)
  }, [panel.data])

  const dirty = useMemo(() => changedKeys(panel.data, values).length, [panel.data, values])

  const apply = async () => {
    if (!runtime) return
    const changed = changedKeys(panel.data, values)
    try {
      for (const key of changed) {
        const result = await rpc<{ ok: boolean; error: string }>('setRuntimeSetting', {
          kernelId: runtime.kernelId,
          key,
          value: values[key],
        })
        if (result && result.ok === false) throw new Error(result.error || key)
      }
      setBaseline(values)
      notify('success', '运行时设置已应用', `${changed.length} 项`)
      runtimes.reload()
    } catch (error) {
      notifyError(error, '应用运行时设置失败')
    }
  }

  const invoke = async (operation: RuntimeOperation) => {
    if (!runtime) return
    try {
      await rpc('invokeRuntimeOperation', { kernelId: runtime.kernelId, operationId: operation.id, request: {} })
      notify('success', `${operation.name} 已执行`)
      state.reload()
      runtimes.reload()
    } catch (error) {
      notifyError(error, `执行 ${operation.name} 失败`)
    }
  }

  const onAction = async (action: SettingActionType, key: string) => {
    if (!runtime) return
    const bare = action.replace(/-/g, '')
    if (bare === 'refreshRuntime') {
      runtimes.reload()
      notify('info', '已刷新运行时列表')
      return
    }
    if (bare === 'applyRuntime') {
      try {
        await rpc('selectRuntime', { kernelId: runtime.kernelId, home: String(values[key] ?? '') })
        notify('success', '已切换运行时，重启 Core 后生效')
      } catch (error) {
        notifyError(error, '切换运行时失败')
      }
    }
  }

  const statusTone = runtime?.status === 'running' ? 'ok' : runtime?.status === 'error' ? 'danger' : 'warn'

  return (
    <div className="flex flex-col gap-3">
      <Panel className="p-5">
        <div className="flex items-start justify-between gap-4">
          <div className="min-w-0">
            <div className="flex items-center gap-2">
              <h2 className="text-[17px] font-semibold">{kernel.name}</h2>
              <KindTag kind="kernel" />
            </div>
            <p className="mt-1 text-[12px] text-muted-foreground">
              {runtime ? `${runtimeText(runtime.runtime)} ${runtime.runtimeVersion || ''}` : '读取运行时信息…'}
            </p>
          </div>
          <GlassBadge dotColor={statusTone === 'ok' ? 'var(--ok)' : statusTone === 'danger' ? 'var(--danger)' : 'var(--warn)'}>
            {statusText(runtime?.status)}
          </GlassBadge>
        </div>

        {runtimes.loading || !runtime ? (
          <div className="mt-4 grid grid-cols-2 gap-2">
            {[0, 1, 2, 3].map((index) => (
              <Skeleton key={index} className="h-4 w-full" />
            ))}
          </div>
        ) : (
          <div className="mt-4 grid grid-cols-2 gap-x-6">
            <div>
              <KV label="Kernel 版本" value={runtime.kernelVersion || '—'} mono />
              <KV label="插件数量" value={runtime.pluginCount} />
              <KV label="运行时来源" value={sourceText(runtime.source)} />
            </div>
            <div>
              <KV label="运行时目录" value={runtime.home || '内置'} mono />
              <KV label="控制面" value={runtime.capabilities.length > 0 ? runtime.capabilities.join(' / ') : '未实现'} />
              <KV label="初始化" value={runtime.initialized ? '已完成' : '未完成'} />
            </div>
          </div>
        )}

        {runtime?.lastError ? (
          <p className="mt-3 rounded-[10px] border border-danger/25 bg-danger/8 px-3 py-2 text-[11.5px] text-danger">
            {runtime.lastError}
          </p>
        ) : null}
      </Panel>

      <Panel className="p-5">
        <SectionTitle
          icon="sliders"
          title="Kernel 设置"
          hint={dirty > 0 ? `${dirty} 项未应用` : '由 Kernel 的 Runtime Control Plane 下发'}
          actions={
            <GlassActionButton
              size="sm"
              pendingLabel="应用中…"
              successLabel="已应用"
              resetAfter={1800}
              onAction={apply}
              onActionError={(error) => notifyError(error, '应用失败')}
            >
              应用
            </GlassActionButton>
          }
        />
        {panel.loading ? <Skeleton className="h-24 w-full" /> : <SettingsForm panel={panel.data} values={values} onChange={(key, value) => setValues((prev) => ({ ...prev, [key]: value }))} onAction={(action, key) => void onAction(action, key)} />}
      </Panel>

      <div className="grid grid-cols-2 gap-3">
        <Panel className="p-5">
          <SectionTitle icon="play" title="可用操作" hint="由 Kernel 声明，经 Core 转发执行" />
          {operations.loading ? (
            <Skeleton className="h-16 w-full" />
          ) : (operations.data ?? []).length === 0 ? (
            <p className="text-[12px] text-muted-foreground">该 Kernel 未声明运行时操作。</p>
          ) : (
            <GlassButtonGroup orientation="vertical" size="sm" material="clear" className="w-full">
              {(operations.data ?? []).map((operation, index) => (
                <span key={operation.id} className="contents">
                  {index > 0 ? <GlassButtonGroupSeparator /> : null}
                  <GlassButtonGroupItem className="justify-start px-3" onClick={() => void invoke(operation)}>
                    <span className="mr-2 text-[12.5px]">{operation.name}</span>
                    <span className="truncate text-[10.5px] text-muted-foreground">{operation.description}</span>
                  </GlassButtonGroupItem>
                </span>
              ))}
            </GlassButtonGroup>
          )}
        </Panel>

        <Panel className="p-5">
          <SectionTitle icon="terminal" title="运行时状态" hint="原始 JSON" actions={<GlassButton size="sm" onClick={state.reload} icon={<Icon name="refresh" size={13} />} />} />
          <pre className="max-h-[160px] overflow-auto rounded-[10px] border border-border bg-black/3 p-2.5 font-mono text-[11px] leading-relaxed dark:bg-black/30">
            {pretty(JSON.stringify(state.data ?? {}))}
          </pre>
        </Panel>
      </div>
    </div>
  )
}

function MiniFact({ label, value }: { label: string; value: string }) {
  return (
    <div className="rounded-[10px] border border-border px-3 py-2">
      <p className="text-[10.5px] uppercase tracking-[0.06em] text-faint">{label}</p>
      <p className="mt-0.5 truncate text-[12.5px] font-medium">{value}</p>
    </div>
  )
}

function runtimeText(runtime: string) {
  const value = runtime.toLowerCase()
  if (value === 'python') return 'Python'
  if (value === 'lua') return 'Lua'
  return runtime || '未知运行时'
}

function statusText(status?: string) {
  switch (status) {
    case 'running':
      return '运行中'
    case 'starting':
      return '启动中'
    case 'error':
      return '异常'
    default:
      return '已停止'
  }
}

function sourceText(source: string) {
  switch (source.toLowerCase()) {
    case 'embedded':
      return '内置运行时'
    case 'system':
      return '系统安装'
    case 'config':
      return '手动选择'
    default:
      return '—'
  }
}

export function pretty(json: string) {
  try {
    return JSON.stringify(JSON.parse(json), null, 2)
  } catch {
    return json
  }
}
