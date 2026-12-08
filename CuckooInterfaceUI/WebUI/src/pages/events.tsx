import { useMemo, useState } from 'react'

import { GlassButton, GlassButtonGroup, GlassButtonGroupItem, GlassButtonGroupSeparator, GlassTabs } from '@/components/liquid-glass'
import { GlassDialog, GlassDialogClose, GlassDialogContent, GlassDialogDescription, GlassDialogFooter, GlassDialogTitle } from '@/components/liquid-glass/glass-dialog'
import { GlassSelect } from '@/components/liquid-glass/glass-select'
import { rpc } from '@/bridge'
import { Icon } from '@/ui/icons'
import { Empty, LevelTag, PageHeader, Panel, Skeleton, clockTime, cn, fullTime, relativeTime } from '@/ui/kit'
import { notify, notifyError } from '@/ui/notify'
import { useAsync } from '@/ui/useAsync'
import type { EventOption, EventRecord, RegisteredEvent } from '@/types'

const PAGE_SIZE = 12

export default function EventsPage() {
  const events = useAsync<EventRecord[]>(() => rpc('getRecentEvents'), [])
  const registered = useAsync<RegisteredEvent[]>(() => rpc('getRegisteredEvents'), [])
  const options = useAsync<EventOption[]>(() => rpc('getEventOptions'), [])

  const [tab, setTab] = useState<'history' | 'registered'>('history')
  const [page, setPage] = useState(0)
  const [expanded, setExpanded] = useState<string | null>(null)
  const [publishing, setPublishing] = useState(false)
  const [pickedEvent, setPickedEvent] = useState<string | null>(null)
  const [payload, setPayload] = useState('{}')

  const list = events.data ?? []
  const pageCount = Math.max(1, Math.ceil(list.length / PAGE_SIZE))
  const current = useMemo(() => list.slice(page * PAGE_SIZE, page * PAGE_SIZE + PAGE_SIZE), [list, page])

  const openPublish = () => {
    const first = options.data?.[0]
    setPickedEvent(first?.name ?? null)
    setPayload(first?.defaultPayload ?? '{}')
    setPublishing(true)
  }

  const pickEvent = (name: string | null) => {
    setPickedEvent(name)
    const option = options.data?.find((item) => item.name === name)
    if (option) setPayload(option.defaultPayload)
  }

  const publish = async () => {
    if (!pickedEvent) {
      notify('warning', '请选择要发布的事件')
      return
    }
    try {
      JSON.parse(payload || '{}')
    } catch {
      notify('error', 'Payload 不是合法 JSON')
      return
    }
    try {
      await rpc('publishEvent', { name: pickedEvent, payload: payload || '{}' })
      notify('success', '事件已发布', pickedEvent)
      setPublishing(false)
      events.reload()
      registered.reload()
    } catch (error) {
      notifyError(error, '发布事件失败')
    }
  }

  return (
    <div>
      <PageHeader
        title="事件"
        description="查看历史事件，发布新事件或浏览已注册事件。"
        actions={
          <>
            <GlassButton size="sm" onClick={events.reload} icon={<Icon name="refresh" size={14} />}>
              刷新
            </GlassButton>
            <GlassButton size="sm" onClick={openPublish} icon={<Icon name="plus" size={14} />}>
              发布事件
            </GlassButton>
          </>
        }
      />

      <div className="mb-3 flex items-center gap-3">
        <GlassTabs
          size="lg"
          aria-label="事件视图"
          value={tab}
          onValueChange={(next) => setTab(next as 'history' | 'registered')}
          options={[
            { value: 'history', label: `历史事件 ${list.length ? `· ${list.length}` : ''}` },
            { value: 'registered', label: `已注册 · ${registered.data?.length ?? 0}` },
          ]}
        />
        <span className="text-[11.5px] text-muted-foreground">事件总线按时间倒序保留最近记录。</span>
      </div>

      {tab === 'history' ? (
        <Panel className="overflow-hidden p-0">
          {events.loading ? (
            <div className="space-y-1 p-3">
              {[0, 1, 2, 3, 4].map((index) => (
                <Skeleton key={index} className="h-11 w-full" />
              ))}
            </div>
          ) : current.length === 0 ? (
            <Empty icon="pulse" title="暂无事件" description="当前没有可显示的事件。Core 启动后会自动记录事件总线上的分发。" />
          ) : (
            <>
              <div className="flex items-center gap-3 border-b border-border px-4 py-2 text-[10.5px] uppercase tracking-[0.06em] text-faint">
                <span className="w-[68px] shrink-0">时间</span>
                <span className="w-[64px] shrink-0">级别</span>
                <span className="flex-1">事件</span>
                <span className="w-[92px] shrink-0 text-right">Payload</span>
              </div>

              {current.map((event) => {
                const id = `${event.eventName}-${event.timestamp}`
                const isOpen = expanded === id
                return (
                  <button
                    key={id}
                    type="button"
                    onClick={() => setExpanded(isOpen ? null : id)}
                    className={cn(
                      'flex w-full items-start gap-3 px-4 py-2.5 text-left transition-colors hover:bg-black/3 dark:hover:bg-white/4',
                      isOpen && 'bg-black/3 dark:bg-white/5',
                    )}
                  >
                    <span className="w-[68px] shrink-0 pt-0.5 font-mono text-[11.5px] tabular-nums text-muted-foreground">
                      {clockTime(event.timestamp)}
                    </span>
                    <span className="w-[64px] shrink-0 pt-0.5">
                      <LevelTag level={event.level} />
                    </span>
                    <span className="min-w-0 flex-1">
                      <span className="block truncate font-mono text-[12px]">{event.eventName}</span>
                      {isOpen ? (
                        <span className="mt-2 block whitespace-pre-wrap break-all rounded-[9px] border border-border bg-black/4 p-2.5 font-mono text-[11px] leading-relaxed dark:bg-black/30">
                          {prettyJson(event.payload)}
                        </span>
                      ) : (
                        <span className="mt-0.5 block truncate font-mono text-[10.5px] text-muted-foreground">{event.payload}</span>
                      )}
                    </span>
                    <span className="w-[92px] shrink-0 pt-0.5 text-right text-[10.5px] text-muted-foreground">
                      {relativeTime(event.timestamp)}
                    </span>
                  </button>
                )
              })}

              <div className="flex items-center justify-between border-t border-border px-4 py-2.5">
                <span className="text-[11.5px] text-muted-foreground">
                  第 {page + 1} / {pageCount} 页 · 共 {list.length} 条
                </span>
                <GlassButtonGroup size="sm" material="clear">
                  <GlassButtonGroupItem reveal="上一页" disabled={page === 0} onClick={() => setPage((n) => Math.max(0, n - 1))}>
                    <Icon name="chevronRight" size={14} className="rotate-180" />
                  </GlassButtonGroupItem>
                  <GlassButtonGroupSeparator />
                  <GlassButtonGroupItem reveal="下一页" disabled={page >= pageCount - 1} onClick={() => setPage((n) => Math.min(pageCount - 1, n + 1))}>
                    <Icon name="chevronRight" size={14} />
                  </GlassButtonGroupItem>
                </GlassButtonGroup>
              </div>
            </>
          )}
        </Panel>
      ) : (
        <Panel className="overflow-hidden p-0">
          {registered.loading ? (
            <div className="space-y-1 p-3">
              {[0, 1, 2].map((index) => (
                <Skeleton key={index} className="h-11 w-full" />
              ))}
            </div>
          ) : (registered.data ?? []).length === 0 ? (
            <Empty icon="pulse" title="暂无已注册事件" description="插件在 META-INF.json 中声明提供的或监听的事件后，会出现在这里。" />
          ) : (
            <>
              <div className="flex items-center gap-3 border-b border-border px-4 py-2 text-[10.5px] uppercase tracking-[0.06em] text-faint">
                <span className="flex-1">事件名</span>
                <span className="w-[180px] shrink-0">提供者</span>
                <span className="w-[80px] shrink-0 text-right">监听者</span>
              </div>
              {(registered.data ?? []).map((event) => (
                <div key={event.eventName} className="flex items-center gap-3 px-4 py-2.5">
                  <span className="min-w-0 flex-1 truncate font-mono text-[12px]">{event.eventName}</span>
                  <span className="w-[180px] shrink-0 truncate text-[12px] text-muted-foreground">{event.provider || '—'}</span>
                  <span className="w-[80px] shrink-0 text-right text-[12px] tabular-nums">
                    {event.listenerCount > 0 ? event.listenerCount : <span className="text-faint">0</span>}
                  </span>
                </div>
              ))}
            </>
          )}
        </Panel>
      )}

      <GlassDialog open={publishing} onOpenChange={setPublishing}>
        <GlassDialogContent className="w-[480px]">
          <GlassDialogTitle>发布事件</GlassDialogTitle>
          <GlassDialogDescription>事件会立即分发给所有监听者，用于调试插件联动。</GlassDialogDescription>

          <div className="mt-4 flex flex-col gap-3">
            <div>
              <label className="mb-1.5 block text-[11.5px] text-muted-foreground">事件名</label>
              {options.loading ? (
                <Skeleton className="h-10 w-full" />
              ) : (
                <GlassSelect
                  label="事件名"
                  className="w-full"
                  options={(options.data ?? []).map((option) => ({ value: option.name, label: option.name }))}
                  value={pickedEvent}
                  onValueChange={pickEvent}
                  placeholder="选择事件…"
                />
              )}
            </div>
            <div>
              <label className="mb-1.5 block text-[11.5px] text-muted-foreground">Payload（JSON）</label>
              <textarea
                value={payload}
                spellCheck={false}
                rows={5}
                onChange={(event) => setPayload(event.target.value)}
                className="w-full resize-y rounded-[11px] border border-border bg-white/45 px-3 py-2 font-mono text-[11.5px] leading-relaxed outline-none transition-colors focus:border-[color:var(--ring)] dark:bg-black/30"
              />
            </div>
          </div>

          <GlassDialogFooter>
            <GlassDialogClose onClick={() => setPublishing(false)}>取消</GlassDialogClose>
            <GlassDialogClose variant="solid" onClick={() => void publish()}>
              发布
            </GlassDialogClose>
          </GlassDialogFooter>
        </GlassDialogContent>
      </GlassDialog>
    </div>
  )
}

function prettyJson(text: string) {
  try {
    return JSON.stringify(JSON.parse(text), null, 2)
  } catch {
    return text
  }
}
