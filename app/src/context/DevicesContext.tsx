import { createContext, useCallback, useContext, useEffect, useMemo, useState } from 'react';
import type { ReactNode } from 'react';

import { DeviceClient } from '@/api/client';
import * as store from '@/storage/devices';
import type { SavedDevice } from '@/storage/devices';
import { newId } from '@/utils/time';

interface DevicesContextValue {
  loaded: boolean;
  devices: SavedDevice[];
  addDevice: (d: { name: string; host: string; apiKey: string }) => Promise<SavedDevice>;
  updateDevice: (id: string, d: { name: string; host: string; apiKey: string }) => Promise<void>;
  removeDevice: (id: string) => Promise<void>;
  getClient: (id: string) => Promise<DeviceClient | null>;
  getApiKey: (id: string) => Promise<string>;
}

const DevicesContext = createContext<DevicesContextValue | null>(null);

export function DevicesProvider({ children }: { children: ReactNode }) {
  const [devices, setDevices] = useState<SavedDevice[]>([]);
  const [loaded, setLoaded] = useState(false);

  useEffect(() => {
    store
      .loadDevices()
      .then(setDevices)
      .finally(() => setLoaded(true));
  }, []);

  const persist = useCallback(async (list: SavedDevice[]) => {
    setDevices(list);
    await store.saveDevices(list);
  }, []);

  const addDevice = useCallback<DevicesContextValue['addDevice']>(
    async ({ name, host, apiKey }) => {
      const device = { id: newId(), name, host };
      await store.setApiKey(device.id, apiKey);
      await persist([...devices, device]);
      return device;
    },
    [devices, persist],
  );

  const updateDevice = useCallback<DevicesContextValue['updateDevice']>(
    async (id, { name, host, apiKey }) => {
      await store.setApiKey(id, apiKey);
      await persist(devices.map((d) => (d.id === id ? { ...d, name, host } : d)));
    },
    [devices, persist],
  );

  const removeDevice = useCallback(
    async (id: string) => {
      await store.deleteApiKey(id);
      await persist(devices.filter((d) => d.id !== id));
    },
    [devices, persist],
  );

  const getClient = useCallback(
    async (id: string) => {
      const d = devices.find((x) => x.id === id);
      if (!d) return null;
      return new DeviceClient({ host: d.host, apiKey: await store.getApiKey(id) });
    },
    [devices],
  );

  const value = useMemo(
    () => ({
      loaded,
      devices,
      addDevice,
      updateDevice,
      removeDevice,
      getClient,
      getApiKey: store.getApiKey,
    }),
    [loaded, devices, addDevice, updateDevice, removeDevice, getClient],
  );

  return <DevicesContext.Provider value={value}>{children}</DevicesContext.Provider>;
}

export function useDevices(): DevicesContextValue {
  const ctx = useContext(DevicesContext);
  if (!ctx) throw new Error('useDevices must be used inside <DevicesProvider>');
  return ctx;
}

export function useDevice(id: string | undefined): SavedDevice | undefined {
  const { devices } = useDevices();
  return devices.find((d) => d.id === id);
}
