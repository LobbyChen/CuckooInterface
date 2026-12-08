import { useCallback, useEffect, useRef, useState } from 'react'

import { onBackendReady } from '@/bridge'

export interface AsyncState<T> {
  data: T | undefined
  loading: boolean
  error: Error | undefined
  reload: () => void
  setData: (next: T) => void
}

/** 轻量数据加载：首帧加载态 + 手动重载，卸载后丢弃结果。 */
export function useAsync<T>(loader: () => Promise<T>, deps: unknown[] = []): AsyncState<T> {
  const [data, setData] = useState<T | undefined>(undefined)
  const [loading, setLoading] = useState(true)
  const [error, setError] = useState<Error | undefined>(undefined)
  const [tick, setTick] = useState(0)
  const alive = useRef(true)
  const loaderRef = useRef(loader)
  loaderRef.current = loader

  useEffect(() => {
    alive.current = true
    return () => {
      alive.current = false
    }
  }, [])

  // Core 由离线转为在线时自动重新拉取：界面往往先于 Core 就绪，
  // 首次请求会失败，没有这一步就只能靠用户手动点“刷新”。
  useEffect(() => onBackendReady(() => setTick((n) => n + 1)), [])

  useEffect(() => {
    let current = true
    setLoading(true)
    loaderRef
      .current()
      .then((value) => {
        if (!current) return
        setData(value)
        setError(undefined)
      })
      .catch((err: unknown) => {
        if (!current) return
        setError(err instanceof Error ? err : new Error(String(err)))
      })
      .finally(() => {
        if (current) setLoading(false)
      })
    return () => {
      current = false
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [...deps, tick])

  const reload = useCallback(() => setTick((n) => n + 1), [])

  return { data, loading, error, reload, setData }
}
