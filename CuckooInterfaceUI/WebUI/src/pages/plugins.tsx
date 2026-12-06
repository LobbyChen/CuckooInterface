import { useMemo, useState } from 'react'

import { GlassActionButton, GlassButton, GlassTabs } from '@/components/liquid-glass'
import { GlassDialog, GlassDialogClose, GlassDialogContent, GlassDialogDescription, GlassDialogFooter, GlassDialogTitle } from '@/components/liquid-glass/glass-dialog'
import { GlassDropdownMenu, GlassDropdownMenuContent, GlassDropdownMenuItem, GlassDropdownMenuSeparator, GlassDropdownMenuTrigger } from '@/components/liquid-glass/glass-dropdown-menu'
import { GlassInput } from '@/components/liquid-glass/glass-input'
import { Switch } from '@/components/liquid-glass/controls/Switch'
import { hostDialog, rpc } from '@/bridge'
import { useApp } from '@/state'
import { Icon } from '@/ui/icons'
import { Empty, KindTag, PageHeader, Panel, Skeleton, cn } from '@/ui/kit'
import { notify, notifyError } from '@/ui/notify'
import { setPendingPlugin } from '@/ui/selection'
import { useAsync } from '@/ui/useAsync'
import type { PluginInfo } from '@/types'

type Filter = 'all' | 'kernel' | 'base' | 'active'

const FILTERS = [
  { value: 'all' as const, label: '全部' },
  { value: 'kernel' as const, label: '内核' },
  { value: 'base' as const, label: '基础' },
  { value: 'active' as const, label: '应用' },
]

