// Small shared UI building blocks.
import { MaterialCommunityIcons } from '@expo/vector-icons';
import type { ComponentProps, ReactNode } from 'react';
import {
  ActivityIndicator,
  Pressable,
  StyleSheet,
  Text,
  View,
  type StyleProp,
  type ViewStyle,
} from 'react-native';

import { colors, radius, spacing } from '@/theme';

type IconName = ComponentProps<typeof MaterialCommunityIcons>['name'];

export function Card({ children, style }: { children: ReactNode; style?: StyleProp<ViewStyle> }) {
  return <View style={[styles.card, style]}>{children}</View>;
}

export function SectionTitle({ children }: { children: ReactNode }) {
  return <Text style={styles.sectionTitle}>{children}</Text>;
}

export function Button({
  title,
  onPress,
  color = colors.primary,
  icon,
  loading,
  disabled,
  variant = 'solid',
  style,
}: {
  title: string;
  onPress: () => void;
  color?: string;
  icon?: IconName;
  loading?: boolean;
  disabled?: boolean;
  variant?: 'solid' | 'outline';
  style?: StyleProp<ViewStyle>;
}) {
  const solid = variant === 'solid';
  const fg = solid ? colors.white : color;
  return (
    <Pressable
      accessibilityRole="button"
      accessibilityLabel={title}
      disabled={disabled || loading}
      onPress={onPress}
      style={({ pressed }) => [
        styles.button,
        solid ? { backgroundColor: color } : { borderColor: color, borderWidth: 1 },
        (pressed || disabled) && { opacity: 0.6 },
        style,
      ]}
    >
      {loading ? (
        <ActivityIndicator color={fg} />
      ) : (
        <>
          {icon && <MaterialCommunityIcons name={icon} size={18} color={fg} />}
          <Text style={[styles.buttonText, { color: fg }]}>{title}</Text>
        </>
      )}
    </Pressable>
  );
}

export function Choice({
  label,
  icon,
  active,
  onPress,
  disabled,
}: {
  label: string;
  icon: IconName;
  active: boolean;
  onPress: () => void;
  disabled?: boolean;
}) {
  return (
    <Pressable
      accessibilityRole="button"
      accessibilityState={{ selected: active, disabled }}
      accessibilityLabel={label}
      disabled={disabled}
      onPress={onPress}
      style={[styles.choice, active && styles.choiceActive, disabled && { opacity: 0.5 }]}
    >
      <MaterialCommunityIcons
        name={icon}
        size={20}
        color={active ? colors.white : colors.primary}
      />
      <Text style={[styles.choiceText, active && { color: colors.white }]}>{label}</Text>
    </Pressable>
  );
}

export function Stepper({
  label,
  value,
  unit = '°C',
  min,
  max,
  step = 1,
  onChange,
}: {
  label: string;
  value: number;
  unit?: string;
  min: number;
  max: number;
  step?: number;
  onChange: (v: number) => void;
}) {
  return (
    <View style={styles.stepRow}>
      <Text style={styles.stepLabel}>{label}</Text>
      <Pressable
        accessibilityLabel={`Decrease ${label}`}
        style={styles.stepBtn}
        onPress={() => onChange(Math.max(min, value - step))}
      >
        <MaterialCommunityIcons name="minus" size={18} color={colors.primary} />
      </Pressable>
      <Text style={styles.stepValue}>
        {value}
        {unit}
      </Text>
      <Pressable
        accessibilityLabel={`Increase ${label}`}
        style={styles.stepBtn}
        onPress={() => onChange(Math.min(max, value + step))}
      >
        <MaterialCommunityIcons name="plus" size={18} color={colors.primary} />
      </Pressable>
    </View>
  );
}

export function Banner({ kind, message }: { kind: 'error' | 'info' | 'warning'; message: string }) {
  const bg = kind === 'error' ? '#FDEDEC' : kind === 'warning' ? '#FEF5E7' : '#EBF5FB';
  const fg =
    kind === 'error' ? colors.danger : kind === 'warning' ? colors.warning : colors.primaryDark;
  const icon: IconName =
    kind === 'error' ? 'alert-circle' : kind === 'warning' ? 'alert' : 'information';
  return (
    <View style={[styles.banner, { backgroundColor: bg }]} accessibilityRole="alert">
      <MaterialCommunityIcons name={icon} size={18} color={fg} />
      <Text style={[styles.bannerText, { color: fg }]}>{message}</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  card: {
    backgroundColor: colors.card,
    borderRadius: radius.lg,
    padding: spacing.lg,
    marginVertical: spacing.sm,
    elevation: 2,
    shadowColor: '#000',
    shadowOpacity: 0.06,
    shadowRadius: 6,
    shadowOffset: { width: 0, height: 2 },
  },
  sectionTitle: {
    color: colors.muted,
    textAlign: 'center',
    marginTop: spacing.lg,
    marginBottom: spacing.sm,
  },
  button: {
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'center',
    gap: spacing.sm,
    paddingVertical: 14,
    paddingHorizontal: spacing.lg,
    borderRadius: radius.md,
  },
  buttonText: { fontWeight: '700', fontSize: 15 },
  choice: {
    flex: 1,
    alignItems: 'center',
    borderWidth: 1,
    borderColor: colors.border,
    borderRadius: radius.md,
    paddingVertical: spacing.md,
    marginHorizontal: spacing.xs,
  },
  choiceActive: { backgroundColor: colors.primary, borderColor: colors.primary },
  choiceText: { color: colors.text, marginTop: spacing.xs, fontWeight: '600', fontSize: 13 },
  stepRow: { flexDirection: 'row', alignItems: 'center', marginVertical: spacing.sm },
  stepLabel: { flex: 1, color: colors.text, fontWeight: '600' },
  stepBtn: { borderWidth: 1, borderColor: colors.border, borderRadius: radius.pill, padding: 6 },
  stepValue: { width: 64, textAlign: 'center', fontWeight: '700', color: colors.text },
  banner: {
    flexDirection: 'row',
    alignItems: 'center',
    gap: spacing.sm,
    padding: spacing.md,
    borderRadius: radius.sm,
    marginVertical: spacing.sm,
  },
  bannerText: { flex: 1, fontSize: 13 },
});
