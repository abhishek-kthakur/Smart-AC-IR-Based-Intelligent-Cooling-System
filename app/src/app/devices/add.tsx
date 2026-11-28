import { Stack, router, useLocalSearchParams } from 'expo-router';
import { useEffect, useState } from 'react';
import {
  KeyboardAvoidingView,
  Platform,
  ScrollView,
  StyleSheet,
  Text,
  TextInput,
} from 'react-native';

import { DeviceClient, describeError } from '@/api/client';
import { Banner, Button } from '@/components/ui';
import { useDevices } from '@/context/DevicesContext';
import { colors, radius, spacing } from '@/theme';

export default function AddDeviceScreen() {
  const { id } = useLocalSearchParams<{ id?: string }>();
  const { devices, addDevice, updateDevice, getApiKey } = useDevices();
  const editing = devices.find((d) => d.id === id);

  const [name, setName] = useState(editing?.name ?? '');
  const [host, setHost] = useState(editing?.host ?? '');
  const [apiKey, setApiKey] = useState('');
  const [testing, setTesting] = useState(false);
  const [result, setResult] = useState<{ ok: boolean; message: string } | null>(null);

  useEffect(() => {
    if (editing) void getApiKey(editing.id).then(setApiKey);
  }, [editing, getApiKey]);

  const valid = name.trim().length > 0 && host.trim().length > 0 && apiKey.trim().length >= 8;

  const test = async () => {
    setTesting(true);
    setResult(null);
    try {
      const s = await new DeviceClient({ host, apiKey: apiKey.trim() }).status();
      const temp = s.sensor.temperatureC != null ? `${s.sensor.temperatureC.toFixed(1)}°C` : '--';
      setResult({
        ok: true,
        message: `Connected to ${s.device.hostname} (v${s.device.version}) · ${temp} · ${s.ir.codes.length} IR codes`,
      });
    } catch (e) {
      setResult({ ok: false, message: describeError(e) });
    } finally {
      setTesting(false);
    }
  };

  const save = async () => {
    const data = { name: name.trim(), host: host.trim(), apiKey: apiKey.trim() };
    if (editing) await updateDevice(editing.id, data);
    else await addDevice(data);
    router.back();
  };

  return (
    <KeyboardAvoidingView
      style={{ flex: 1 }}
      behavior={Platform.OS === 'ios' ? 'padding' : undefined}
    >
      <Stack.Screen options={{ title: editing ? 'Edit Device' : 'Add Device' }} />
      <ScrollView contentContainerStyle={styles.container} keyboardShouldPersistTaps="handled">
        <Text style={styles.label}>Name</Text>
        <TextInput
          style={styles.input}
          value={name}
          onChangeText={setName}
          placeholder="Living Room AC"
        />

        <Text style={styles.label}>Address</Text>
        <TextInput
          style={styles.input}
          value={host}
          onChangeText={setHost}
          placeholder="192.168.1.50"
          autoCapitalize="none"
          autoCorrect={false}
          keyboardType={Platform.OS === 'ios' ? 'numbers-and-punctuation' : 'url'}
        />
        <Text style={styles.hint}>
          The device prints its IP address on the serial monitor (115200 baud) and shows it in your
          router. Tip: reserve a fixed IP for it in the router.
        </Text>

        <Text style={styles.label}>API key</Text>
        <TextInput
          style={styles.input}
          value={apiKey}
          onChangeText={setApiKey}
          placeholder="16-character key"
          autoCapitalize="none"
          autoCorrect={false}
          secureTextEntry
        />
        <Text style={styles.hint}>
          Shown on the serial monitor at boot and on the Wi-Fi setup page. Stored in your phone’s
          secure keystore.
        </Text>

        {result && <Banner kind={result.ok ? 'info' : 'error'} message={result.message} />}

        <Button
          title="Test Connection"
          variant="outline"
          icon="lan-connect"
          loading={testing}
          disabled={!valid}
          onPress={test}
          style={{ marginTop: spacing.lg }}
        />
        <Button
          title={editing ? 'Save Changes' : 'Add Device'}
          disabled={!valid}
          onPress={save}
          style={{ marginTop: spacing.md }}
        />
      </ScrollView>
    </KeyboardAvoidingView>
  );
}

const styles = StyleSheet.create({
  container: { padding: spacing.xl },
  label: { color: colors.text, fontWeight: '600', marginTop: spacing.lg, marginBottom: 6 },
  input: {
    backgroundColor: colors.card,
    borderRadius: radius.sm,
    padding: spacing.md,
    borderWidth: 1,
    borderColor: colors.border,
    color: colors.text,
  },
  hint: { color: colors.muted, fontSize: 12, marginTop: 6 },
});