export default function PluginsPage() {
  const { navigate } = useApp()
  const plugins = useAsync<PluginInfo[]>(() => rpc('getPlugins'), [])
  const [filter, setFilter] = useState<Filter>('all')
  const [query, setQuery] = useState('')
  const [pendingRemove, setPendingRemove] = useState<PluginInfo | null>(null)

  const list = plugins.data ?? []

  const visible = useMemo(() => {
    const keyword = query.trim().toLowerCase()
    return list.filter((plugin) => {
      if (filter !== 'all' && plugin.type !== filter) return false
      if (!keyword) return true
      return (
        plugin.name.toLowerCase().includes(keyword) ||
        plugin.id.toLowerCase().includes(keyword) ||
        plugin.description.toLowerCase().includes(keyword)
      )
    })
  }, [list, filter, query])

  const toggle = async (plugin: PluginInfo, next: boolean) => {
    plugins.setData(list.map((item) => (item.id === plugin.id ? { ...item, isEnabled: next, isLoaded: next } : item)))
    try {
      await rpc('togglePlugin', { id: plugin.id, enabled: next })
    } catch (error) {
      plugins.setData(list)
      notifyError(error, '切换插件状态失败')
    }
  }

  const remove = async () => {
    if (!pendingRemove) return
    const target = pendingRemove
    setPendingRemove(null)
    try {
      await rpc('removePlugin', { id: target.id })
      plugins.setData(list.filter((item) => item.id !== target.id))
      notify('success', `${target.name} 已删除`)
    } catch (error) {
      notifyError(error, '删除插件失败')
    }
  }

  const install = async () => {
    try {
      const path = await hostDialog.browseFile({ filter: '插件压缩包|*.zip', title: '选择插件包' })
      if (!path) return
      await rpc('installPlugin', { path })
      notify('success', '插件已安装', path)
      plugins.reload()
    } catch (error) {
      notifyError(error, '安装插件失败')
    }
  }

  return (
    <div>
      <PageHeader
        title="插件管理"
        description="管理内核、基础与应用插件。内核由系统统一维护，不支持单独启停。"
        actions={
          <>
            <GlassButton size="sm" onClick={plugins.reload} icon={<Icon name="refresh" size={14} />}>
              刷新
            </GlassButton>
            <GlassActionButton
              size="sm"
              icon={<Icon name="download" size={14} />}
              pendingLabel="安装中…"
              successLabel="已安装"
              resetAfter={2200}
              onAction={install}
              onActionError={(error) => notifyError(error, '安装插件失败')}
            >
              安装插件
            </GlassActionButton>
          </>
        }
      />

      <div className="mb-3 flex items-center justify-between gap-3">
        <GlassTabs options={FILTERS} value={filter} onValueChange={(next) => setFilter(next as Filter)} size="lg" aria-label="按类型筛选" />
        <div className="flex items-center gap-2">
          <GlassInput
            size="sm"
            className="w-[260px]"
            placeholder="搜索插件名称或 ID…"
            clearLabel="清空搜索"
            start={<Icon name="search" size={14} />}
            value={query}
            onChange={(event) => setQuery(event.target.value)}
          />
          <span className="whitespace-nowrap text-[11.5px] text-muted-foreground">
            {visible.length} / {list.length}
          </span>
        </div>
      </div>

      {plugins.loading ? (
        <div className="grid grid-cols-2 gap-3">
          {[0, 1, 2, 3].map((index) => (
            <Panel key={index} className="p-4">
              <Skeleton className="h-9 w-32" />
              <Skeleton className="mt-3 h-3 w-full" />
              <Skeleton className="mt-2 h-3 w-2/3" />
            </Panel>
          ))}
        </div>
      ) : visible.length === 0 ? (
        <Panel className="p-0">
          <Empty
            icon="plugin"
            title={query ? '没有匹配的插件' : '暂无插件'}
            description={query ? '换个关键词，或切换类型筛选。' : '把插件压缩包放入 user\\Base 或 user\\Active，或点击右上角安装插件。'}
            action={
              <GlassButton size="sm" onClick={install} icon={<Icon name="plus" size={14} />}>
                安装插件
              </GlassButton>
            }
          />
        </Panel>
      ) : (
        <div className="grid grid-cols-2 gap-3">
          {visible.map((plugin) => (
            <Panel key={plugin.id} className={cn('group p-4', !plugin.isEnabled && 'opacity-75 saturate-50')}>
              <div className="flex items-start gap-3">
                <span
                  className={cn(
                    'flex size-9 shrink-0 items-center justify-center rounded-[11px] border border-border',
                    plugin.type === 'kernel'
                      ? 'bg-[#8b7cf6]/10 text-[#8b7cf6]'
                      : plugin.type === 'active'
                        ? 'bg-[#39c6a0]/10 text-[#39c6a0]'
                        : 'bg-[#3ea8ff]/10 text-[#3ea8ff]',
                  )}
                >
                  <Icon name={plugin.type === 'kernel' ? 'layers' : plugin.type === 'active' ? 'play' : 'plugin'} size={16} />
                </span>

                <div className="min-w-0 flex-1">
                  <div className="flex items-center gap-2">
                    <span className="truncate text-[14px] font-semibold">{plugin.name}</span>
                    <span className="rounded-full border border-border px-1.5 py-[1px] font-mono text-[10px] leading-[14px] text-muted-foreground">
                      {plugin.version}
                    </span>
                  </div>
                  <p className="mt-0.5 truncate font-mono text-[11px] text-muted-foreground">{plugin.id}</p>
                </div>

                <div className="flex shrink-0 items-center gap-1">
                  <Switch label=""
                    size="sm"
                    checked={plugin.isEnabled}
                    onChange={(next) => void toggle(plugin, next)}
                    disabled={plugin.type === 'kernel'}
                  />
                  <GlassDropdownMenu>
                    <GlassDropdownMenuTrigger asChild>
                      <GlassButton size="sm" className="size-8 px-0" aria-label="更多操作">
                        <Icon name="more" size={16} />
                      </GlassButton>
                    </GlassDropdownMenuTrigger>
                    <GlassDropdownMenuContent className="min-w-[168px]" align="end">
                      <GlassDropdownMenuItem
                        disabled={plugin.type !== 'kernel' && !plugin.hasConfigPage}
                        onSelect={() => {
                          setPendingPlugin(plugin.id)
                          navigate('config')
                        }}
                      >
                        <span className="flex items-center gap-2">
                          <Icon name="sliders" size={14} />
                          打开配置
                        </span>
                      </GlassDropdownMenuItem>
                      <GlassDropdownMenuItem
                        onSelect={() => {
                          void rpc('loadPlugin', { id: plugin.id, type: plugin.type })
                            .then(() => {
                              notify('success', `${plugin.name} 已加载`)
                              plugins.reload()
                            })
                            .catch((error) => notifyError(error, '加载插件失败'))
                        }}
                      >
                        <span className="flex items-center gap-2">
                          <Icon name="refresh" size={14} />
                          重新加载
                        </span>
                      </GlassDropdownMenuItem>
                      <GlassDropdownMenuSeparator />
                      <GlassDropdownMenuItem
                        destructive
                        disabled={plugin.type === 'kernel'}
                        onSelect={() => setPendingRemove(plugin)}
                      >
                        <span className="flex items-center gap-2">
                          <Icon name="trash" size={14} />
                          删除插件
                        </span>
                      </GlassDropdownMenuItem>
                    </GlassDropdownMenuContent>
                  </GlassDropdownMenu>
                </div>
              </div>

              <p className="mt-3 line-clamp-2 text-[12.5px] leading-relaxed text-muted-foreground">
                {plugin.description || '该插件没有提供描述。'}
              </p>

              <div className="mt-3 flex flex-wrap items-center gap-1.5">
                <KindTag kind={plugin.type} />
                {plugin.runtimeType ? (
                  <span className="rounded-full border border-border px-2 py-[3px] text-[11px] leading-none text-foreground/70">
                    {plugin.runtimeType === 'python' ? 'Python' : plugin.runtimeType === 'lua' ? 'Lua' : plugin.runtimeType}
                  </span>
                ) : null}
                {plugin.providedEvents.slice(0, 2).map((event) => (
                  <span
                    key={event}
                    className="max-w-[180px] truncate rounded-full bg-black/4 px-2 py-[3px] font-mono text-[10.5px] leading-none text-muted-foreground dark:bg-white/6"
                  >
                    ↑ {event}
                  </span>
                ))}
                {plugin.listeners.slice(0, 1).map((event) => (
                  <span
                    key={event}
                    className="max-w-[180px] truncate rounded-full bg-black/4 px-2 py-[3px] font-mono text-[10.5px] leading-none text-muted-foreground dark:bg-white/6"
                  >
                    ↓ {event}
                  </span>
                ))}
              </div>

              <div className="mt-3 flex items-center justify-between border-t border-border pt-2.5">
                <span className="flex items-center gap-1.5 text-[11.5px] text-muted-foreground">
                  <span
                    className={cn('size-1.5 rounded-full', !plugin.isEnabled ? 'bg-faint' : plugin.isLoaded ? 'bg-ok' : 'bg-danger')}
                  />
                  {!plugin.isEnabled ? '已禁用' : plugin.isLoaded ? '运行中' : '加载失败'}
                </span>
                <span className="text-[11px] text-muted-foreground">{plugin.author || '未知作者'}</span>
              </div>
            </Panel>
          ))}
        </div>
      )}

      <GlassDialog alert open={pendingRemove !== null} onOpenChange={(open: boolean) => !open && setPendingRemove(null)}>
        <GlassDialogContent>
          <GlassDialogTitle>删除插件</GlassDialogTitle>
          <GlassDialogDescription>
            将把 {pendingRemove?.name}（{pendingRemove?.id}）从插件目录移除，配置与运行时状态一并清理。该操作不可撤销。
          </GlassDialogDescription>
          <GlassDialogFooter>
            <GlassDialogClose onClick={() => setPendingRemove(null)}>取消</GlassDialogClose>
            <GlassDialogClose variant="destructive" onClick={remove}>
              删除
            </GlassDialogClose>
          </GlassDialogFooter>
        </GlassDialogContent>
      </GlassDialog>
    </div>
  )
}
