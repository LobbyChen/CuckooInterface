import { useCallback, useEffect, useMemo, useState } from 'react'

import { GlassCard, GlassBadge, GlassButton } from '@/components/liquid-glass'
import { GlassToaster } from '@/components/liquid-glass/glass-toast'
import { isDemo, onHostEvent, rpc, hostWindow } from './bridge'
import { AppContext, type ThemeMode } from './state'
import { Icon, type IconName } from './ui/icons'
import { cn } from './ui/kit'
import type { ConnectionState } from './types'

import HomePage from './pages/home'
import PluginsPage from './pages/plugins'
import ConfigPage from './pages/config'
import EventsPage from './pages/events'
import LogsPage from './pages/logs'
import SettingsPage from './pages/settings'
import AboutPage from './pages/about'

type PageId = 'home' | 'plugins' | 'config' | 'events' | 'logs' | 'settings' | 'about'

const NAV: { id: PageId; label: string; icon: IconName }[] = [
  { id: 'home', label: '概览', icon: 'home' },
  { id: 'plugins', label: '插件', icon: 'plugin' },
  { id: 'config', label: '配置', icon: 'sliders' },
  { id: 'events', label: '事件', icon: 'pulse' },
  { id: 'logs', label: '日志', icon: 'logs' },
]

const FOOTER_NAV: { id: PageId; label: string; icon: IconName }[] = [
  { id: 'settings', label: '设置', icon: 'settings' },
  { id: 'about', label: '关于', icon: 'info' },
]

const VALID_PAGES = new Set<string>(['home', 'plugins', 'config', 'events', 'logs', 'settings', 'about'])

function initialPage(): PageId {
  const value = new URLSearchParams(window.location.search).get('page')
  return value && VALID_PAGES.has(value) ? (value as PageId) : 'home'
}

const PAGES: Record<PageId, () => React.JSX.Element> = {
  home: HomePage,
  plugins: PluginsPage,
  config: ConfigPage,
  events: EventsPage,
  logs: LogsPage,
  settings: SettingsPage,
  about: AboutPage,
}

