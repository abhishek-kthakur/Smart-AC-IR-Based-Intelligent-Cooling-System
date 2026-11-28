import { useLocalSearchParams } from 'expo-router';
import { useMemo } from 'react';
import { Alert, ScrollView, StyleSheet, Text, View } from 'react-native';

import { describeError } from '@/api/client';
import { Banner, Button, Card } from '@/components/ui';
import { useDeviceClient } from '@/hooks/useDeviceClient';
import { usePolling } from '@/hooks/usePolling';
import { colors, spacing } from '@/theme';
import { formatUptime } from '@/utils/time';

function Row({ label, value }: { label: string; value: string }) {
  return (
    <View style={styles.row}>
      <Text style={styles.rowLabel}>{label}</Text>
      <Text style={styles.rowValue}>{value}</Text>
    </View>
  );
}

export default function DeviceInfoScreen() {
  const { id } = useLocalSearchParams<{ id: string }>();
  const client = useDeviceClient(id);

  const fetcher = useMemo(
    () => (client ? () => Promise.all([client.status(), client.events()]) : null),
    [client],
  );
  const { data, error } = usePolling(fetcher, 10000);
  const [status, events] = data ?? [null, []];

  const reboot = () =>
    Alert.alert('Restart device?', 'The AC controller will be offline for about 10 seconds.', [
      { text: 'Cancel', style: 'cancel' },
      {
        text: 'Restart',
        style: 'destructive',
        onPress: () =>
          client?.reboot().catch((e: unknown) => Alert.alert('Failed', describeError(e))),
      },
    ]);

  return (
    <ScrollView contentContainerStyle={{ padding: spacing.lg }}>
      {error && <Banner kind="error" message={describeError(error)} />}
      {status && (
        <Card>
          <Row label="Hostname" value={status.device.hostname} />
          <Row label="Firmware" value={`v${status.device.version}`} />
          <Row label="IP address" value={status.device.ip} />
          <Row label="Wi-Fi signal" value={`${status.device.rssi} dBm`} />
          <Row label="Uptime" value={formatUptime(status.device.uptimeS)} />
          <Row label="Free memory" value={`${Math.round(status.device.freeHeap / 1024)} KB`} />
          <Row
            label="Clock"
            value={
              status.time.valid
                ? `${status.time.local.replace('T', ' ').slice(0, 16)}${status.time.rtc ? ' (RTC)' : ''}`
                : 'Not set'
            }
          />
          <Row label="IR codes" value={String(status.ir.codes.length)} />
          <Row label="Timers" value={String(status.schedules)} />
        </Card>
      )}

      <Text style={styles.heading}>Recent activity</Text>
      <Card>
        {events.length === 0 && <Text style={styles.muted}>No events yet.</Text>}
        {[...events].reverse().map((e, i) => (
          <View key={`${e.uptimeS}-${i}`} style={styles.event}>
            <Text style={styles.eventSource}>{e.source}</Text>
            <Text style={styles.eventMsg}>{e.message}</Text>
            <Text style={styles.eventTime}>
              {e.epoch
                ? new Date(e.epoch * 1000).toLocaleString()
                : `${formatUptime(e.uptimeS)} after boot`}
            </Text>
          </View>
        ))}
      </Card>

      <Button
        title="Restart Device"
        icon="restart"
        variant="outline"
        color={colors.danger}
        disabled={!client}
        onPress={reboot}
        style={{ marginTop: spacing.lg }}
      />
    </ScrollView>
  );
}

const styles = StyleSheet.create({
  row: { flexDirection: 'row', justifyContent: 'space-between', paddingVertical: 6 },
  rowLabel: { color: colors.muted },
  rowValue: { color: colors.text, fontWeight: '600' },
  heading: { color: colors.text, fontWeight: '700', marginTop: spacing.lg },
  muted: { color: colors.muted },
  event: { paddingVertical: spacing.sm, borderBottomWidth: 1, borderBottomColor: colors.border },
  eventSource: { color: colors.primaryDark, fontSize: 11, textTransform: 'uppercase' },
  eventMsg: { color: colors.text },
  eventTime: { color: colors.muted, fontSize: 11 },
});
