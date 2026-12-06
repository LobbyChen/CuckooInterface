import { clsx, type ClassValue } from 'clsx'
import { twMerge } from 'tailwind-merge'
import type { ReactNode } from 'react'

import { GlassCard } from '@/components/liquid-glass'
import { Icon, type IconName } from './icons'
import type { EventLevel, LogLevel, PluginKind } from '@/types'

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

/* ── 页面骨架 ─────────────────────────────────────────────────────────── */

export function PageHeader({
  title,
  description,
  actions,
}: {
  title: string
  description?: string
  actions?: ReactNode
}) {
  return (
    <div className="mb-5 flex items-start justify-between gap-6">
      <div className="min-w-0">
        <h1 className="text-[22px] font-semibold leading-tight tracking-[-0.01em]">{title}</h1>
        {description ? <p className="mt-1 text-[13px] text-muted-foreground">{description}</p> : null}
      </div>
      {actions ? <div className="flex shrink-0 items-center gap-2">{actions}</div> : null}
    </div>
  )
}

export function Panel({
  children,
  className,
  live = false,
  ...rest
}: {
  children?: ReactNode
  className?: string
  live?: boolean
} & React.HTMLAttributes<HTMLDivElement>) {
  return (
    <GlassCard live={live} tint={0.44} blur={18} className={cn('glass-panel p-5', className)} {...rest}>
      {children}
    </GlassCard>
  )
}

export function SectionTitle({
  icon,
  title,
  hint,
  actions,
}: {
  icon?: IconName
  title: string
  hint?: ReactNode
  actions?: ReactNode
}) {
  return (
    <div className="mb-4 flex items-center justify-between gap-4">
      <div className="flex min-w-0 items-center gap-2.5">
        {icon ? (
          <span className="flex size-7 items-center justify-center rounded-[9px] bg-black/5 text-foreground/70 dark:bg-white/8">
            <Icon name={icon} size={15} />
          </span>
        ) : null}
        <div className="min-w-0">
          <h2 className="truncate text-[14px] font-semibold tracking-[-0.005em]">{title}</h2>
          {hint ? <p className="truncate text-[12px] text-muted-foreground">{hint}</p> : null}
        </div>
      </div>
      {actions ? <div className="flex shrink-0 items-center gap-2">{actions}</div> : null}
    </div>
  )
}

/* ── 展示元语 ─────────────────────────────────────────────────────────── */

export function Stat({
  label,
  value,
  unit,
  icon,
  hint,
  tone = 'default',
}: {
  label: string
  value: ReactNode
  unit?: string
  icon?: IconName
  hint?: ReactNode
  tone?: 'default' | 'ok' | 'warn' | 'danger'
}) {
  const toneClass =
    tone === 'ok' ? 'text-ok' : tone === 'warn' ? 'text-warn' : tone === 'danger' ? 'text-danger' : 'text-foreground'
  return (
    <Panel className="relative overflow-hidden p-4">
      <div className="flex items-center gap-2 text-[12px] text-muted-foreground">
        {icon ? <Icon name={icon} size={14} /> : null}
        <span className="truncate">{label}</span>
      </div>
      <div className="mt-2 flex items-baseline gap-1.5">
        <span className={cn('text-[26px] font-semibold leading-none tracking-[-0.02em] tabular-nums', toneClass)}>
          {value}
        </span>
        {unit ? <span className="text-[12px] text-muted-foreground">{unit}</span> : null}
      </div>
      {hint ? <div className="mt-2 text-[11.5px] leading-snug text-muted-foreground">{hint}</div> : null}
    </Panel>
  )
}

export function Empty({
  icon = 'layers',
  title,
  description,
  action,
}: {
  icon?: IconName
  title: string
  description?: string
  action?: ReactNode
}) {
  return (
    <div className="flex flex-col items-center justify-center px-6 py-12 text-center">
      <span className="mb-3 flex size-11 items-center justify-center rounded-[14px] bg-black/5 text-foreground/45 dark:bg-white/8">
        <Icon name={icon} size={20} />
      </span>
      <p className="text-[13.5px] font-medium">{title}</p>
      {description ? <p className="mt-1 max-w-[320px] text-[12px] leading-relaxed text-muted-foreground">{description}</p> : null}
      {action ? <div className="mt-4">{action}</div> : null}
    </div>
  )
}