export default function App() {
  const [page, setPage] = useState<PageId>(initialPage)
  const [connection, setConnection] = useState<ConnectionState>({ core: false, daemon: false })
  const [checking, setChecking] = useState(true)

  const [theme, setTheme] = useState<ThemeMode>(() => {
    const stored = window.localStorage.getItem('cuckoo.theme')
    return stored === 'light' || stored === 'dark' || stored === 'system' ? stored : 'dark'
  })
  const [accent, setAccent] = useState(() => window.localStorage.getItem('cuckoo.accent') || '#3291FF')
  const [fontScale, setFontScale] = useState(() => Number(window.localStorage.getItem('cuckoo.scale') || 1))

  /* ── 外观：主题、强调色、字号缩放 ─────────────────────────────────── */
  useEffect(() => {
    const media = window.matchMedia('(prefers-color-scheme: dark)')
    const apply = () => {
      const resolved = theme === 'system' ? (media.matches ? 'dark' : 'light') : theme
      document.documentElement.dataset.theme = resolved
      const meta = document.querySelector('meta[name="theme-color"]')
      meta?.setAttribute('content', resolved === 'dark' ? '#07080a' : '#fbfbfc')
    }
    apply()
    media.addEventListener('change', apply)
    window.localStorage.setItem('cuckoo.theme', theme)
    return () => media.removeEventListener('change', apply)
  }, [theme])

  useEffect(() => {
    document.documentElement.style.setProperty('--brand', accent)
    document.documentElement.style.setProperty('--ring', accent)
    window.localStorage.setItem('cuckoo.accent', accent)
  }, [accent])

  useEffect(() => {
    document.documentElement.style.fontSize = `${Math.round(16 * fontScale * 100) / 100}px`
    window.localStorage.setItem('cuckoo.scale', String(fontScale))
  }, [fontScale])

  /* ── 连接状态 ───────────────────────────────────────────────────── */
  const refreshConnection = useCallback(async () => {
    setChecking(true)
    try {
      const status = await rpc<ConnectionState>('host.status')
      setConnection(status)
    } catch {
      setConnection({ core: false, daemon: false })
    } finally {
      setChecking(false)
    }
  }, [])

  useEffect(() => {
    void refreshConnection()
    const timer = window.setInterval(() => {
      void rpc<ConnectionState>('host.status')
        .then(setConnection)
        .catch(() => setConnection({ core: false, daemon: false }))
    }, 4000)

    const off = onHostEvent((event) => {
      if (event.type === 'connection') setConnection(event.data as ConnectionState)
    })
    return () => {
      window.clearInterval(timer)
      off()
    }
  }, [refreshConnection])

  // 从 Core 读取已保存的外观设置，覆盖本地默认值。
  useEffect(() => {
    let alive = true
    void rpc<Record<string, unknown>>('getAppearanceSettings')
      .then((appearance) => {
        if (!alive || !appearance) return
        const savedTheme = String(appearance.theme ?? '')
        if (savedTheme === 'light' || savedTheme === 'dark' || savedTheme === 'system') {
          if (!window.localStorage.getItem('cuckoo.theme')) setTheme(savedTheme)
        }
        const savedAccent = String(appearance.accentColor ?? '')
        if (/^#[0-9a-f]{6}$/i.test(savedAccent) && !window.localStorage.getItem('cuckoo.accent')) setAccent(savedAccent)
        const savedScale = Number(appearance.fontScale)
        if (Number.isFinite(savedScale) && savedScale >= 0.8 && savedScale <= 1.4) {
          if (!window.localStorage.getItem('cuckoo.scale')) setFontScale(savedScale)
        }
      })
      .catch(() => undefined)
    return () => {
      alive = false
    }
  }, [])

  useEffect(() => {
    hostWindow.setTheme(theme)
  }, [theme])

  const context = useMemo(
    () => ({
      demo: isDemo,
      connection,
      checking,
      refreshConnection,
      theme,
      setTheme,
      accent,
      setAccent,
      fontScale,
      setFontScale,
      navigate: (next: string) => setPage(next as PageId),
    }),
    [connection, checking, refreshConnection, theme, accent, fontScale],
  )

  const Page = PAGES[page]
  const coreOk = connection.core
  const daemonOk = connection.daemon

  return (
    <AppContext.Provider value={context}>
      <div className="relative flex h-full w-full flex-col overflow-hidden bg-background text-foreground">
        <Backdrop />

        {/* 自绘标题栏：整条为拖动区，按钮单独排除。 */}
        <header
          className="app-drag relative z-20 flex h-11 shrink-0 items-center gap-3 pl-3.5 pr-2"
          onPointerDown={(event) => {
            if (event.button !== 0) return
            if ((event.target as HTMLElement).closest('.app-no-drag')) return
            hostWindow.drag()
          }}
        >
          <div className="flex items-center gap-2">
            <img src="./icon.png" alt="" className="size-5 rounded-[5px]" draggable={false} />
            <span className="text-[12.5px] font-semibold tracking-[-0.005em]">CuckooInterface</span>
            <span className="rounded-full border border-border px-1.5 py-[1px] font-mono text-[10px] leading-[14px] text-muted-foreground">
              v1.0.0
            </span>
            {isDemo ? (
              <span className="rounded-full bg-warn/12 px-1.5 py-[1px] text-[10px] leading-[14px] text-warn">预览数据</span>
            ) : null}
          </div>

          <div className="app-no-drag absolute left-1/2 -translate-x-1/2">
            <GlassBadge dotColor={coreOk ? 'var(--ok)' : 'var(--danger)'}>
              {coreOk ? (daemonOk ? '服务正常' : 'Core 已连接') : checking ? '检查中' : '未连接'}
            </GlassBadge>
          </div>

          <div className="ml-auto flex items-center gap-1">
            <WindowButton icon="minimize" label="最小化" onClick={() => hostWindow.minimize()} />
            <WindowButton icon="maximize" label="最大化" onClick={() => hostWindow.toggleMaximize()} />
            <WindowButton icon="close" label="关闭" danger onClick={() => hostWindow.close()} />
          </div>
        </header>

        <div className="relative z-10 flex min-h-0 flex-1 gap-3 px-3 pb-3">
          <NavRail page={page} onNavigate={setPage} coreOk={coreOk} daemonOk={daemonOk} />

          <main className="page-scroll min-w-0 flex-1 overflow-y-auto overflow-x-hidden">
            <div key={page} className="page-enter mx-auto w-full max-w-[1120px] px-4 pt-1 pb-6">
              <Page />
            </div>
          </main>
        </div>

        <GlassToaster side="bottom" align="end" title="通知" labels={{ less: '收起', clear: '清空' }} />
      </div>
    </AppContext.Provider>
  )
}

/* ── 背景 ─────────────────────────────────────────────────────────────── */

function Backdrop() {
  return (
    <div aria-hidden className="pointer-events-none absolute inset-0 overflow-hidden">
      <div
        className="absolute inset-0"
        style={{
          background:
            'radial-gradient(120% 90% at 12% 0%, color-mix(in srgb, #4f7cff 16%, transparent) 0%, transparent 55%), radial-gradient(100% 80% at 88% 4%, color-mix(in srgb, #35d6a8 12%, transparent) 0%, transparent 52%), radial-gradient(90% 70% at 50% 100%, color-mix(in srgb, #8b7cf6 12%, transparent) 0%, transparent 60%)',
        }}
      />
      <div
        className="absolute rounded-full"
        style={{ width: 620, height: 620, left: '-10%', top: '-16%', background: '#3f6dff', opacity: 0.28, filter: 'blur(80px)' }}
      />
      <div
        className="absolute rounded-full"
        style={{ width: 520, height: 520, right: '-8%', top: '-6%', background: '#2fd3a5', opacity: 0.24, filter: 'blur(80px)' }}
      />
      <div
        className="absolute rounded-full"
        style={{ width: 700, height: 460, left: '28%', bottom: '-22%', background: '#8b6cf6', opacity: 0.2, filter: 'blur(90px)' }}
      />
      <div
        className="absolute rounded-full"
        style={{ width: 420, height: 420, left: '58%', top: '22%', background: '#f5a0c0', opacity: 0.12, filter: 'blur(70px)' }}
      />
      <div className="backdrop-grid" />
      <div
        className="absolute rounded-full"
        style={{ width: 9, height: 9, left: '12%', top: '30%', background: '#ffffff', opacity: 0.5, boxShadow: '0 0 18px 4px rgba(255,255,255,0.55)' }}
      />
      <div
        className="absolute rounded-full"
        style={{ width: 7, height: 7, left: '44%', top: '58%', background: '#7cc4ff', opacity: 0.6, boxShadow: '0 0 14px 3px rgba(124,196,255,0.6)' }}
      />
      <div
        className="absolute rounded-full"
        style={{ width: 6, height: 6, left: '78%', top: '24%', background: '#ffffff', opacity: 0.45, boxShadow: '0 0 12px 3px rgba(255,255,255,0.5)' }}
      />
      <div
        className="absolute rounded-full"
        style={{ width: 8, height: 8, left: '66%', top: '72%', background: '#ffc9e0', opacity: 0.5, boxShadow: '0 0 16px 4px rgba(255,201,224,0.5)' }}
      />
      <div className="grain" />
    </div>
  )
}

/* ── 标题栏 ───────────────────────────────────────────────────────────── */

function WindowButton({
  icon,
  label,
  onClick,
  danger = false,
}: {
  icon: IconName
  label: string
  onClick: () => void
  danger?: boolean
}) {
  return (
    <button
      type="button"
      aria-label={label}
      title={label}
      onClick={onClick}
      className={cn(
        'app-no-drag press flex size-8 items-center justify-center rounded-[7px] text-foreground/55 hover:bg-black/6 hover:text-foreground dark:hover:bg-white/10',
        danger && 'hover:bg-[#e5484d]/18 hover:text-[#ff6b6f] dark:hover:bg-[#e5484d]/25',
      )}
    >
      <Icon name={icon} size={14} strokeWidth={1.6} />
    </button>
  )
}

/* ── 侧边导航 ─────────────────────────────────────────────────────────── */

function NavRail({
  page,
  onNavigate,
  coreOk,
  daemonOk,
}: {
  page: PageId
  onNavigate: (page: PageId) => void
  coreOk: boolean
  daemonOk: boolean
}) {
  return (
    <aside className="flex w-[208px] shrink-0 flex-col">
      <GlassCard tint={0.46} blur={14} className="flex min-h-0 flex-1 flex-col rounded-[20px] p-2">
        <nav className="flex flex-col gap-1">
          {NAV.map((item) => (
            <NavItem key={item.id} item={item} active={page === item.id} onClick={() => onNavigate(item.id)} />
          ))}
        </nav>

        <div className="mt-auto flex flex-col gap-1 pt-3">
          <div className="mb-1 px-2.5 text-[10.5px] font-medium uppercase tracking-[0.08em] text-faint">系统</div>
          <StatusRow label="Core" ok={coreOk} />
          <StatusRow label="Daemon" ok={daemonOk} />
          <div className="mt-2 flex flex-col gap-1">
            {FOOTER_NAV.map((item) => (
              <NavItem key={item.id} item={item} active={page === item.id} onClick={() => onNavigate(item.id)} />
            ))}
          </div>
        </div>
      </GlassCard>
    </aside>
  )
}

function NavItem({
  item,
  active,
  onClick,
}: {
  item: { id: PageId; label: string; icon: IconName }
  active: boolean
  onClick: () => void
}) {
  return (
    <GlassButton
      material={active ? 'tinted' : 'clear'}
      size="sm"
      pull={false}
      onClick={onClick}
      aria-current={active ? 'page' : undefined}
      className={cn(
        'h-9 w-full justify-start gap-2.5 rounded-[11px] px-3 text-[13px] font-medium [&_svg]:size-[15px]',
        active
          ? 'bg-white/72 text-neutral-900 shadow-[0_1px_2px_rgba(0,0,0,0.06)] dark:bg-white/14 dark:text-white'
          : 'text-foreground/65 hover:text-foreground',
      )}
      icon={<Icon name={item.icon} size={15} />}
    >
      {item.label}
    </GlassButton>
  )
}

function StatusRow({ label, ok }: { label: string; ok: boolean }) {
  return (
    <div className="flex items-center justify-between rounded-[9px] px-2.5 py-1.5">
      <span className="flex items-center gap-2 text-[12px] text-muted-foreground">
        <span className={cn('size-1.5 rounded-full', ok ? 'bg-ok' : 'bg-danger')} />
        {label}
      </span>
      <span className={cn('text-[11px]', ok ? 'text-ok' : 'text-danger')}>{ok ? '在线' : '离线'}</span>
    </div>
  )
}
