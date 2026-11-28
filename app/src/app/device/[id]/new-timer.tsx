import DateTimePicker from '@react-native-community/datetimepicker';
import { Stack, router, useLocalSearchParams } from 'expo-router';
import { useState } from 'react';
import { Alert, Platform, Pressable, ScrollView, StyleSheet, Text, View } from 'react-native';

import { describeError } from '@/api/client';
import type { ScheduleAction } from '@/api/types';
import { Button } from '@/components/ui';
import { useDeviceClient } from '@/hooks/useDeviceClient';
import { colors, radius, spacing } from '@/theme';
import { DAY_NAMES, formatTime12, newId } from '@/utils/time';

const TEMP_OPTIONS = [0, 18, 20, 22, 24, 26] as const; // 0 = keep current

export default function NewTimerScreen() {
  const { id, action: actionParam } = useLocalSearchParams<{ id: string; action?: string }>();
  const action: ScheduleAction = actionParam === 'off' ? 'off' : 'on';
  const client = useDeviceClient(id);

  const [time, setTime] = useState(() => new Date());
  const [showPicker, setShowPicker] = useState(Platform.OS === 'ios');
  const [days, setDays] = useState<number[]>([0, 1, 2, 3, 4, 5, 6]);
  const [temperature, setTemperature] = useState<number>(0);
  const [saving, setSaving] = useState(false);

  const accent = action === 'on' ? colors.primary : colors.danger;
  const toggleDay = (d: number) =>
    setDays((cur) => (cur.includes(d) ? cur.filter((x) => x !== d) : [...cur, d].sort()));

  const save = async () => {
    if (!client) return;
    setSaving(true);
    try {
      // Read-modify-write so timers created from another phone are kept.
      const existing = await client.getSchedules();
      await client.putSchedules([
        ...existing,
        {
          id: newId(),
          action,
          hour: time.getHours(),
          minute: time.getMinutes(),
          days,
          temperature: action === 'on' ? temperature : 0,
          enabled: true,
        },
      ]);
      router.back();
    } catch (e) {
      Alert.alert('Could not save timer', describeError(e));
    } finally {
      setSaving(false);
    }
  };

  return (
    <ScrollView contentContainerStyle={styles.container}>
      <Stack.Screen options={{ title: action === 'on' ? 'New ON Timer' : 'New OFF Timer' }} />

      <Pressable
        style={styles.timeBox}
        accessibilityRole="button"
        onPress={() => setShowPicker(true)}
      >
        <Text style={[styles.time, { color: accent }]}>
          {formatTime12(time.getHours(), time.getMinutes())}
        </Text>
        {Platform.OS !== 'ios' && <Text style={styles.hint}>Tap to change</Text>}
      </Pressable>
      {showPicker && (
        <DateTimePicker
          value={time}
          mode="time"
          display={Platform.OS === 'ios' ? 'spinner' : 'default'}
          onChange={(_e, d) => {
            if (Platform.OS === 'android') setShowPicker(false);
            if (d) setTime(d);
          }}
        />
      )}

      <Text style={styles.label}>Repeat on</Text>
      <View style={styles.pills}>
        {DAY_NAMES.map((n, i) => {
          const on = days.includes(i);
          return (
            <Pressable
              key={n}
              accessibilityRole="checkbox"
              accessibilityState={{ checked: on }}
              onPress={() => toggleDay(i)}
              style={[styles.pill, on && { backgroundColor: accent, borderColor: accent }]}
            >
              <Text style={{ color: on ? colors.white : colors.text, fontSize: 13 }}>{n}</Text>
            </Pressable>
          );
        })}
      </View>

      {action === 'on' && (
        <>
          <Text style={styles.label}>Set AC temperature</Text>
          <View style={styles.pills}>
            {TEMP_OPTIONS.map((t) => (
              <Pressable
                key={t}
                accessibilityRole="radio"
                accessibilityState={{ selected: temperature === t }}
                onPress={() => setTemperature(t)}
                style={[
                  styles.pill,
                  temperature === t && { backgroundColor: accent, borderColor: accent },
                ]}
              >
                <Text
                  style={{ color: temperature === t ? colors.white : colors.text, fontSize: 13 }}
                >
                  {t === 0 ? 'Keep' : `${t}°`}
                </Text>
              </Pressable>
            ))}
          </View>
        </>
      )}

      <Button
        title="Save Timer"
        color={accent}
        loading={saving}
        disabled={days.length === 0 || !client}
        onPress={save}
        style={{ marginTop: spacing.xl }}
      />
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: { padding: spacing.xl },
  timeBox: {
    backgroundColor: colors.card,
    borderRadius: radius.lg,
    padding: spacing.xl,
    alignItems: 'center',
  },
  time: { fontSize: 42, fontWeight: '800' },
  hint: { color: colors.muted, marginTop: spacing.xs },
  label: { color: colors.text, fontWeight: '600', marginTop: spacing.xl, marginBottom: spacing.sm },
  pills: { flexDirection: 'row', flexWrap: 'wrap' },
  pill: {
    borderWidth: 1,
    borderColor: colors.border,
    borderRadius: radius.pill,
    paddingVertical: spacing.sm,
    paddingHorizontal: spacing.md,
    margin: 3,
    backgroundColor: colors.card,
  },
});
