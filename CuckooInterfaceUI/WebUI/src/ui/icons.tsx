import type { SVGProps } from 'react'

// 统一的 24px 线性图标集：1.7 描边、圆角端点，与玻璃控件同源的细线风格。
export type IconName =
  | 'home'
  | 'plugin'
  | 'sliders'
  | 'pulse'
  | 'logs'
  | 'settings'
  | 'info'
  | 'search'
  | 'plus'
  | 'trash'
  | 'refresh'
  | 'play'
  | 'stop'
  | 'restart'
  | 'chevronRight'
  | 'chevronDown'
  | 'check'
  | 'alert'
  | 'close'
  | 'minimize'
  | 'maximize'
  | 'external'
  | 'cpu'
  | 'memory'
  | 'clock'
  | 'folder'
  | 'shield'
  | 'sun'
  | 'moon'
  | 'monitor'
  | 'palette'
  | 'link'
  | 'layers'
  | 'terminal'
  | 'more'
  | 'wifi'
  | 'wifiOff'
  | 'download'
  | 'code'

const paths: Record<IconName, string> = {
  home: 'M4 10.4 12 4l8 6.4V19a1.6 1.6 0 0 1-1.6 1.6H5.6A1.6 1.6 0 0 1 4 19v-8.6Z M9.2 20.6v-6.2h5.6v6.2',
  plugin: 'M8.4 4.2v2.4a2 2 0 0 0 4 0V4.2 M5.6 6.6h12.8a1.4 1.4 0 0 1 1.4 1.4v4.4a2 2 0 0 1-2 2H6.2a2 2 0 0 1-2-2V8a1.4 1.4 0 0 1 1.4-1.4Z M12 14.4v5.4',
  sliders: 'M4 7.2h6 M14 7.2h6 M4 16.8h3 M11 16.8h9 M10 7.2a2 2 0 1 1-4 0 2 2 0 0 1 4 0Z M7 16.8a2 2 0 1 1 4 0 2 2 0 0 1-4 0Z',
  pulse: 'M3.5 12h3.2l2.3-6.2 4 12.4 2.3-6.2h4.9',
  logs: 'M6.4 3.8h8.2l3.6 3.6v12.8H6.4V3.8Z M14.6 3.8v3.8h3.6 M9.2 11h6 M9.2 14.4h6 M9.2 17.8h3.6',
  settings:
    'M12 15.2a3.2 3.2 0 1 0 0-6.4 3.2 3.2 0 0 0 0 6.4Z M19.4 14.3a1.4 1.4 0 0 0 .3 1.6l.1.1a1.7 1.7 0 1 1-2.4 2.4l-.1-.1a1.4 1.4 0 0 0-2.4 1v.2a1.7 1.7 0 1 1-3.4 0v-.1a1.4 1.4 0 0 0-2.4-1l-.1.1a1.7 1.7 0 1 1-2.4-2.4l.1-.1a1.4 1.4 0 0 0-1-2.4H5.2a1.7 1.7 0 1 1 0-3.4h.1a1.4 1.4 0 0 0 1-2.4l-.1-.1a1.7 1.7 0 1 1 2.4-2.4l.1.1a1.4 1.4 0 0 0 2.4-1V4.2a1.7 1.7 0 1 1 3.4 0v.1a1.4 1.4 0 0 0 2.4 1l.1-.1a1.7 1.7 0 1 1 2.4 2.4l-.1.1a1.4 1.4 0 0 0 1 2.4h.2a1.7 1.7 0 1 1 0 3.4h-.1a1.4 1.4 0 0 0-1.4.8Z',
  info: 'M12 21a9 9 0 1 0 0-18 9 9 0 0 0 0 18Z M12 11v5.4 M12 7.6v.1',
  search: 'M10.8 17.6a6.8 6.8 0 1 0 0-13.6 6.8 6.8 0 0 0 0 13.6Z M15.8 15.8 20.4 20.4',
  plus: 'M12 5.4v13.2 M5.4 12h13.2',
  trash: 'M4.6 6.6h14.8 M9.4 6.6V4.8h5.2v1.8 M6.6 6.6l.8 13h9.2l.8-13 M10.2 10.4v5.8 M13.8 10.4v5.8',
  refresh: 'M19.4 12a7.4 7.4 0 1 1-2.2-5.2 M19.6 4.6v4h-4',
  play: 'M8.6 5.6 18 12l-9.4 6.4V5.6Z',
  stop: 'M7.4 7.4h9.2v9.2H7.4z',
  restart: 'M4.6 12a7.4 7.4 0 1 0 2.2-5.2 M4.4 4.6v4h4',
  chevronRight: 'M9.6 5.6 16 12l-6.4 6.4',
  chevronDown: 'M5.6 9.6 12 16l6.4-6.4',
  check: 'M5 12.6 9.6 17.2 19 7.8',
  alert: 'M12 4.4 21 20H3L12 4.4Z M12 10v4.4 M12 17.3v.1',
  close: 'M6 6l12 12 M18 6 6 18',
  minimize: 'M5.4 12h13.2',
  maximize: 'M6 6h12v12H6z',
  external: 'M14 4.6h5.4V10 M19.4 4.6 11 13 M17.4 14v5.4H4.6V6.6H10',
  cpu: 'M7.4 7.4h9.2v9.2H7.4z M10.4 10.4h3.2v3.2h-3.2z M9 3.4v4 M15 3.4v4 M9 16.6v4 M15 16.6v4 M3.4 9h4 M3.4 15h4 M16.6 9h4 M16.6 15h4',
  memory: 'M4.6 7.4h14.8v9.2H4.6z M8 7.4v4.6 M11.4 7.4v4.6 M14.8 7.4v4.6 M4.6 12h14.8',
  clock: 'M12 20.6a8.6 8.6 0 1 0 0-17.2 8.6 8.6 0 0 0 0 17.2Z M12 7.6V12l3.2 2',
  folder: 'M3.8 7.2a1.4 1.4 0 0 1 1.4-1.4h3.6l1.8 2.2h8.2a1.4 1.4 0 0 1 1.4 1.4v8.2a1.4 1.4 0 0 1-1.4 1.4H5.2a1.4 1.4 0 0 1-1.4-1.4V7.2Z',
  shield: 'M12 3.6 19.4 6v5.6c0 4-3 7.4-7.4 8.8-4.4-1.4-7.4-4.8-7.4-8.8V6L12 3.6Z M9 12.2l2.2 2.2 4-4.2',
  sun: 'M12 16.4a4.4 4.4 0 1 0 0-8.8 4.4 4.4 0 0 0 0 8.8Z M12 2.8v2.2 M12 19v2.2 M4.6 4.6l1.6 1.6 M17.8 17.8l1.6 1.6 M2.8 12H5 M19 12h2.2 M4.6 19.4l1.6-1.6 M17.8 6.2l1.6-1.6',
  moon: 'M20 14.4a8 8 0 0 1-10.4-10.4 8.4 8.4 0 1 0 10.4 10.4Z',
  monitor: 'M3.8 5.4h16.4v10.2H3.8z M9 19.6h6 M12 15.6v4',
  palette: 'M12 20.4a8.4 8.4 0 1 1 8.4-8.4c0 2.2-1.8 3-3.4 3h-1.6a2 2 0 0 0-1.4 3.4 1.8 1.8 0 0 1-1.4 3H12Z M8 9.4v.1 M12 7.4v.1 M16 9.4v.1 M7.4 14v.1',
  link: 'M10.4 13.6a3.4 3.4 0 0 0 4.8 0l2.4-2.4a3.4 3.4 0 0 0-4.8-4.8l-1.2 1.2 M13.6 10.4a3.4 3.4 0 0 0-4.8 0l-2.4 2.4a3.4 3.4 0 0 0 4.8 4.8l1.2-1.2',
  layers: 'M12 3.8 20.2 8 12 12.2 3.8 8 12 3.8Z M3.8 12 12 16.2 20.2 12 M3.8 16 12 20.2 20.2 16',
  terminal: 'M4 5.6h16v12.8H4z M7.4 9.6l2.4 2.4-2.4 2.4 M12.6 14.4h4',
  more: 'M6 12v.1 M12 12v.1 M18 12v.1',
  wifi: 'M3.6 9.2a12 12 0 0 1 16.8 0 M6.6 12.6a8 8 0 0 1 10.8 0 M9.8 16a4 4 0 0 1 4.4 0 M12 19.2v.1',
  wifiOff: 'M3.6 9.2a12 12 0 0 1 6-3.2 M14.4 6.2a12 12 0 0 1 6 3 M6.6 12.6a8 8 0 0 1 3-1.8 M14.6 11a8 8 0 0 1 2.8 1.6 M9.8 16a4 4 0 0 1 4.4 0 M12 19.2v.1 M4 4l16 16',
  download: 'M12 4.4v10.4 M8 11.4l4 4 4-4 M4.6 19.6h14.8',
  code: 'M8.6 8.4 4.6 12l4 3.6 M15.4 8.4 19.4 12l-4 3.6 M13.4 5.6l-2.8 12.8',
}

interface IconProps extends Omit<SVGProps<SVGSVGElement>, 'name'> {
  name: IconName
  size?: number
}

export function Icon({ name, size = 18, strokeWidth = 1.7, ...rest }: IconProps) {
  return (
    <svg
      viewBox="0 0 24 24"
      width={size}
      height={size}
      fill="none"
      stroke="currentColor"
      strokeWidth={strokeWidth}
      strokeLinecap="round"
      strokeLinejoin="round"
      aria-hidden="true"
      {...rest}
    >
      {paths[name].split(' M').map((segment, index) => (
        <path key={index} d={index === 0 ? segment : `M${segment}`} />
      ))}
    </svg>
  )
}
