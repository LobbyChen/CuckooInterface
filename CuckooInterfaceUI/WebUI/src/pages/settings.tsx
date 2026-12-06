import { useEffect, useMemo, useState } from 'react'

import { GlassActionButton, GlassButton, GlassTabs } from '@/components/liquid-glass'
import { RangeSlider } from '@/components/liquid-glass/controls/RangeSlider'
import { rpc } from '@/bridge'
import { ACCENTS, useApp, type ThemeMode } from '@/state'
import { Icon } from '@/ui/icons'
import { PageHeader, Panel, SectionTitle, Skeleton, cn } from '@/ui/kit'
import { notify, notifyError } from '@/ui/notify'
import { SettingsForm, changedKeys, initialValues, type SettingValues } from '@/ui/settings'
import { useAsync } from '@/ui/useAsync'
import type { SettingPanel, SettingsApplyResult } from '@/types'

const THEMES = [
  { value: 'system' as const, label: '跟随系统', icon: <Icon name="monitor" size={14} /> },
  { value: 'light' as const, label: '浅色', icon: <Icon name="sun" size={14} /> },
  { value: 'dark' as const, label: '深色', icon: <Icon name="moon" size={14} /> },
]

export default function SettingsPage() {
  const { theme, setTheme, accent, setAccent, fontScale, setFontScale, connection } = useApp()
  const panel = useAsync<SettingPanel>(() => rpc('getSettingsPanel'), [])
  const [values, setValues] = useState<SettingValues>({})
  const [baseline, setBaseline] = useState<SettingValues>({})
  const [savedAppearance, setSavedAppearance] = useState({ theme: 'dark' as ThemeMode, accent: '#3291FF', scale: 1 })

  useEffect(() => {
    if (!panel.data) return
    const initial = initialValues(panel.data)
    setValues(initial)
    setBaseline(initial)
  }, [panel.data])

  useEffect(() => {
    // 首次加载时记录远端已保存的外观，作为未保存判断的基线。
    setSavedAppearance((prev) => ({ ...prev, accent: prev.accent }))
  }, [])

  const settingChanges = useMemo(() => changedKeys(panel.data, values), [panel.data, values])
  const appearanceDirty =
    theme !== savedAppearance.theme || accent.toUpperCase() !== savedAppearance.accent.toUpperCase() || Math.abs(fontScale - savedAppearance.scale) > 0.001
  const dirtyCount = settingChanges.length + (appearanceDirty ? 3 : 0)

  const save = async () => {
    const payload: Record<string, unknown> = { ...values }
    if (appearanceDirty) {
      payload.theme = theme
      payload.accentColor = accent
      payload.fontScale = Math.round(fontScale * 100)
    }
    const result = await rpc<SettingsApplyResult>('saveSettings', payload)
    if (result && result.errors && Object.keys(result.errors).length > 0) {
      const [key, message] = Object.entries(result.errors)[0]
      throw new Error(`${key}: ${message}`)
    }
    setBaseline(values)
    setSavedAppearance({ theme, accent, scale: fontScale })
    if (result?.requiresRestart?.length) {
      notify('warning', '部分设置需要重启 Core', result.requiresRestart.join('、'))
    } else {
      notify('success', '设置已保存')
    }
  }

  const reset = () => {
    setValues(baseline)
    setTheme(savedAppearance.theme)
    setAccent(savedAppearance.accent)
    setFontScale(savedAppearance.scale)
  }

  return (
    <div className="relative">
      <PageHeader
        title="设置"
        description="应用外观与 Core 全局设置。外观改动即时生效，其余设置保存后下发。"
        actions={
          <>
            {dirtyCount > 0 ? (
              <GlassButton size="sm" onClick={reset}>
                撤销
              </GlassButton>
            ) : null}
            <GlassActionButton
              size="sm"
              icon={<Icon name="check" size={14} />}
              pendingLabel="保存中…"
              successLabel="已保存"
              resetAfter={1800}
              disabled={dirtyCount === 0}
              onAction={save}
              onActionError={(error) => notifyError(error, '保存设置失败')}
            >
              保存
            </GlassActionButton>
          </>
        }
      />

      {!connection.core && !panel.loading ? (
        <Panel className="mb-3 border border-warn/25 bg-warn/6 p-4">
          <div className="flex items-center gap-3">
            <span className="flex size-8 items-center justify-center rounded-[10px] bg-warn/12 text-warn">
              <Icon name="alert" size={16} />
            </span>
            <div>
              <p className="text-[13px] font-medium">Core 未连接</p>
              <p className="text-[12px] text-muted-foreground">恢复连接后会自动重新加载 Core 设置；外观设置仍可本地调整。</p>
            </div>
          </div>
        </Panel>
      ) : null}

      <div className="grid grid-cols-[1.05fr_1fr] gap-3">
        <Panel className="p-5">
          <SectionTitle icon="palette" title="外观" hint="即时生效，并写回 Core 的全局配置" />

          <div className="flex flex-col gap-5">
            <div>
              <p className="mb-2 text-[12px] text-muted-foreground">主题</p>
              <GlassTabs
                size="lg"
                aria-label="主题"
                options={THEMES}
                value={theme}
                onValueChange={(next) => setTheme(next as ThemeMode)}
                className="w-full"
              />
            </div>

            <div>
              <p className="mb-2 text-[12px] text-muted-foreground">强调色</p>
              <div className="flex flex-wrap items-center gap-2">
                {ACCENTS.map((item) => {
                  const active = item.value.toUpperCase() === accent.toUpperCase()
                  return (
                    <button
                      key={item.value}
                      type="button"
                      onClick={() => setAccent(item.value)}
                      aria-label={item.name}
                      aria-pressed={active}
                      className={cn(
                        'press flex items-center gap-2 rounded-full border px-2.5 py-1 text-[11.5px] transition-colors',
                        active ? 'border-transparent text-foreground' : 'border-border text-muted-foreground hover:text-foreground',
                      )}
                      style={active ? { background: `color-mix(in srgb, ${item.value} 18%, transparent)` } : undefined}
                    >
                      <span
                        className="size-3.5 rounded-full"
                        style={{ background: item.value, boxShadow: active ? `0 0 0 2px color-mix(in srgb, ${item.value} 35%, transparent)` : undefined }}
                      />
                      {item.name}
                    </button>
                  )
                })}
              </div>
            </div>

            <div>
              <div className="mb-2 flex items-center justify-between">
                <p className="text-[12px] text-muted-foreground">字号缩放</p>
                <span className="font-mono text-[11.5px] tabular-nums">{Math.round(fontScale * 100)}%</span>
              </div>
              <RangeSlider
                label=""
                min={85}
                max={130}
                step={5}
                value={Math.round(fontScale * 100)}
                size="md"
                showValue={false}
                onChange={(next) => setFontScale(next / 100)}
              />
              <p className="mt-1.5 text-[11px] text-muted-foreground">影响界面字号与间距基准，不影响插件配置页。</p>
            </div>
          </div>
        </Panel>

        <Panel className="p-5">
          <SectionTitle
            icon="settings"
            title="Core 全局设置"
            hint={panel.loading ? '读取中…' : `${settingChanges.length} 项已修改`}
            actions={<GlassButton size="sm" onClick={panel.reload} icon={<Icon name="refresh" size={13} />} />}
          />
          {panel.loading ? (
            <div className="space-y-2">
              {[0, 1, 2, 3].map((index) => (
                <Skeleton key={index} className="h-12 w-full" />
              ))}
            </div>
          ) : (
            <SettingsForm panel={panel.data} values={values} onChange={(key, value) => setValues((prev) => ({ ...prev, [key]: value }))} />
          )}
        </Panel>
      </div>

      {dirtyCount > 0 ? (
        <div className="sticky bottom-0 z-10 mt-3">
          <Panel className="flex items-center justify-between p-3">
            <span className="flex items-center gap-2 text-[12px]">
              <span className="size-1.5 rounded-full bg-warn" />
              有未保存的更改
              <span className="text-muted-foreground">· {dirtyCount} 处</span>
            </span>
            <div className="flex items-center gap-2">
              <GlassButton size="sm" onClick={reset}>
                撤销
              </GlassButton>
              <GlassButton size="sm" onClick={() => void save().catch((error) => notifyError(error, '保存失败'))}>
                保存更改
              </GlassButton>
            </div>
          </Panel>
        </div>
      ) : null}
    </div>
  )
}
