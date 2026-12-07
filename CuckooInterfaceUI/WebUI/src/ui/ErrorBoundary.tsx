import { Component, type ErrorInfo, type ReactNode } from 'react'

/**
 * 渲染错误边界。
 *
 * React 在渲染期抛出异常时会卸载整棵树，在 WebView2 里表现为整窗黑屏，
 * 且没有任何可诊断信息。这里把异常收拢到当前页面范围内：保留窗口框架与导航，
 * 只把出错的内容区替换为错误卡片，避免单页数据异常拖垮整个界面。
 */
export class ErrorBoundary extends Component<
  { children: ReactNode; label?: string; resetKey?: unknown },
  { error: Error | null; info: string }
> {
  state = { error: null as Error | null, info: '' }

  static getDerivedStateFromError(error: Error) {
    return { error }
  }

  componentDidCatch(error: Error, info: ErrorInfo) {
    this.setState({ info: info.componentStack ?? '' })
    // 保留原始错误，便于在 DevTools 中追栈。
    console.error('[CuckooInterface] 渲染异常:', error, info.componentStack)
  }

  componentDidUpdate(prev: { resetKey?: unknown }) {
    // 切换页面或数据刷新后自动恢复，用户不必重启窗口。
    if (this.state.error && prev.resetKey !== this.props.resetKey) {
      this.setState({ error: null, info: '' })
    }
  }

  private retry = () => this.setState({ error: null, info: '' })

  render() {
    if (!this.state.error) return this.props.children

    const message = this.state.error.message || String(this.state.error)
    return (
      <div
        role="alert"
        style={{
          margin: '0 auto',
          maxWidth: 720,
          borderRadius: 18,
          border: '1px solid rgba(245, 138, 166, 0.32)',
          background: 'rgba(20, 12, 16, 0.72)',
          padding: '20px 22px',
          color: '#f2f3f5',
          fontFamily: "'Segoe UI', 'Microsoft YaHei UI', system-ui, sans-serif",
        }}
      >
        <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
          <span
            style={{
              display: 'grid',
              placeItems: 'center',
              width: 26,
              height: 26,
              borderRadius: 8,
              background: 'rgba(245, 138, 166, 0.16)',
              color: '#f58aa6',
              fontSize: 14,
              fontWeight: 700,
            }}
          >
            !
          </span>
          <strong style={{ fontSize: 14 }}>{this.props.label ?? '页面'}渲染出错</strong>
        </div>

        <p style={{ margin: '12px 0 0', fontSize: 12.5, lineHeight: 1.7, color: 'rgba(242,243,245,0.72)' }}>
          界面已拦截这次异常，其他页面仍可正常使用。如果反复出现，请把下面的信息反馈给开发者。
        </p>

        <pre
          style={{
            margin: '12px 0 0',
            maxHeight: 180,
            overflow: 'auto',
            borderRadius: 12,
            border: '1px solid rgba(255,255,255,0.09)',
            background: 'rgba(0,0,0,0.35)',
            padding: '10px 12px',
            fontFamily: "'Cascadia Mono', Consolas, monospace",
            fontSize: 11.5,
            lineHeight: 1.65,
            whiteSpace: 'pre-wrap',
            wordBreak: 'break-word',
            color: 'rgba(242,243,245,0.8)',
          }}
        >
          {message}
          {this.state.info ? `\n${this.state.info.trim().split('\n').slice(0, 6).join('\n')}` : ''}
        </pre>

        <div style={{ display: 'flex', gap: 8, marginTop: 14 }}>
          <button
            type="button"
            onClick={this.retry}
            style={{
              height: 30,
              padding: '0 14px',
              borderRadius: 9,
              border: '1px solid rgba(255,255,255,0.14)',
              background: 'rgba(255,255,255,0.1)',
              color: '#f2f3f5',
              fontSize: 12.5,
              cursor: 'pointer',
            }}
          >
            重试
          </button>
          <button
            type="button"
            onClick={() => window.location.reload()}
            style={{
              height: 30,
              padding: '0 14px',
              borderRadius: 9,
              border: '1px solid rgba(255,255,255,0.09)',
              background: 'transparent',
              color: 'rgba(242,243,245,0.75)',
              fontSize: 12.5,
              cursor: 'pointer',
            }}
          >
            重新加载界面
          </button>
        </div>
      </div>
    )
  }
}

export default ErrorBoundary
