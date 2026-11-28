// Device list in AsyncStorage; API keys in the OS keystore (SecureStore).
import AsyncStorage from '@react-native-async-storage/async-storage';
import * as SecureStore from 'expo-secure-store';

export interface SavedDevice {
  id: string;
  name: string;
  host: string;
}

const DEVICES_KEY = 'smartac.devices.v2';
const keyName = (id: string) => `smartac_apikey_${id}`;

export async function loadDevices(): Promise<SavedDevice[]> {
  const raw = await AsyncStorage.getItem(DEVICES_KEY);
  if (!raw) return [];
  try {
    const parsed = JSON.parse(raw) as unknown;
    return Array.isArray(parsed) ? (parsed as SavedDevice[]) : [];
  } catch {
    return [];
  }
}

export async function saveDevices(list: SavedDevice[]): Promise<void> {
  await AsyncStorage.setItem(DEVICES_KEY, JSON.stringify(list));
}

export async function getApiKey(id: string): Promise<string> {
  return (await SecureStore.getItemAsync(keyName(id))) ?? '';
}

export async function setApiKey(id: string, key: string): Promise<void> {
  await SecureStore.setItemAsync(keyName(id), key);
}

export async function deleteApiKey(id: string): Promise<void> {
  await SecureStore.deleteItemAsync(keyName(id));
}
