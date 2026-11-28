import { Stack } from 'expo-router';
import { StatusBar } from 'expo-status-bar';

import { DevicesProvider } from '@/context/DevicesContext';
import { colors } from '@/theme';

export default function RootLayout() {
  return (
    <DevicesProvider>
      <StatusBar style="auto" />
      <Stack
        screenOptions={{
          headerTintColor: colors.primary,
          headerTitleStyle: { color: colors.text },
          contentStyle: { backgroundColor: colors.background },
        }}
      >
        <Stack.Screen name="index" options={{ headerShown: false }} />
        <Stack.Screen name="devices/add" options={{ title: 'Add Device' }} />
        <Stack.Screen name="device/[id]/index" options={{ title: 'Device Control' }} />
        <Stack.Screen name="device/[id]/timers" options={{ title: 'Timers' }} />
        <Stack.Screen name="device/[id]/new-timer" options={{ title: 'New Timer' }} />
        <Stack.Screen name="device/[id]/info" options={{ title: 'Device Info' }} />
      </Stack>
    </DevicesProvider>
  );
}
