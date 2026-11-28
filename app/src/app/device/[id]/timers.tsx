import { MaterialCommunityIcons } from '@expo/vector-icons';
import { router, useFocusEffect, useLocalSearchParams } from 'expo-router';
import { useCallback, useState } from 'react';
import { Alert, FlatList, Pressable, StyleSheet, Switch, Text, View } from 'react-native';

import { describeError } from '@/api/client';
import type { Schedule } from '@/api/types';
import { Banner, Button } from '@/components/ui';
import { useDeviceClient } from '@/hooks/useDeviceClient';
import { colors, radius, spacing } from '@/theme';
import { describeDays, formatTime12 } from '@/utils/time';

export default function TimersScreen() {
  const { id } = useLocalSearchParams<{ id: string }>();
  const client = useDeviceClient(id);
  const [list, setList] = useState<Schedule[] | null>(null);
  const [error, setError] = useState<string | null>(null);

  const load = useCallback(async () => {
    if (!client) return;
    try {
      setList(await client.getSchedules());
      setError(null);
    } catch (e) {
      setError(describeError(e));
    }
  }, [client]);

  useFocusEffect(
    useCallback(() => {
      void load();
    }, [load]),
  );

  // Optimistic update with rollback on failure.
  const save = async (next: Schedule[]) => {
    if (!client || !list) return;
    const prev = list;
    setList(next);
    try {
      setList(await client.putSchedules(next));
    } catch (e) {
      setList(prev);
      Alert.alert('Could not save', describeError(e));
    }
  };

  const remove = (s: Schedule) =>
    Alert.alert('Delete timer?', `${formatTime12(s.hour, s.minute)} · ${s.action.toUpperCase()}`, [
      { text: 'Cancel', style: 'cancel' },
      {
        text: 'Delete',
        style: 'destructive',
        onPress: () => void save((list ?? []).filter((x) => x.id !== s.id)),
      },
    ]);

  const sorted = [...(list ?? [])].sort(
    (a, b) => a.hour * 60 + a.minute - (b.hour * 60 + b.minute),
  );

  return (
    <View style={styles.container}>
      <Text style={styles.note}>
        Timers are stored on the device and run on its clock, so they fire even if your phone is
        off.
      </Text>
      <View style={styles.btnRow}>
        <Button
          title="Add ON Timer"
          icon="power"
          style={{ flex: 1 }}
          disabled={!list}
          onPress={() =>
            router.push({ pathname: '/device/[id]/new-timer', params: { id, action: 'on' } })
          }
        />
        <Button
          title="Add OFF Timer"
          icon="power-off"
          color={colors.danger}
          style={{ flex: 1 }}
          disabled={!list}
          onPress={() =>
            router.push({ pathname: '/device/[id]/new-timer', params: { id, action: 'off' } })
          }
        />
      </View>

      {error && <Banner kind="error" message={error} />}

      <FlatList
        data={sorted}
        keyExtractor={(s) => s.id}
        ListEmptyComponent={list ? <Text style={styles.empty}>No timers yet.</Text> : undefined}
        renderItem={({ item }) => {
          const accent = item.action === 'on' ? colors.primary : colors.danger;
          return (
            <View style={[styles.card, { borderLeftColor: accent }]}>
              <View style={styles.row}>
                <Text style={[styles.time, { color: accent }]}>
                  {formatTime12(item.hour, item.minute)}
                </Text>
                <Switch
                  accessibilityLabel="Enabled"
                  value={item.enabled}
                  onValueChange={(v) =>
                    void save(
                      (list ?? []).map((x) => (x.id === item.id ? { ...x, enabled: v } : x)),
                    )
                  }
                />
              </View>
              <Text style={styles.type}>Turn {item.action.toUpperCase()}</Text>
              <Text style={styles.days}>{describeDays(item.days)}</Text>
              <View style={styles.row}>
                {item.action === 'on' && item.temperature > 0 ? (
                  <View style={styles.tag}>
                    <MaterialCommunityIcons name="thermometer" size={14} color={colors.warning} />
                    <Text style={styles.tagText}>Set to {item.temperature}°C</Text>
                  </View>
                ) : (
                  <View />
                )}
                <Pressable accessibilityLabel="Delete timer" onPress={() => remove(item)}>
                  <MaterialCommunityIcons name="trash-can" size={22} color={colors.danger} />
                </Pressable>
              </View>
            </View>
          );
        }}
      />
    </View>
  );
}

const styles = StyleSheet.create({
  container: { flex: 1, padding: spacing.lg },
  note: { color: colors.muted, fontSize: 12, textAlign: 'center' },
  btnRow: { flexDirection: 'row', gap: spacing.sm, marginVertical: spacing.lg },
  empty: { textAlign: 'center', color: colors.muted, marginTop: spacing.xl },
  card: {
    backgroundColor: colors.card,
    borderRadius: radius.md,
    padding: spacing.lg,
    marginBottom: spacing.md,
    borderLeftWidth: 4,
    elevation: 2,
  },
  row: { flexDirection: 'row', justifyContent: 'space-between', alignItems: 'center' },
  time: { fontSize: 26, fontWeight: '800' },
  type: { color: colors.muted, fontStyle: 'italic', marginTop: 2 },
  days: { color: colors.primaryDark, marginTop: spacing.xs, marginBottom: spacing.sm },
  tag: {
    flexDirection: 'row',
    alignItems: 'center',
    gap: 4,
    backgroundColor: '#FEF5E7',
    paddingHorizontal: spacing.sm,
    paddingVertical: 4,
    borderRadius: 6,
  },
  tagText: { color: colors.warning, fontSize: 12 },
});
