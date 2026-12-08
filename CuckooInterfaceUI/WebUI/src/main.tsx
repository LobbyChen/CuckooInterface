import { StrictMode } from 'react'
import { createRoot } from 'react-dom/client'

import './styles.css'
import App from './app'
import { GlassStyles } from '@/components/liquid-glass'
import { ErrorBoundary } from './ui/ErrorBoundary'

/* ── 启动屏退场 ────────────────────────────────────────────────────────
   启动屏写在 index.html 里（纯 CSS/SVG），因此它在 JS 包解析前就已经可见。
   这里在首帧绘制完成后接管：最短显示 900ms，避免闪烁；最长 4000ms 兜底，
   避免任何异常导致启动屏永久遮挡界面。 */
const splash = document.getElementById('splash')
const SPLASH_MIN_VISIBLE = 900
const SPLASH_MAX_WAIT = 4000
const startedAt = performance.now()

function dismissSplash() {
  if (!splash) return
  const elapsed = performance.now() - startedAt
  const delay = Math.max(0, SPLASH_MIN_VISIBLE - elapsed)
  window.setTimeout(() => {
    splash.classList.add('is-gone')
    window.setTimeout(() => splash.remove(), 620)
  }, delay)
}

// 兜底：无论 React 是否成功挂载，启动屏都不会永久停留。
window.setTimeout(() => {
  if (document.getElementById('splash')) dismissSplash()
}, SPLASH_MAX_WAIT)

const container = document.getElementById('root')
if (!container) throw new Error('#root 未找到')

createRoot(container).render(
  <StrictMode>
    <ErrorBoundary label="界面">
      <GlassStyles />
      <App />
    </ErrorBoundary>
  </StrictMode>,
)

// 双帧后视为首帧已呈现，启动屏开始退场。
requestAnimationFrame(() => requestAnimationFrame(dismissSplash))
