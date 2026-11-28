import { MaterialCommunityIcons } from '@expo/vector-icons';
import { router } from 'expo-router';
import { useCallback, useEffect, useState } from 'react';
import { Alert, FlatList, Pressable, StyleSheet, Text, View } from 'react-native';
import { SafeAreaView } from 'react-native-safe-area-context';

import { DeviceClient } from '@/api/client';
import { useDevices } from '@/context/DevicesContext';
import type { SavedDevice } from '@/storage/devices';
import { colors, radius, spacing } from '@/theme';

type Reachability = 'checking' | 'online' | 'offline';

function DeviceRow({ device, onLongPress }: { device: SavedDevice; onLongPress: () => void }) {
  const [state, setState] = useState<Reachability>('checking');

  useEffect(() => {
    let cancelled = false;
    new DeviceClient({ host: device.host, apiKey: '', timeoutMs: 3000 })
      .health()
      .then(() => !cancelled && setState('online'))
      .catch(() => !cancelled && setState('offline'));
    return () => {
      cancelled = true;
    };
  }, [device.host]);

  const dot =
    state === 'online' ? colors.success : state === 'offline' ? colors.danger : colors.navyMuted;

  return (
    <Pressable
      style={styles.row}
      accessibilityRole="button"
      accessibilityLabel={`${device.name}, ${state}`}
      onPress={() => router.push({ pathname: '/device/[id]', params: { id: device.id } })}
      onLongPress={onLongPress}
    >
      <MaterialCommunityIcons name="snowflake" size={24} color={colors.primary} />
      <View style={styles.rowText}>
        <Text style={styles.rowName}>{device.name}</Text>
        <View style={styles.statusLine}>
          <View style={[styles.dot, { backgroundColor: dot }]} />
          <Text style={styles.rowSub}>
            {state === 'checking' ? 'Checking…' : state === 'online' ? 'Online' : 'Offline'} ·{' '}
            {device.host}
          </Text>
        </View>
      </View>
      <MaterialCommunityIcons name="chevron-right" size={22} color={colors.white} />
    </Pressable>
  );
}

export default function HomeScreen() {
  const { devices, loaded, removeDevice } = useDevices();

  const manage = useCallback(
    (d: SavedDevice) =>
      Alert.alert(d.name, undefined, [
        {
          text: 'Edit',
          onPress: () => router.push({ pathname: '/devices/add', params: { id: d.id } }),
        },
        {
          text: 'Remove',
          style: 'destructive',
          onPress: () =>
            Alert.alert('Remove device?', `"${d.name}" will be removed from this phone.`, [
              { text: 'Cancel', style: 'cancel' },
              { text: 'Remove', style: 'destructive', onPress: () => void removeDevice(d.id) },
            ]),
        },
        { text: 'Cancel', style: 'cancel' },
      ]),
    [removeDevice],
  );

  return (
    <SafeAreaView style={styles.container}>
      <View style={styles.header}>
        <View>
          <Text style={styles.title}>Smart AC</Text>
          <Text style={styles.subtitle}>IR based intelligent cooling</Text>
        </View>
        <MaterialCommunityIcons name="air-conditioner" size={34} color={colors.white} />
      </View>

      <FlatList
        data={devices}
        keyExtractor={(d) => d.id}
        contentContainerStyle={{ padding: spacing.lg, paddingTop: 0 }}
        ListHeaderComponent={
          <View style={styles.hero}>
            <MaterialCommunityIcons name="snowflake-thermometer" size={48} color={colors.primary} />
            <Text style={styles.heroTitle}>Smart AC Control Hub</Text>
            <Text style={styles.heroText}>
              Control your AC over Wi-Fi, watch the room live, set automatic cooling and ON/OFF
              timers. Long-press a device to edit it.
            </Text>
          </View>
        }
        ListEmptyComponent={
          loaded ? <Text style={styles.empty}>No devices yet. Add your first one.</Text> : undefined
        }
        renderItem={({ item }) => <DeviceRow device={item} onLongPress={() => manage(item)} />}
        ListFooterComponent={
          <Pressable
            style={styles.addBtn}
            accessibilityRole="button"
            onPress={() => router.push('/devices/add')}
          >
            <MaterialCommunityIcons name="plus" size={20} color={colors.white} />
            <Text style={styles.addText}>Add Device</Text>
          </Pressable>
        }
      />
    </SafeAreaView>
  );
}

const styles = StyleSheet.create({
  container: { flex: 1, backgroundColor: colors.navy },
  header: {
    flexDirection: 'row',
    justifyContent: 'space-between',
    alignItems: 'center',
    padding: spacing.lg,
    paddingTop: spacing.xl,
  },
  title: { color: colors.white, fontSize: 28, fontWeight: '800' },
  subtitle: { color: colors.navyMuted, fontSize: 13 },
  hero: {
    backgroundColor: colors.navyCard,
    borderRadius: radius.lg,
    padding: spacing.lg,
    alignItems: 'center',
    marginBottom: spacing.lg,
  },
  heroTitle: { color: colors.white, fontSize: 17, fontWeight: '700', marginTop: spacing.sm },
  heroText: { color: colors.navyMuted, fontSize: 13, textAlign: 'center', marginTop: spacing.xs },
  empty: { color: colors.navyMuted, textAlign: 'center', marginVertical: spacing.xl },
  row: {
    flexDirection: 'row',
    alignItems: 'center',
    backgroundColor: colors.navyCard,
    borderRadius: radius.md,
    padding: spacing.lg,
    marginBottom: spacing.sm,
  },
  rowText: { flex: 1, marginLeft: spacing.md },
  rowName: { color: colors.white, fontSize: 16, fontWeight: '700' },
  statusLine: { flexDirection: 'row', alignItems: 'center', marginTop: 2 },
  dot: { width: 8, height: 8, borderRadius: 4, marginRight: 6 },
  rowSub: { color: colors.navyMuted, fontSize: 12 },
  addBtn: {
    flexDirection: 'row',
    justifyContent: 'center',
    alignItems: 'center',
    gap: spacing.sm,
    backgroundColor: '#4A5D78',
    borderRadius: radius.md,
    padding: spacing.lg,
    marginTop: spacing.sm,
  },
  addText: { color: colors.white, fontWeight: '700', fontSize: 15 },
});
