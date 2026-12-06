import { GlassButtonGroup, GlassButtonGroupItem, GlassButtonGroupSeparator } from '@/components/liquid-glass'
import { GlassInput } from '@/components/liquid-glass/glass-input'
import { GlassSelect } from '@/components/liquid-glass/glass-select'
import { RangeSlider } from '@/components/liquid-glass/controls/RangeSlider'
import { Switch } from '@/components/liquid-glass/controls/Switch'
import { hostDialog } from '@/bridge'
import { Icon } from '@/ui/icons'
import { cn } from '@/ui/kit'
import { notify, notifyError } from '@/ui/notify'
import type { Setting, SettingActionType, SettingPanel } from '@/types'

export type SettingValues = Record<string, unknown>

interface SettingsProps {
  panel: SettingPanel | undefined
  values: SettingValues
  onChange: (key: string, value: unknown) => void
  onAction?: (action: SettingActionType, key: string) => void
}

/** Core 下发的动态设置面板渲染器：编辑器类型与 Go 端的 Editor 多态一一对应。 */
export function SettingsForm({ panel, values, onChange, onAction }: SettingsProps) {
  const pages = panel?.pages ?? []
  const sections = pages.flatMap((page) => page.sections)
  const visible = sections.filter((section) => section.settings.length > 0)

  if (visible.length === 0) {
    return <p className="px-1 py-6 text-center text-[12px] text-muted-foreground">当前没有可编辑的设置项。</p>
  }

  return (
    <div className="flex flex-col gap-5">
      {visible.map((section) => (
        <div key={section.key}>
          <div className="mb-2 flex items-center gap-2 px-1">
            <span className="text-[11px] font-medium uppercase tracking-[0.07em] text-faint">{section.name}</span>
            <span className="h-px flex-1 bg-border" />
          </div>
          <div className="flex flex-col gap-1">
            {section.settings.map((setting) => (
              <SettingRow
                key={setting.key}
                setting={setting}
                value={values[setting.key] ?? setting.value}
                onChange={(value) => onChange(setting.key, value)}
                onAction={onAction}
              />
            ))}
          </div>
        </div>
      ))}
    </div>
  )
}

function SettingRow({
  setting,
  value,
  onChange,
  onAction,
}: {
  setting: Setting
  value: unknown
  onChange: (value: unknown) => void
  onAction?: (action: SettingActionType, key: string) => void
}) {
  const editor = setting.editor
  const stacked = editor.type === 'text' && (editor as { multiLine?: boolean }).multiLine

  return (
    <div
      className={cn(
        'rounded-[12px] px-3 py-2.5 transition-colors hover:bg-black/2.5 dark:hover:bg-white/3',
        stacked ? 'flex flex-col gap-2' : 'flex items-center justify-between gap-4',
      )}
    >
      <div className="min-w-0">
        {setting.displayName !== false ? <p className="text-[13px] font-medium">{setting.name || setting.key}</p> : null}
        {setting.displayDescription !== false && setting.description ? (
          <p className="mt-0.5 text-[11.5px] leading-snug text-muted-foreground">{setting.description}</p>
        ) : null}
      </div>

      <div className={cn('shrink-0', stacked && 'w-full')}>
        <EditorControl setting={setting} value={value} onChange={onChange} onAction={onAction} />
      </div>
    </div>
  )
}

