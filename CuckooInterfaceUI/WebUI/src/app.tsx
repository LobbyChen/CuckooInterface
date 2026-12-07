import { useCallback, useEffect, useMemo, useRef, useState } from 'react'

import { GlassCard, GlassBadge, GlassButton } from '@/components/liquid-glass'
import { GlassDialog, GlassDialogClose, GlassDialogContent, GlassDialogDescription, GlassDialogFooter, GlassDialogTitle } from '@/components/liquid-glass/glass-dialog'
import { GlassToaster } from '@/components/liquid-glass/glass-toast'
import { hostInfo, isDemo, notifyBackendReady, onHostEvent, rpc, hostWindow } from './bridge'
import { AppContext, type ThemeMode } from './state'
import { Icon, type IconName } from './ui/icons'
import { cn } from './ui/kit'
import { ErrorBoundary } from './ui/ErrorBoundary'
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

const PAGE_LABEL: Record<PageId, string> = {
  home: '概览',
  plugins: '插件',
  config: '配置',
  events: '事件',
  logs: '日志',
  settings: '设置',
  about: '关于',
}

export default function App() {
  const [page, setPage] = useState<PageId>(initialPage)
  const [connection, setConnection] = useState<ConnectionState>({ core: false, daemon: false })
  const [checking, setChecking] = useState(true)
  const [quitOpen, setQuitOpen] = useState(false)
  // 版本号取自宿主程序集（host.info），避免前端硬编码与发布版本脱节。
  const [version, setVersion] = useState('')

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
      meta?.setAttribute('content', resolved === 'dark' ? '#0b0b0d' : '#f4f1ea')
    }
    apply()
    media.addEventListener('change', apply)
    window.localStorage.setItem('cuckoo.theme', theme)

    // 液态玻璃的颜色是引擎按背景亮度算出来再画上去的：WebView2 里切换主题后，
    // 已经挂载的玻璃偶尔保留旧色调（浅色主题下卡片仍是深灰）。触发一次 resize
    // 让引擎按新的 data-theme 重算并重绘。
    const repaint = window.setTimeout(() => window.dispatchEvent(new Event('resize')), 80)

    return () => {
      media.removeEventListener('change', apply)
      window.clearTimeout(repaint)
    }
  }, [theme])

  useEffect(() => {
    const root = document.documentElement
    root.style.setProperty('--brand', accent)
    root.style.setProperty('--ring', accent)
    // 与本主题底色混合后的浅色，用于选中背景与指示条，避免纯色块过于刺眼。
    root.style.setProperty('--brand-soft', `color-mix(in srgb, ${accent} 18%, transparent)`)
    root.style.setProperty('--brand-line', `color-mix(in srgb, ${accent} 55%, transparent)`)
    window.localStorage.setItem('cuckoo.accent', accent)
  }, [accent])

  useEffect(() => {
    document.documentElement.style.fontSize = `${Math.round(16 * fontScale * 100) / 100}px`
    window.localStorage.setItem('cuckoo.scale', String(fontScale))
  }, [fontScale])

  /* ── 版本号 ─────────────────────────────────────────────────────── */
  useEffect(() => {
    let alive = true
    void hostInfo()
      .then((info) => {
        if (!alive) return
        const value = String(info?.version ?? '').trim()
        if (value) setVersion(value)
      })
      .catch(() => undefined)
    return () => {
      alive = false
    }
  }, [])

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
    }, 3000)

    const off = onHostEvent((event) => {
      if (event.type === 'connection') setConnection(event.data as ConnectionState)
      if (event.type === 'quitRequest') setQuitOpen(true)
    })
    return () => {
      window.clearInterval(timer)
      off()
    }
  }, [refreshConnection])

  // Core 从离线恢复时，让所有页面重新拉取数据。
  const wasConnected = useRef(false)
  useEffect(() => {
    if (connection.core && !wasConnected.current) notifyBackendReady()
    wasConnected.current = connection.core
  }, [connection.core])

  // 从 Core 读取已保存的外观设置。Core 是权威来源，本地缓存只用于冷启动首帧。
  useEffect(() => {
    let alive = true
    void rpc<{ theme: string; accentColor: string; fontScale: number }>('getAppearanceSettings')
      .then((appearance) => {
        if (!alive || !appearance) return
        const savedTheme = String(appearance.theme ?? '')
        if (savedTheme === 'light' || savedTheme === 'dark' || savedTheme === 'system') setTheme(savedTheme)

        const savedAccent = String(appearance.accentColor ?? '')
        if (/^#[0-9a-f]{6}$/i.test(savedAccent)) setAccent(savedAccent)

        // Core 存的是百分数（100 = 100%），本地缓存是倍率（1.0 = 100%）。
        const savedScale = Number(appearance.fontScale)
        if (Number.isFinite(savedScale)) {
          const ratio = savedScale > 10 ? savedScale / 100 : savedScale
          if (ratio >= 0.8 && ratio <= 1.4) setFontScale(ratio)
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
      version,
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
    [connection, checking, refreshConnection, theme, accent, fontScale, version],
  )

  const Page = PAGES[page]
  const coreOk = connection.core
  const daemonOk = connection.daemon

  const confirmQuit = useCallback(() => {
    setQuitOpen(false)
    void rpc('host.quitConfirm').catch(() => undefined)
    // 守护进程会随之退出；无论回执是否到达，界面都自行收起。
    window.setTimeout(() => hostWindow.close(), 900)
  }, [])

  const cancelQuit = useCallback(() => {
    setQuitOpen(false)
    void rpc('host.quitCancel').catch(() => undefined)
  }, [])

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
              {version ? `v${version}` : 'v—'}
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
            <div key={page} className="page-enter mx-auto w-full max-w-[1360px] px-4 pt-1 pb-6 xl:px-6">
              <ErrorBoundary label={PAGE_LABEL[page]} resetKey={page}>
                <Page />
              </ErrorBoundary>
            </div>
          </main>
        </div>

        <GlassToaster side="bottom" align="end" title="通知" labels={{ less: '收起', clear: '清空' }} />

        {/* 托盘「退出」的二次确认：宿主收到请求后推事件，这里用液态玻璃弹窗接管。 */}
        <GlassDialog alert open={quitOpen} onOpenChange={(open: boolean) => !open && cancelQuit()}>
          <GlassDialogContent>
            <GlassDialogTitle>退出 CuckooInterface</GlassDialogTitle>
            <GlassDialogDescription>
              将停止 Core 与后台守护进程，随后应用退出。插件与配置会保留，下次启动可继续使用。
            </GlassDialogDescription>
            <GlassDialogFooter>
              <GlassDialogClose onClick={cancelQuit}>取消</GlassDialogClose>
              <GlassDialogClose variant="destructive" onClick={confirmQuit}>
                退出
              </GlassDialogClose>
            </GlassDialogFooter>
          </GlassDialogContent>
        </GlassDialog>
      </div>
    </AppContext.Provider>
  )
}

/* ── 背景 ─────────────────────────────────────────────────────────────── */
/* 纯色底 + 方格线条：玻璃需要可折射的高频细节，但不需要彩色光斑。 */

function Backdrop() {
  return (
    <div aria-hidden className="pointer-events-none absolute inset-0 overflow-hidden">
      <div className="absolute inset-0 bg-[var(--background)]" />
      <div className="backdrop-grid" />
      <div className="backdrop-grid backdrop-grid--fine" />
      <div className="backdrop-vignette" />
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
      data-nav-item=""
      data-active={active ? 'true' : 'false'}
      className={cn(
        'nav-item h-9 w-full justify-start gap-2.5 rounded-[11px] px-3 text-[13px] font-medium transition-colors duration-200 [&_svg]:size-[15px]',
        active
          ? 'bg-white/72 shadow-[0_1px_2px_rgba(0,0,0,0.06)] dark:bg-white/14'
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
