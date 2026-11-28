import { useFocusEffect } from 'expo-router';
import { useCallback, useEffect, useRef, useState } from 'react';
import { AppState } from 'react-native';

import { ApiError } from '@/api/client';

interface PollingResult<T> {
  data: T | null;
  error: ApiError | null;
  loading: boolean;
  refresh: () => Promise<void>;
}

/**
 * Calls `fetcher` immediately and then every `intervalMs` while the screen is
 * focused AND the app is in the foreground. Pauses otherwise to save battery.
 */
export function usePolling<T>(
  fetcher: (() => Promise<T>) | null,
  intervalMs: number,
): PollingResult<T> {
  const [data, setData] = useState<T | null>(null);
  const [error, setError] = useState<ApiError | null>(null);
  const [loading, setLoading] = useState(true);
  const appActive = useRef(AppState.currentState === 'active');

  const refresh = useCallback(async () => {
    if (!fetcher) return;
    try {
      const result = await fetcher();
      setData(result);
      setError(null);
    } catch (e) {
      setError(e instanceof ApiError ? e : new ApiError('server', String(e)));
    } finally {
      setLoading(false);
    }
  }, [fetcher]);

  useEffect(() => {
    const sub = AppState.addEventListener('change', (s) => {
      appActive.current = s === 'active';
      if (appActive.current) void refresh();
    });
    return () => sub.remove();
  }, [refresh]);

  useFocusEffect(
    useCallback(() => {
      void refresh();
      const id = setInterval(() => {
        if (appActive.current) void refresh();
      }, intervalMs);
      return () => clearInterval(id);
    }, [refresh, intervalMs]),
  );

  return { data, error, loading, refresh };
}