function EditorControl({
  setting,
  value,
  onChange,
  onAction,
}: {
  setting: Setting
  value: unknown
  onChange: (value: unknown) => void
  onAction?: (action: SettingActionType, key: string) => void
}) {
  const editor = setting.editor
  const actions =
    setting.actions.length > 0 ? (
      <GlassButtonGroup size="sm" material="clear">
        {setting.actions.map((action, index) => (
          <span key={`${action.type}-${index}`} className="contents">
            {index > 0 ? <GlassButtonGroupSeparator /> : null}
            <GlassButtonGroupItem
              reveal={action.text}
              onClick={() => {
                void handleAction(action.type, setting, onChange, onAction)
              }}
            >
              {actionIcon(action.type)}
            </GlassButtonGroupItem>
          </span>
        ))}
      </GlassButtonGroup>
    ) : null

  switch (editor.type) {
    case 'switch':
      return (
        <div className="flex items-center gap-2">
          {actions}
          <Switch label="" size="sm" checked={Boolean(value)} onChange={(next) => onChange(next)} />
        </div>
      )

    case 'slider': {
      const numeric = Number(value ?? editor.min)
      return (
        <div className="flex w-[248px] max-w-full items-center gap-3">
          <RangeSlider
            label=""
            size="sm"
            min={editor.min}
            max={editor.max}
            step={editor.step || 1}
            value={numeric}
            showValue={false}
            onChange={(next) => onChange(next)}
          />
          <span className="w-[58px] shrink-0 text-right font-mono text-[12px] tabular-nums">
            {numeric}
            {editor.unit ? <span className="ml-0.5 text-muted-foreground">{editor.unit}</span> : null}
          </span>
        </div>
      )
    }

    case 'select': {
      const options = editor.options.map((option) => ({ value: String(option.value), label: option.text }))
      const current = String(value ?? '')
      return (
        <div className="flex items-center gap-2">
          {actions}
          <GlassSelect
            className="w-[220px]"
            label={setting.name}
            options={options}
            value={current}
            onValueChange={(next) => onChange(next ?? current)}
          />
        </div>
      )
    }

    case 'color': {
      const colors = editor.colors.length > 0 ? editor.colors : ['#3291FF', '#39C6A0', '#E8A33D', '#F5588A', '#8B7CF6']
      const current = String(value ?? '').toUpperCase()
      return (
        <div className="flex flex-wrap items-center gap-1.5">
          {colors.map((color) => (
            <button
              key={color}
              type="button"
              aria-label={color}
              onClick={() => onChange(color)}
              className={cn(
                'press size-6 rounded-full border border-black/10 transition-shadow dark:border-white/15',
                current === color.toUpperCase() && 'ring-2 ring-offset-2 ring-offset-transparent',
              )}
              style={{ background: color, boxShadow: current === color.toUpperCase() ? `0 0 0 2px ${color}55` : undefined }}
            />
          ))}
          {actions}
        </div>
      )
    }

    case 'text':
    default: {
      const textEditor = editor as { readOnly?: boolean; placeholder?: string; multiLine?: boolean }
      if (textEditor.multiLine) {
        return (
          <div className="flex w-full flex-col gap-2">
            <textarea
              value={String(value ?? '')}
              placeholder={textEditor.placeholder}
              readOnly={textEditor.readOnly}
              rows={5}
              onChange={(event) => onChange(event.target.value)}
              className="w-full resize-y rounded-[11px] border border-border bg-white/45 px-3 py-2 font-mono text-[12px] leading-relaxed outline-none transition-colors focus:border-[color:var(--ring)] dark:bg-black/25"
            />
            {actions ? <div className="flex justify-end">{actions}</div> : null}
          </div>
        )
      }
      return (
        <div className="flex items-center gap-2">
          <GlassInput
            size="sm"
            className="w-[260px]"
            placeholder={textEditor.placeholder || '未设置'}
            readOnly={textEditor.readOnly}
            value={String(value ?? '')}
            onChange={(event) => onChange(event.target.value)}
          />
          {actions}
        </div>
      )
    }
  }
}

function actionIcon(type: SettingActionType) {
  const bare = type.replace(/-/g, '')
  if (bare === 'browseFile' || bare === 'browseDirectory' || bare === 'browseRuntime') return <Icon name="folder" size={14} />
  if (bare === 'reset') return <Icon name="restart" size={14} />
  return <Icon name="refresh" size={14} />
}

async function handleAction(
  type: SettingActionType,
  setting: Setting,
  onChange: (value: unknown) => void,
  onAction?: (action: SettingActionType, key: string) => void,
) {
  const bare = type.replace(/-/g, '')
  try {
    if (bare === 'browseFile') {
      const path = await hostDialog.browseFile({ title: '选择文件' })
      if (path) onChange(path)
      return
    }
    if (bare === 'browseDirectory' || bare === 'browseRuntime') {
      const path = await hostDialog.browseDirectory({ title: bare === 'browseRuntime' ? '选择解释器目录' : '选择目录' })
      if (path) onChange(path)
      return
    }
    if (bare === 'reset') {
      onChange(setting.defaultValue)
      return
    }
    onAction?.(type, setting.key)
  } catch (error) {
    notifyError(error, '操作失败')
  }
}

/** 把面板里的初始值摊平成 key → value，供受控编辑使用。 */
export function initialValues(panel: SettingPanel | undefined): SettingValues {
  const values: SettingValues = {}
  for (const page of panel?.pages ?? []) {
    for (const section of page.sections) {
      for (const setting of section.settings) {
        values[setting.key] = setting.value
      }
    }
  }
  return values
}

export function changedKeys(panel: SettingPanel | undefined, values: SettingValues): string[] {
  const changed: string[] = []
  for (const page of panel?.pages ?? []) {
    for (const section of page.sections) {
      for (const setting of section.settings) {
        const before = JSON.stringify(setting.value)
        const after = JSON.stringify(values[setting.key])
        if (before !== after) changed.push(setting.key)
      }
    }
  }
  return changed
}

export function notifySaved(count: number) {
  if (count === 0) notify('info', '没有需要保存的更改')
}
