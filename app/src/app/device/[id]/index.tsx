import { MaterialCommunityIcons } from '@expo/vector-icons';
import { Stack, router, useLocalSearchParams } from 'expo-router';
import { useCallback, useMemo, useState } from 'react';
import { Alert, Modal, Pressable, ScrollView, StyleSheet, Text, View } from 'react-native';

import { describeError } from '@/api/client';
import { IrCodes } from '@/api/types';
import { Banner, Button, Card, Choice, SectionTitle, Stepper } from '@/components/ui';
import { useDevice } from '@/context/DevicesContext';
import { useDeviceClient } from '@/hooks/useDeviceClient';
import { usePolling } from '@/hooks/usePolling';
import { colors, radius, spacing } from '@/theme';

const POLL_INTERVAL_MS = 5000;
const TEMPS = Array.from({ length: 15 }, (_, i) => 16 + i); // 16..30

type Mode = 'cool' | 'fan' | 'dry' | 'auto';
type Fan = 'low' | 'mid' | 'high';

const MODES: { key: Mode; label: string; icon: 'snowflake' | 'fan' | 'water-off' | 'autorenew' }[] =
  [
    { key: 'cool', label: 'Cool', icon: 'snowflake' },
    { key: 'fan', label: 'Fan', icon: 'fan' },
    { key: 'dry', label: 'Dry', icon: 'water-off' },
    { key: 'auto', label: 'Auto', icon: 'autorenew' },
  ];
const FANS: { key: Fan; label: string; icon: 'fan-speed-1' | 'fan-speed-2' | 'fan-speed-3' }[] = [
  { key: 'low', label: 'Low', icon: 'fan-speed-1' },
  { key: 'mid', label: 'Mid', icon: 'fan-speed-2' },
  { key: 'high', label: 'High', icon: 'fan-speed-3' },
];

