import { GlassButton } from '@/components/liquid-glass'
import { hostDialog } from '@/bridge'
import { useApp } from '@/state'
import { Icon, type IconName } from '@/ui/icons'
import { PageHeader, Panel, SectionTitle } from '@/ui/kit'

const FEATURES: { icon: IconName; title: string; body: string }[] = [
  {
    icon: 'layers',
    title: '分层插件',
    body: 'Kernel 提供运行时，Base 提供事件，Active 消费事件。三层各司其职，依赖方向单一。',
  },
  {
    icon: 'code',
    title: '多语言运行时',
    body: '通过统一的 C ABI 托管不同语言：Python 用稳定 ABI 加载 CPython，Lua 静态链接虚拟机。',
  },
  {
    icon: 'shield',
    title: '可管理的插件',
    body: '扫描、解压、加载、卸载、删除与外部安装全部经由 Core 统一调度，状态可观测。',
  },
]

const LINKS = [
  { label: '项目仓库', url: 'https://github.com/LobbyChen/CuckooInterface', icon: 'link' as IconName },
  { label: 'Python SDK', url: 'https://github.com/LobbyChen/CuckooInterface/blob/master/implement/Kernel/PythonKernel/sdk/cuckoo_sdk/sdk.md', icon: 'code' as IconName },
  { label: '配置页协议', url: 'https://github.com/LobbyChen/CuckooInterface/blob/master/config.md', icon: 'terminal' as IconName },
]

export default function AboutPage() {
  const { demo, version } = useApp()

  return (
    <div>
      <PageHeader title="关于" description="CuckooInterface 项目信息与开源协议。" />

      <Panel className="relative overflow-hidden p-6">
        <div className="flex items-start gap-5">
          <img src="./icon.png" alt="" className="size-16 rounded-[16px] shadow-[0_10px_30px_rgba(0,0,0,0.18)]" />
          <div className="min-w-0 flex-1">
            <div className="flex items-center gap-2">
              <h2 className="text-[24px] font-semibold tracking-[-0.015em]">CuckooInterface</h2>
              <span className="rounded-full border border-border px-2 py-[2px] font-mono text-[10.5px] text-muted-foreground">
                {version ? `v${version}` : 'v—'}
              </span>
              {demo ? <span className="rounded-full bg-warn/12 px-2 py-[2px] text-[10.5px] text-warn">预览数据</span> : null}
            </div>
            <p className="mt-1 text-[13.5px] text-muted-foreground">面向电教场景的下一代插件平台。</p>
            <p className="mt-3 max-w-[720px] text-[12.5px] leading-relaxed text-muted-foreground">
              CuckooInterface 是一个主要为电教场景打造的 Windows 插件运行时与宿主管理平台。它把零散的小工具收拢到可管理、可扩展的插件体系中，
              同时用 Python 与 Lua 降低插件开发的语言门槛。
            </p>
            <div className="mt-4 flex flex-wrap items-center gap-2">
              {LINKS.map((link) => (
                <GlassButton
                  key={link.label}
                  size="sm"
                  icon={<Icon name={link.icon} size={14} />}
                  onClick={() => void hostDialog.openExternal(link.url)}
                >
                  {link.label}
                </GlassButton>
              ))}
            </div>
          </div>
        </div>
      </Panel>

      <div className="mt-3 grid grid-cols-3 gap-3">
        {FEATURES.map((feature) => (
          <Panel key={feature.title} className="p-5">
            <span className="mb-3 flex size-9 items-center justify-center rounded-[11px] border border-border bg-black/3 text-foreground/70 dark:bg-white/6">
              <Icon name={feature.icon} size={17} />
            </span>
            <h3 className="text-[14px] font-semibold">{feature.title}</h3>
            <p className="mt-1.5 text-[12px] leading-relaxed text-muted-foreground">{feature.body}</p>
          </Panel>
        ))}
      </div>

      <Panel className="mt-3 p-5">
        <SectionTitle icon="info" title="技术构成" hint="界面与后端的职责边界" />
        <div className="grid grid-cols-2 gap-x-8 gap-y-2 text-[12px]">
          <Fact label="宿主外壳" value=".NET WPF + WebView2（Fluent 窗口、命名管道、原生对话框）" />
          <Fact label="界面层" value="React 19 + Tailwind CSS v4 + WebGL 液态玻璃控件" />
          <Fact label="Core / Daemon" value="Go，CGo 桥接 C ABI，命名管道 IPC（0x6F 帧 + CRC32）" />
          <Fact label="插件运行时" value="PythonKernel（CPython 稳定 ABI）· LuaKernel（静态链接 Lua 5.4）" />
        </div>
      </Panel>

      <Panel className="mt-3 flex items-center justify-between p-5">
        <div className="flex items-center gap-2.5">
          <Icon name="shield" size={16} />
          <span className="text-[12.5px]">开源协议：AGPL-3.0-only</span>
        </div>
        <span className="text-[11.5px] text-muted-foreground">界面由 Liquid Glass UI 组件构建</span>
      </Panel>
    </div>
  )
}

function Fact({ label, value }: { label: string; value: string }) {
  return (
    <div className="flex gap-3 border-b border-border py-1.5 last:border-0">
      <span className="w-[92px] shrink-0 text-muted-foreground">{label}</span>
      <span className="min-w-0 flex-1 leading-relaxed">{value}</span>
    </div>
  )
}
