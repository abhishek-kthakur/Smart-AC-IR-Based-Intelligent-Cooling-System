import { useEffect, useState } from 'react';

import type { DeviceClient } from '@/api/client';
import { useDevices } from '@/context/DevicesContext';

/** Resolves the API client for a saved device (API key comes from SecureStore). */
export function useDeviceClient(deviceId: string | undefined): DeviceClient | null {
  const { getClient } = useDevices();
  const [client, setClient] = useState<DeviceClient | null>(null);

  useEffect(() => {
    let cancelled = false;
    if (!deviceId) return;
    getClient(deviceId).then((c) => {
      if (!cancelled) setClient(c);
    });
    return () => {
      cancelled = true;
    };
  }, [deviceId, getClient]);

  return client;
}