export default function DeviceControlScreen() {
  const { id } = useLocalSearchParams<{ id: string }>();
  const device = useDevice(id);
  const client = useDeviceClient(id);

  const fetchStatus = useMemo(() => (client ? () => client.status() : null), [client]);
  const { data: status, error, refresh } = usePolling(fetchStatus, POLL_INTERVAL_MS);

  const [tab, setTab] = useState<'manual' | 'auto'>('manual');
  const [mode, setMode] = useState<Mode | null>(null);
  const [fan, setFan] = useState<Fan | null>(null);
  const [swing, setSwing] = useState<boolean | null>(null);
  const [temp, setTemp] = useState<number | null>(null);
  const [tempModal, setTempModal] = useState(false);
  const [sending, setSending] = useState<string | null>(null);

  const [threshold, setThreshold] = useState(28);
  const [target, setTarget] = useState(22);
  const [autoSynced, setAutoSynced] = useState(false);

  // Take the auto settings from the device the first time status arrives
  // (state adjusted during render, as recommended by React instead of an effect).
  if (status && !autoSynced) {
    setAutoSynced(true);
    setThreshold(Math.round(status.auto.threshold));
    setTarget(status.auto.target);
    setTab(status.auto.enabled ? 'auto' : 'manual');
  }

  const codes = useMemo(() => new Set(status?.ir.codes ?? []), [status]);
  const has = useCallback((c: string) => codes.has(c), [codes]);

  const send = useCallback(
    async (code: string): Promise<boolean> => {
      if (!client) return false;
      setSending(code);
      try {
        await client.sendIr(code);
        return true;
      } catch (e) {
        Alert.alert('Could not send', describeError(e));
        return false;
      } finally {
        setSending(null);
      }
    },
    [client],
  );

  const updateAuto = useCallback(
    async (patch: { enabled?: boolean; threshold?: number; target?: number }) => {
      if (!client) return;
      try {
        await client.updateAuto(patch);
        void refresh();
      } catch (e) {
        Alert.alert('Could not update auto mode', describeError(e));
      }
    },
    [client, refresh],
  );

  if (!device) {
    return <Banner kind="error" message="This device no longer exists." />;
  }

  const online = !!status && !error;
  const t = status?.sensor.temperatureC;
  const h = status?.sensor.humidityPct;

  return (
    <ScrollView contentContainerStyle={styles.container}>
      <Stack.Screen
        options={{
          title: device.name,
          headerRight: () => (
            <View style={styles.headerIcons}>
              <Pressable
                accessibilityLabel="Timers"
                onPress={() => router.push({ pathname: '/device/[id]/timers', params: { id } })}
              >
                <MaterialCommunityIcons name="alarm" size={24} color={colors.primary} />
              </Pressable>
              <Pressable
                accessibilityLabel="Device info"
                onPress={() => router.push({ pathname: '/device/[id]/info', params: { id } })}
              >
                <MaterialCommunityIcons
                  name="information-outline"
                  size={24}
                  color={colors.primary}
                />
              </Pressable>
            </View>
          ),
        }}
      />

      {error && <Banner kind="error" message={describeError(error)} />}

      <Card>
        <Text style={styles.cardTitle}>Live Environment</Text>
        <Text style={[styles.online, { color: online ? colors.success : colors.danger }]}>
          {online ? 'Device Online' : 'Device Offline'}
        </Text>
        <View style={styles.envRow}>
          <View style={styles.envItem}>
            <MaterialCommunityIcons name="thermometer" size={30} color={colors.danger} />
            <Text style={styles.envValue}>{t != null ? `${t.toFixed(1)}°C` : '--'}</Text>
            <Text style={styles.envLabel}>Temperature</Text>
          </View>
          <View style={styles.envItem}>
            <MaterialCommunityIcons name="water-percent" size={30} color={colors.primary} />
            <Text style={styles.envValue}>{h != null ? `${Math.round(h)}%` : '--'}</Text>
            <Text style={styles.envLabel}>Humidity</Text>
          </View>
        </View>
        {status && !status.sensor.healthy && (
          <Banner kind="warning" message="Sensor not responding. Check the DHT11 wiring." />
        )}
      </Card>

      <View style={styles.powerRow}>
        <Button
          title="Power ON"
          icon="power"
          color={colors.success}
          style={{ flex: 1 }}
          loading={sending === IrCodes.powerOn}
          disabled={!online || !has(IrCodes.powerOn)}
          onPress={() => void send(IrCodes.powerOn)}
        />
        <Button
          title="Power OFF"
          icon="power"
          color={colors.danger}
          style={{ flex: 1 }}
          loading={sending === IrCodes.powerOff}
          disabled={!online || !has(IrCodes.powerOff)}
          onPress={() => void send(IrCodes.powerOff)}
        />
      </View>

      <View style={styles.segment}>
        {(['manual', 'auto'] as const).map((k) => (
          <Pressable
            key={k}
            accessibilityRole="tab"
            accessibilityState={{ selected: tab === k }}
            style={[styles.segBtn, tab === k && styles.segActive]}
            onPress={() => {
              setTab(k);
              void updateAuto({ enabled: k === 'auto' });
            }}
          >
            <MaterialCommunityIcons
              name={k === 'auto' ? 'robot' : 'hand-back-right'}
              size={18}
              color={tab === k ? colors.white : colors.text}
            />
            <Text style={[styles.segText, tab === k && { color: colors.white }]}>
              {k === 'auto' ? 'Automatic' : 'Manual'}
            </Text>
          </Pressable>
        ))}
      </View>

      {tab === 'manual' ? (
        <Card>
          <Pressable
            style={styles.tempBtn}
            accessibilityRole="button"
            onPress={() => setTempModal(true)}
            disabled={!online}
          >
            <MaterialCommunityIcons name="thermometer" size={20} color={colors.text} />
            <Text style={styles.tempBtnText}>
              Set Temperature{temp != null ? `: ${temp}°C` : ''}
            </Text>
          </Pressable>

          <SectionTitle>Mode</SectionTitle>
          <View style={styles.choiceRow}>
            {MODES.map((m) => (
              <Choice
                key={m.key}
                label={m.label}
                icon={m.icon}
                active={mode === m.key}
                disabled={!online || !has(IrCodes.mode(m.key))}
                onPress={async () => (await send(IrCodes.mode(m.key))) && setMode(m.key)}
              />
            ))}
          </View>

          <SectionTitle>Fan Speed</SectionTitle>
          <View style={styles.choiceRow}>
            {FANS.map((f) => (
              <Choice
                key={f.key}
                label={f.label}
                icon={f.icon}
                active={fan === f.key}
                disabled={!online || !has(IrCodes.fan(f.key))}
                onPress={async () => (await send(IrCodes.fan(f.key))) && setFan(f.key)}
              />
            ))}
          </View>

          <SectionTitle>Swing</SectionTitle>
          <View style={styles.choiceRow}>
            <Choice
              label="On"
              icon="arrow-up-down"
              active={swing === true}
              disabled={!online || !has(IrCodes.swingOn)}
              onPress={async () => (await send(IrCodes.swingOn)) && setSwing(true)}
            />
            <Choice
              label="Off"
              icon="arrow-collapse-vertical"
              active={swing === false}
              disabled={!online || !has(IrCodes.swingOff)}
              onPress={async () => (await send(IrCodes.swingOff)) && setSwing(false)}
            />
          </View>
          <Text style={styles.note}>
            Greyed-out buttons have no IR code on the device yet. Capture them with the Uno tool.
          </Text>
        </Card>
      ) : (
        <Card>
          <Text style={styles.cardTitle}>Automatic Cooling</Text>
          <Text style={styles.note}>
            The device checks the room every second. When it goes above the threshold, it sets the
            AC to the target. This keeps working when your phone is off.
          </Text>
          <Stepper
            label="Threshold"
            value={threshold}
            min={20}
            max={40}
            onChange={(v) => {
              setThreshold(v);
              void updateAuto({ threshold: v });
            }}
          />
          <Stepper
            label="Set AC to"
            value={target}
            min={16}
            max={30}
            onChange={(v) => {
              setTarget(v);
              void updateAuto({ target: v });
            }}
          />
          {status && (
            <Text style={styles.autoState}>
              Status: {status.auto.state?.replace('_', ' ') ?? '—'}
            </Text>
          )}
          {status && status.auto.targetCodeAvailable === false && (
            <Banner
              kind="warning"
              message={`No "${IrCodes.temperature(target)}" code on the device, so it will only send Power ON. Capture that temperature to fix this.`}
            />
          )}
        </Card>
      )}

      <Modal
        visible={tempModal}
        transparent
        animationType="fade"
        onRequestClose={() => setTempModal(false)}
      >
        <Pressable style={styles.modalBg} onPress={() => setTempModal(false)}>
          <View style={styles.modal}>
            <Text style={styles.cardTitle}>Choose temperature</Text>
            <View style={styles.tempGrid}>
              {TEMPS.map((c) => {
                const available = has(IrCodes.temperature(c));
                return (
                  <Pressable
                    key={c}
                    disabled={!available}
                    accessibilityLabel={`${c} degrees${available ? '' : ', not available'}`}
                    style={[
                      styles.tempCell,
                      temp === c && styles.tempCellActive,
                      !available && { opacity: 0.35 },
                    ]}
                    onPress={async () => {
                      setTempModal(false);
                      if (await send(IrCodes.temperature(c))) setTemp(c);
                    }}
                  >
                    <Text
                      style={{ color: temp === c ? colors.white : colors.text, fontWeight: '700' }}
                    >
                      {c}°
                    </Text>
                  </Pressable>
                );
              })}
            </View>
            {!TEMPS.some((c) => has(IrCodes.temperature(c))) && (
              <Banner
                kind="info"
                message="No temperature codes captured yet (temp_16 … temp_30)."
              />
            )}
          </View>
        </Pressable>
      </Modal>
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  container: { padding: spacing.lg, paddingBottom: 48 },
  headerIcons: { flexDirection: 'row', gap: spacing.lg },
  cardTitle: { fontSize: 17, color: colors.text, textAlign: 'center', fontWeight: '700' },
  online: { textAlign: 'center', fontWeight: '700', marginTop: spacing.xs, fontSize: 12 },
  envRow: { flexDirection: 'row', justifyContent: 'space-around', marginTop: spacing.lg },
  envItem: { alignItems: 'center' },
  envValue: { fontSize: 24, fontWeight: '800', color: colors.text, marginTop: 6 },
  envLabel: { color: colors.muted, fontSize: 12 },
  powerRow: { flexDirection: 'row', gap: spacing.sm, marginVertical: spacing.sm },
  segment: {
    flexDirection: 'row',
    backgroundColor: '#DDE3EA',
    borderRadius: radius.pill,
    padding: 4,
    marginVertical: spacing.sm,
  },
  segBtn: {
    flex: 1,
    flexDirection: 'row',
    justifyContent: 'center',
    alignItems: 'center',
    gap: 6,
    paddingVertical: 10,
    borderRadius: radius.pill,
  },
  segActive: { backgroundColor: colors.primary },
  segText: { fontWeight: '600', color: colors.text },
  tempBtn: {
    flexDirection: 'row',
    justifyContent: 'center',
    alignItems: 'center',
    gap: spacing.sm,
    borderWidth: 1,
    borderColor: colors.border,
    borderRadius: radius.md,
    padding: spacing.lg,
  },
  tempBtnText: { fontSize: 15, color: colors.text, fontWeight: '600' },
  choiceRow: { flexDirection: 'row' },
  note: { color: colors.muted, fontSize: 12, textAlign: 'center', marginTop: spacing.md },
  autoState: {
    textAlign: 'center',
    marginTop: spacing.md,
    color: colors.primaryDark,
    fontStyle: 'italic',
    textTransform: 'capitalize',
  },
  modalBg: {
    flex: 1,
    backgroundColor: 'rgba(0,0,0,0.4)',
    justifyContent: 'center',
    padding: spacing.xl,
  },
  modal: { backgroundColor: colors.card, borderRadius: radius.lg, padding: spacing.lg },
  tempGrid: {
    flexDirection: 'row',
    flexWrap: 'wrap',
    justifyContent: 'center',
    marginTop: spacing.md,
  },
  tempCell: {
    width: 56,
    paddingVertical: 10,
    margin: 4,
    borderRadius: radius.sm,
    borderWidth: 1,
    borderColor: colors.border,
    alignItems: 'center',
  },
  tempCellActive: { backgroundColor: colors.primary, borderColor: colors.primary },
});
