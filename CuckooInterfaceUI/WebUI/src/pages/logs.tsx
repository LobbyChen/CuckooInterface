import { useMemo, useState } from 'react'

import { GlassButton, GlassButtonGroup, GlassButtonGroupItem, GlassButtonGroupSeparator, GlassTabs } from '@/components/liquid-glass'
import { GlassDialog, GlassDialogClose, GlassDialogContent, GlassDialogDescription, GlassDialogFooter, GlassDialogTitle } from '@/components/liquid-glass/glass-dialog'
import { GlassInput } from '@/components/liquid-glass/glass-input'
import { rpc } from '@/bridge'
import { Icon } from '@/ui/icons'
import { Empty, LevelTag, PageHeader, Panel, Skeleton, cn, fullTime } from '@/ui/kit'
import { notify, notifyError } from '@/ui/notify'
import { useAsync } from '@/ui/useAsync'
import type { LogEntry, LogLevel } from '@/types'

type LevelFilter = 'all' | LogLevel

const LEVELS = [
  { value: 'all' as const, label: '全部' },
  { value: 'debug' as const, label: 'DEBUG' },
  { value: 'info' as const, label: 'INFO' },
  { value: 'warn' as const, label: 'WARN' },
  { value: 'error' as const, label: 'ERROR' },
]

const PAGE_SIZE = 18

export default function LogsPage() {
  const logs = useAsync<LogEntry[]>(() => rpc('getLogs'), [])
  const [level, setLevel] = useState<LevelFilter>('all')
  const [query, setQuery] = useState('')
  const [page, setPage] = useState(0)
  const [clearing, setClearing] = useState(false)

  const filtered = useMemo(() => {
    const keyword = query.trim().toLowerCase()
    return (logs.data ?? []).filter((entry) => {
      if (level !== 'all' && entry.level !== level) return false
      if (!keyword) return true
      return entry.message.toLowerCase().includes(keyword) || entry.logger.toLowerCase().includes(keyword)
    })
  }, [logs.data, level, query])

  const pageCount = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE))
  const rows = filtered.slice(page * PAGE_SIZE, page * PAGE_SIZE + PAGE_SIZE)

  const clear = async () => {
    try {
      await rpc('clearLogs')
      setClearing(false)
      logs.reload()
      notify('success', '日志已清空')
    } catch (error) {
      notifyError(error, '清空日志失败')
    }
  }

  return (
    <div>
      <PageHeader
        title="日志"
        description="Core 运行日志，按级别过滤后可追踪插件与运行时异常。"
        actions={
          <>
            <GlassButton size="sm" onClick={logs.reload} icon={<Icon name="refresh" size={14} />}>
              刷新
            </GlassButton>
            <GlassButton size="sm" onClick={() => setClearing(true)} icon={<Icon name="trash" size={14} />}>
              清空
            </GlassButton>
          </>
        }
      />

      <div className="mb-3 flex items-center justify-between gap-3">
        <GlassTabs size="lg" aria-label="日志级别" options={LEVELS} value={level} onValueChange={(next) => setLevel(next as LevelFilter)} />
        <div className="flex items-center gap-2">
          <GlassInput
            size="sm"
            className="w-[280px]"
            placeholder="搜索消息或来源…"
            clearLabel="清空搜索"
            start={<Icon name="search" size={14} />}
            value={query}
            onChange={(event) => {
              setQuery(event.target.value)
              setPage(0)
            }}
          />
          <span className="whitespace-nowrap text-[11.5px] text-muted-foreground">{filtered.length} 条</span>
        </div>
      </div>

      <Panel className="overflow-hidden p-0">
        {logs.loading ? (
          <div className="space-y-1 p-3">
            {[0, 1, 2, 3, 4, 5].map((index) => (
              <Skeleton key={index} className="h-8 w-full" />
            ))}
          </div>
        ) : rows.length === 0 ? (
          <Empty
            icon="logs"
            title="暂无日志"
            description={query || level !== 'all' ? '当前筛选条件下没有日志，试试清除筛选。' : 'Core 当前没有可显示的日志。'}
          />
        ) : (
          <>
            <div className="flex items-center gap-3 border-b border-border px-4 py-2 text-[10.5px] uppercase tracking-[0.06em] text-faint">
              <span className="w-[150px] shrink-0">时间</span>
              <span className="w-[62px] shrink-0">级别</span>
              <span className="w-[110px] shrink-0">来源</span>
              <span className="flex-1">消息</span>
            </div>

            <div className="font-mono">
              {rows.map((entry, index) => (
                <div
                  key={`${entry.timestamp}-${index}`}
                  className={cn(
                    'flex items-start gap-3 px-4 py-1.5 transition-colors hover:bg-black/3 dark:hover:bg-white/4',
                    entry.level === 'error' && 'bg-danger/4',
                  )}
                >
                  <span className="w-[150px] shrink-0 text-[11px] tabular-nums text-muted-foreground">{fullTime(entry.timestamp)}</span>
                  <span className="w-[62px] shrink-0">
                    <LevelTag level={entry.level} kind="log" />
                  </span>
                  <span className="w-[110px] shrink-0 truncate text-[11px] text-muted-foreground">{entry.logger}</span>
                  <span className="min-w-0 flex-1 whitespace-pre-wrap break-words text-[11.5px] leading-relaxed">{entry.message}</span>
                </div>
              ))}
            </div>

            <div className="flex items-center justify-between border-t border-border px-4 py-2.5">
              <span className="text-[11.5px] text-muted-foreground">
                第 {page + 1} / {pageCount} 页 · 共 {filtered.length} 条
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

      <GlassDialog alert open={clearing} onOpenChange={setClearing}>
        <GlassDialogContent>
          <GlassDialogTitle>清空日志</GlassDialogTitle>
          <GlassDialogDescription>将删除 Core 当前缓存的全部日志记录，磁盘上的历史文件不受影响。该操作不可撤销。</GlassDialogDescription>
          <GlassDialogFooter>
            <GlassDialogClose onClick={() => setClearing(false)}>取消</GlassDialogClose>
            <GlassDialogClose variant="destructive" onClick={() => void clear()}>
              清空
            </GlassDialogClose>
          </GlassDialogFooter>
        </GlassDialogContent>
      </GlassDialog>
    </div>
  )
}