const kindMeta: Record<PluginKind, { label: string; dot: string }> = {
  kernel: { label: '内核', dot: '#8b7cf6' },
  base: { label: '基础', dot: '#3ea8ff' },
  active: { label: '应用', dot: '#39c6a0' },
  unknown: { label: '未知', dot: '#8b8b95' },
}

export function KindTag({ kind }: { kind: PluginKind }) {
  const meta = kindMeta[kind] ?? kindMeta.unknown
  return (
    <span className="inline-flex items-center gap-1.5 rounded-full border border-black/8 px-2 py-[3px] text-[11px] leading-none text-foreground/70 dark:border-white/12">
      <span className="size-1.5 rounded-full" style={{ background: meta.dot }} />
      {meta.label}
    </span>
  )
}

export function StatusDot({ tone, pulse = false }: { tone: 'ok' | 'warn' | 'danger' | 'idle'; pulse?: boolean }) {
  const color = tone === 'ok' ? 'var(--ok)' : tone === 'warn' ? 'var(--warn)' : tone === 'danger' ? 'var(--danger)' : 'var(--faint)'
  return (
    <span className="relative inline-flex size-2 shrink-0">
      {pulse ? (
        <span className="absolute inset-0 animate-ping rounded-full opacity-40" style={{ background: color }} />
      ) : null}
      <span className="relative size-2 rounded-full" style={{ background: color }} />
    </span>
  )
}

export const levelTone: Record<EventLevel, { color: string; label: string }> = {
  normal: { color: 'var(--ok)', label: '正常' },
  warning: { color: 'var(--warn)', label: '警告' },
  error: { color: 'var(--danger)', label: '错误' },
}

export const logTone: Record<LogLevel, string> = {
  debug: 'var(--faint)',
  info: 'var(--ok)',
  warn: 'var(--warn)',
  error: 'var(--danger)',
}

export function LevelTag({ level, kind = 'event' }: { level: EventLevel | LogLevel; kind?: 'event' | 'log' }) {
  const color = kind === 'event' ? levelTone[level as EventLevel].color : logTone[level as LogLevel]
  const text = kind === 'event' ? levelTone[level as EventLevel].label : (level as string).toUpperCase()
  return (
    <span
      className="inline-flex items-center gap-1.5 rounded-full px-2 py-[3px] text-[10.5px] font-medium leading-none tracking-[0.02em]"
      style={{ background: `color-mix(in srgb, ${color} 14%, transparent)`, color }}
    >
      <span className="size-1.5 rounded-full" style={{ background: color }} />
      {text}
    </span>
  )
}

export function KV({ label, value, mono = false }: { label: string; value: ReactNode; mono?: boolean }) {
  return (
    <div className="flex items-start justify-between gap-4 py-1.5">
      <span className="shrink-0 text-[12px] text-muted-foreground">{label}</span>
      <span className={cn('min-w-0 break-all text-right text-[12px]', mono && 'font-mono text-[11.5px]')}>{value}</span>
    </div>
  )
}

export function Divider({ className }: { className?: string }) {
  return <div className={cn('h-px w-full bg-border', className)} />
}

export function Spinner({ size = 14 }: { size?: number }) {
  return (
    <span
      className="inline-block animate-spin rounded-full border-2 border-current border-t-transparent align-[-2px] opacity-60"
      style={{ width: size, height: size }}
    />
  )
}

export function Skeleton({ className }: { className?: string }) {
  return <div className={cn('animate-pulse rounded-md bg-black/6 dark:bg-white/8', className)} />
}

export function relativeTime(seconds: number) {
  const diff = Math.max(0, Date.now() / 1000 - seconds)
  if (diff < 60) return `${Math.round(diff)} 秒前`
  if (diff < 3600) return `${Math.round(diff / 60)} 分钟前`
  if (diff < 86400) return `${Math.round(diff / 3600)} 小时前`
  return `${Math.round(diff / 86400)} 天前`
}

export function clockTime(seconds: number) {
  return new Date(seconds * 1000).toLocaleTimeString('zh-CN', { hour12: false })
}

export function fullTime(seconds: number) {
  const d = new Date(seconds * 1000)
  const pad = (n: number, l = 2) => String(n).padStart(l, '0')
  return `${d.getFullYear()}-${pad(d.getMonth() + 1)}-${pad(d.getDate())} ${pad(d.getHours())}:${pad(d.getMinutes())}:${pad(d.getSeconds())}.${pad(d.getMilliseconds(), 3)}`
}
