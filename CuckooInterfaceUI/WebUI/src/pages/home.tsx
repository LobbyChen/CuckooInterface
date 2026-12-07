import { useMemo } from 'react'

import { GlassActionButton, GlassButton, GlassButtonGroup, GlassButtonGroupItem, GlassButtonGroupSeparator } from '@/components/liquid-glass'
import { Switch } from '@/components/liquid-glass/controls/Switch'
import { rpc } from '@/bridge'
import { useApp } from '@/state'
import { Icon } from '@/ui/icons'
import {
  Empty,
  KindTag,
  KV,
  PageHeader,
  Panel,
  SectionTitle,
  Skeleton,
  Stat,
  StatusDot,
  cn,
  relativeTime,
} from '@/ui/kit'
import { notify, notifyError } from '@/ui/notify'
import { useAsync } from '@/ui/useAsync'
import type { EventRecord, PluginInfo, SystemOverview } from '@/types'

export default function HomePage() {
  const { connection, refreshConnection, navigate } = useApp()
  const overview = useAsync<SystemOverview>(() => rpc('getOverview'), [])
  const plugins = useAsync<PluginInfo[]>(() => rpc('getPlugins'), [])
  const events = useAsync<EventRecord[]>(() => rpc('getRecentEvents'), [])

  const list = plugins.data ?? []
  const enabled = useMemo(() => list.filter((p) => p.isEnabled), [list])
  const running = useMemo(() => list.filter((p) => p.isEnabled && p.isLoaded), [list])

  const refreshAll = async () => {
    overview.reload()
    plugins.reload()
    events.reload()
    refreshConnection()
  }

  const toggle = async (plugin: PluginInfo, next: boolean) => {
    plugins.setData(list.map((p) => (p.id === plugin.id ? { ...p, isEnabled: next, isLoaded: next } : p)))
    try {
      await rpc('togglePlugin', { id: plugin.id, enabled: next })
      notify('success', next ? `${plugin.name} 已启用` : `${plugin.name} 已禁用`)
      // 顶部统计卡来自 getOverview，与列表是两份数据，切换后必须一起刷新。
      overview.reload()
    } catch (error) {
      plugins.setData(list)
      notifyError(error, '切换插件状态失败')
    }
  }

  const runCore = (action: 'startCore' | 'restartCore' | 'stopCore') => async () => {
    await rpc(action)
    notify('success', action === 'startCore' ? '已请求启动 Core' : action === 'stopCore' ? '已请求停止 Core' : '已请求重启 Core')
    void refreshConnection()
  }

  const stats = overview.data

  return (
    <div>
      <PageHeader
        title="概览"
        description="查看插件、内核与事件总线的实时状态。"
        actions={
          <>
            {!connection.core ? (
              <GlassButton size="sm" onClick={refreshConnection} icon={<Icon name="wifi" size={14} />}>
                重连
              </GlassButton>
            ) : null}
            <GlassActionButton
              size="sm"
              icon={<Icon name="refresh" size={14} />}
              pendingLabel="读取中…"
              successLabel="已刷新"
              resetAfter={1800}
              onAction={refreshAll}
              onActionError={(error) => notifyError(error, '刷新失败')}
            >
              刷新
            </GlassActionButton>
          </>
        }
      />

      {!connection.core && !connection.daemon ? (
        <Panel className="mb-4 border border-danger/25 bg-danger/6 p-4">
          <div className="flex items-center gap-3">
            <span className="flex size-8 items-center justify-center rounded-[10px] bg-danger/12 text-danger">
              <Icon name="wifiOff" size={16} />
            </span>
            <div className="min-w-0 flex-1">
              <p className="text-[13px] font-medium">后端未连接</p>
              <p className="text-[12px] text-muted-foreground">
                Core 与 Daemon 的命名管道均不可达，页面处于只读状态。请确认 bin\CuckooInterface.exe 正在运行。
              </p>
            </div>
            <GlassButton size="sm" onClick={refreshConnection}>
              重试
            </GlassButton>
          </div>
        </Panel>
      ) : null}

      {/* 统计卡按可用宽度自动排布：宽屏 4 列、窄窗 3/2 列，不再固定列数导致溢出。 */}
      <div className="grid gap-3 [grid-template-columns:repeat(auto-fit,minmax(170px,1fr))]">
        {overview.loading || !stats ? (
          [0, 1, 2, 3].map((index) => (
            <Panel key={index} className="min-w-0 p-4">
              <Skeleton className="h-3 w-16" />
              <Skeleton className="mt-3 h-7 w-10" />
              <Skeleton className="mt-3 h-2.5 w-24" />
            </Panel>
          ))
        ) : (
          <>
            <Stat
              label="插件"
              icon="plugin"
              value={stats.activePlugins}
              unit={`/ ${stats.totalPlugins}`}
              hint={`${stats.totalPlugins - stats.activePlugins} 个未启用`}
            />
            <Stat
              label="内核"
              icon="layers"
              value={stats.activeKernels}
              unit={`/ ${stats.totalKernels}`}
              hint="PythonKernel · LuaKernel"
            />
            <Stat label="今日事件" icon="pulse" value={stats.eventCountToday} hint={`最近：${events.data?.[0]?.eventName ?? '—'}`} />
            <Stat
              label="今日错误"
              icon="alert"
              value={stats.errorCountToday}
              tone={stats.errorCountToday > 0 ? 'danger' : 'ok'}
              hint={stats.errorCountToday > 0 ? '需在日志中确认' : '没有异常'}
            />
          </>
        )}
      </div>

      {/* 主区：窄窗口单列堆叠，宽窗口左右分栏。 */}
      <div className="mt-3 grid gap-3 lg:grid-cols-[minmax(0,1.55fr)_minmax(0,1fr)]">
        <Panel className="min-w-0 p-5">
          <SectionTitle
            icon="plugin"
            title="我的插件"
            hint={`${running.length} 个运行中 · ${list.length} 个已安装`}
            actions={
              <GlassButton size="sm" onClick={() => navigate('plugins')}>
                管理全部
              </GlassButton>
            }
          />

          {plugins.loading ? (
            <div className="space-y-2">
              {[0, 1, 2].map((index) => (
                <Skeleton key={index} className="h-[52px] w-full" />
              ))}
            </div>
          ) : list.length === 0 ? (
            <Empty title="暂无插件" description="把插件压缩包放入 user\Base 或 user\Active 后重启 Core。" />
          ) : (
            <div className="flex flex-col gap-1.5">
              {list.slice(0, 4).map((plugin) => (
                <div
                  key={plugin.id}
                  className="flex items-center gap-3 rounded-[12px] px-2.5 py-2 transition-colors hover:bg-black/3 dark:hover:bg-white/4"
                >
                  <span
                    className={cn(
                      'flex size-8 shrink-0 items-center justify-center rounded-[10px] border border-border',
                      plugin.type === 'kernel' ? 'bg-[#8b7cf6]/10 text-[#8b7cf6]' : plugin.type === 'active' ? 'bg-[#39c6a0]/10 text-[#39c6a0]' : 'bg-[#3ea8ff]/10 text-[#3ea8ff]',
                    )}
                  >
                    <Icon name={plugin.type === 'kernel' ? 'layers' : plugin.type === 'active' ? 'play' : 'plugin'} size={15} />
                  </span>
                  <div className="min-w-0 flex-1">
                    <div className="flex items-center gap-2">
                      <span className="truncate text-[13px] font-medium">{plugin.name}</span>
                      <KindTag kind={plugin.type} />
                    </div>
                    {/* 介绍自动换行，最多两行，保证紧凑列表里也能读到完整语义。 */}
                    <p className="mt-0.5 line-clamp-2 break-words text-[11.5px] leading-snug text-muted-foreground">
                      {plugin.description || plugin.id}
                    </p>
                  </div>
                  <span className="flex items-center gap-1.5 text-[11.5px] text-muted-foreground">
                    <StatusDot tone={!plugin.isEnabled ? 'idle' : plugin.isLoaded ? 'ok' : 'danger'} />
                    {!plugin.isEnabled ? '已禁用' : plugin.isLoaded ? '运行中' : '加载失败'}
                  </span>
                  <div className="w-[46px] shrink-0">
                    <Switch label=""
                      size="sm"
                      checked={plugin.isEnabled}
                      onChange={(next) => void toggle(plugin, next)}
                      disabled={plugin.type === 'kernel'}
                    />
                  </div>
                </div>
              ))}
            </div>
          )}
        </Panel>

        <div className="flex flex-col gap-3">
          <Panel className="p-5">
            <SectionTitle icon="cpu" title="系统负载" hint={stats ? `运行时长 ${stats.uptime}` : '读取中…'} />
            <div className="space-y-3.5">
              <Meter
                label="CPU"
                value={stats ? Math.min(100, stats.cpuUsage) : 0}
                text={stats ? `${stats.cpuUsage.toFixed(1)}%` : '—'}
                color="var(--brand)"
              />
              <Meter
                label="内存"
                value={stats ? Math.min(100, (stats.memoryUsageMB / 1024) * 100) : 0}
                text={stats ? `${stats.memoryUsageMB.toFixed(0)} MB` : '—'}
                color="#8b7cf6"
              />
            </div>
            <div className="mt-4 border-t border-border pt-2">
              <KV label="Core 管道" value={<span className="font-mono text-[11px]">CuckooCoreInterfaceBridge</span>} />
              <KV label="Daemon 管道" value={<span className="font-mono text-[11px]">CuckooDaemonInterfaceBridge</span>} />
            </div>
          </Panel>

          <Panel className="p-5">
            <SectionTitle
              icon="pulse"
              title="最近事件"
              actions={
                <GlassButton size="sm" onClick={() => navigate('events')}>
                  全部
                </GlassButton>
              }
            />
            <div className="flex flex-col gap-2">
              {(events.data ?? []).slice(0, 3).map((event) => (
                <div key={`${event.eventName}-${event.timestamp}`} className="flex items-start gap-2">
                  <StatusDot tone={event.level === 'error' ? 'danger' : event.level === 'warning' ? 'warn' : 'ok'} />
                  <div className="min-w-0 flex-1">
                    <p className="truncate font-mono text-[11.5px]">{event.eventName}</p>
                    <p className="text-[10.5px] text-muted-foreground">{relativeTime(event.timestamp)}</p>
                  </div>
                </div>
              ))}
              {!events.loading && (events.data ?? []).length === 0 ? (
                <p className="text-[12px] text-muted-foreground">事件总线暂无记录。</p>
              ) : null}
            </div>
          </Panel>
        </div>
      </div>

      <Panel className="mt-3 p-4">
        <div className="flex items-center justify-between gap-4">
          <div className="min-w-0">
            <p className="text-[13px] font-medium">Core 控制</p>
            <p className="text-[11.5px] text-muted-foreground">通过 Daemon 启停 Core；界面会保持连接并自动恢复。</p>
          </div>
          <GlassButtonGroup size="sm" material="clear">
            <GlassButtonGroupItem reveal="启动" onClick={() => void runCore('startCore')()}>
              <Icon name="play" size={15} />
            </GlassButtonGroupItem>
            <GlassButtonGroupSeparator />
            <GlassButtonGroupItem reveal="重启" onClick={() => void runCore('restartCore')()}>
              <Icon name="restart" size={15} />
            </GlassButtonGroupItem>
            <GlassButtonGroupSeparator />
            <GlassButtonGroupItem reveal="停止" onClick={() => void runCore('stopCore')()}>
              <Icon name="stop" size={14} />
            </GlassButtonGroupItem>
          </GlassButtonGroup>
        </div>
      </Panel>
    </div>
  )
}

function Meter({ label, value, text, color }: { label: string; value: number; text: string; color: string }) {
  return (
    <div>
      <div className="mb-1.5 flex items-center justify-between text-[11.5px]">
        <span className="text-muted-foreground">{label}</span>
        <span className="font-mono tabular-nums">{text}</span>
      </div>
      <div className="h-1.5 w-full overflow-hidden rounded-full bg-black/7 dark:bg-white/10">
        <div
          className="h-full rounded-full transition-[width] duration-500"
          style={{ width: `${Math.max(2, value)}%`, background: color, transitionTimingFunction: 'var(--ease-out)' }}
        />
      </div>
    </div>
  )
}
