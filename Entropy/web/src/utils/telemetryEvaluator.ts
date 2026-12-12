import type {
  FaultEventRow,
  SensorCardData,
  SeverityGrade,
  SystemStatus,
  TelemetrySampleRow,
  TelemetrySeverity,
  TrendDirection,
} from '../types/entropy';

export const DEFAULT_THRESHOLD = 0.008533;

export function normalizeGrade(grade?: string | null): SeverityGrade {
  switch ((grade || '').toUpperCase()) {
    case 'CRITICAL':
      return 'CRITICAL';
    case 'HIGH':
      return 'HIGH';
    case 'MEDIUM':
      return 'MEDIUM';
    case 'LOW':
      return 'LOW';
    default:
      return 'NORMAL';
  }
}

export function normalizeTrend(trend?: string | null): TrendDirection {
  switch ((trend || '').toUpperCase()) {
    case 'RISING':
      return 'RISING';
    case 'FALLING':
      return 'FALLING';
    case 'UNSTABLE':
      return 'UNSTABLE';
    default:
      return 'STABLE';
  }
}

export function normalizeSystemStatus(status?: string | null): SystemStatus {
  switch ((status || '').toUpperCase()) {
    case 'ANOMALY':
      return 'ANOMALY';
    case 'PENDING':
      return 'PENDING';
    case 'SENSOR_FAULT':
      return 'SENSOR_FAULT';
    case 'AI_FAULT':
      return 'AI_FAULT';
    default:
      return 'NORMAL';
  }
}

export function gradeColor(grade: SeverityGrade): string {
  switch (grade) {
    case 'CRITICAL':
      return 'var(--entropy-critical-red)';
    case 'HIGH':
      return 'var(--entropy-orange)';
    case 'MEDIUM':
      return 'var(--entropy-amber)';
    case 'LOW':
      return 'var(--entropy-low-blue)';
    case 'NORMAL':
    default:
      return 'var(--entropy-nominal-green)';
  }
}

export function severityColor(severity: TelemetrySeverity): string {
  switch (severity) {
    case 'CRITICAL':
      return 'var(--entropy-critical-red)';
    case 'WARNING':
      return 'var(--entropy-amber)';
    case 'NOMINAL':
      return 'var(--entropy-nominal-green)';
    case 'COLD':
    case 'HIGH_BLUE':
      return 'var(--entropy-low-blue)';
    case 'UNWIRED':
    default:
      return 'var(--entropy-text-muted)';
  }
}

export function translatePrimaryFault(raw?: string | null): string {
  const key = (raw || '').trim().toLowerCase();
  if (!key) return 'ANOMALY DETECTED';
  if (key.includes('temp')) return 'ENGINE OVERHEAT / THERMAL FAULT';
  if (key.includes('volt') || key.includes('batt')) return 'BATTERY / VOLTAGE RAIL FAULT';
  if (key.includes('vib')) return 'MECHANICAL VIBRATION ANOMALY';
  if (key.includes('curr')) return 'OVERCURRENT / LOAD FAULT';
  if (key.includes('accel')) return 'CHASSIS SHOCK / ACCEL IMPACT';
  if (key.includes('fusion') || key.includes('multi')) return 'COMPOUND MULTI-SENSOR FAULT';
  return raw!.toUpperCase();
}

export function inferFlags(sample: TelemetrySampleRow | null): number {
  if (!sample) return 0;
  if (typeof sample.valid_flags === 'number' && sample.valid_flags > 0) {
    return sample.valid_flags;
  }
  let f = 0;
  if (sample.temperature_c != null) f |= 1;
  if (sample.vibration_g != null) f |= 2;
  if (sample.voltage_v != null) f |= 4;
  if (sample.current_a != null) f |= 8;
  if (sample.accel_mag_g != null) f |= 16;
  return f;
}

function estimateTempRate(samples: TelemetrySampleRow[]): number {
  const valid = samples.filter((s) => typeof s.temperature_c === 'number');
  if (valid.length < 2) return 0;
  const last = valid[valid.length - 1];
  const prev = valid[valid.length - 2];
  const dtSec = Math.max(
    1,
    (new Date(last.recorded_at).getTime() - new Date(prev.recorded_at).getTime()) / 1000
  );
  return ((last.temperature_c ?? 0) - (prev.temperature_c ?? 0)) / dtSec;
}

/**
 * Mirrors EntropyController.kt buildSixSensors() exactly so thresholds, labels,
 * colors, and 10-point sparklines match the Android telemetry monitor.
 */
export function buildSixSensors(samples: TelemetrySampleRow[]): SensorCardData[] {
  const latest = samples.length > 0 ? samples[samples.length - 1] : null;
  const flags = inferFlags(latest);
  const recent = samples.slice(-10);

  const tempWired = latest?.temperature_c != null && (flags & 1) !== 0;
  const vibWired = latest?.vibration_g != null && (flags & 2) !== 0;
  const voltWired = latest?.voltage_v != null && (flags & 4) !== 0;
  const currWired = latest?.current_a != null && (flags & 8) !== 0;
  const accelWired = latest?.accel_mag_g != null && (flags & 16) !== 0;

  const tempRate = estimateTempRate(recent);
  const powerVal =
    latest?.power_w ??
    (voltWired && currWired ? (latest!.voltage_v ?? 0) * (latest!.current_a ?? 0) : null);

  const tempCard: SensorCardData = tempWired
    ? (() => {
        const t = latest!.temperature_c!;
        const severity: TelemetrySeverity =
          t > 100 ? 'CRITICAL' : t >= 85 ? 'WARNING' : t < 35 ? 'COLD' : 'NOMINAL';
        const statusLine1 =
          t > 100 ? 'OVERHEAT' : t >= 85 ? 'WARM' : t < 35 ? 'COLD' : 'NORMAL';
        const rateStr = `${tempRate >= 0 ? '+' : ''}${tempRate.toFixed(1)}°C/s`;
        return {
          key: 'TEMP',
          label: 'ENGINE TEMP',
          valueText: `${t.toFixed(1)}°C`,
          statusLine1,
          statusLine2: rateStr,
          severity,
          isWired: true,
          numericValue: t,
          sparkline: recent
            .map((s) => s.temperature_c)
            .filter((v): v is number => typeof v === 'number'),
          minThreshold: '35.0°C',
          maxThreshold: '100.0°C',
          unit: '°C',
        };
      })()
    : {
        key: 'TEMP',
        label: 'ENGINE TEMP',
        valueText: '—',
        statusLine1: 'NO SENSOR',
        statusLine2: 'UNWIRED',
        severity: 'UNWIRED',
        isWired: false,
        numericValue: null,
        sparkline: [],
        minThreshold: '35.0°C',
        maxThreshold: '100.0°C',
        unit: '°C',
      };

  const voltCard: SensorCardData = voltWired
    ? (() => {
        const dc = latest!.voltage_v!;
        const severity: TelemetrySeverity =
          dc < 7.0 || dc > 10.0 ? 'CRITICAL' : dc < 7.5 ? 'WARNING' : 'NOMINAL';
        const statusLine1 =
          dc < 7.0
            ? 'LOW BATTERY'
            : dc > 10.0
              ? 'OVERVOLTAGE'
              : dc < 7.5
                ? 'MARGINAL'
                : 'HEALTHY';
        return {
          key: 'VOLT',
          label: 'BATTERY',
          valueText: `${dc.toFixed(2)}V`,
          statusLine1,
          statusLine2: '7.5–9.5V',
          severity,
          isWired: true,
          numericValue: dc,
          sparkline: recent
            .map((s) => s.voltage_v)
            .filter((v): v is number => typeof v === 'number'),
          minThreshold: '7.0V',
          maxThreshold: '10.0V',
          unit: 'V',
        };
      })()
    : {
        key: 'VOLT',
        label: 'BATTERY',
        valueText: '—',
        statusLine1: 'NO SENSOR',
        statusLine2: 'UNWIRED',
        severity: 'UNWIRED',
        isWired: false,
        numericValue: null,
        sparkline: [],
        minThreshold: '7.0V',
        maxThreshold: '10.0V',
        unit: 'V',
      };

  const vibCard: SensorCardData = vibWired
    ? (() => {
        const v = latest!.vibration_g!;
        const severity: TelemetrySeverity =
          v > 0.35 ? 'CRITICAL' : v >= 0.15 ? 'WARNING' : 'NOMINAL';
        const statusLine1 = v > 0.35 ? 'SEVERE' : v >= 0.15 ? 'ELEVATED' : 'SMOOTH';
        return {
          key: 'VIB',
          label: 'VIBRATION',
          valueText: `${v.toFixed(3)}g`,
          statusLine1,
          statusLine2: 'NORM <0.15g',
          severity,
          isWired: true,
          numericValue: v,
          sparkline: recent
            .map((s) => s.vibration_g)
            .filter((x): x is number => typeof x === 'number'),
          minThreshold: '0.000g',
          maxThreshold: '0.350g',
          unit: 'g',
        };
      })()
    : {
        key: 'VIB',
        label: 'VIBRATION',
        valueText: '—',
        statusLine1: 'NO SENSOR',
        statusLine2: 'UNWIRED',
        severity: 'UNWIRED',
        isWired: false,
        numericValue: null,
        sparkline: [],
        minThreshold: '0.000g',
        maxThreshold: '0.350g',
        unit: 'g',
      };

  const currCard: SensorCardData = currWired
    ? (() => {
        const c = latest!.current_a!;
        const severity: TelemetrySeverity =
          c > 22.0 ? 'CRITICAL' : c >= 15.0 ? 'WARNING' : 'NOMINAL';
        const statusLine1 = c > 22.0 ? 'OVERCURRENT' : c >= 15.0 ? 'HIGH LOAD' : 'NORMAL DRAW';
        return {
          key: 'CURR',
          label: 'CURRENT',
          valueText: `${c.toFixed(2)}A`,
          statusLine1,
          statusLine2: '0.5–22.0A',
          severity,
          isWired: true,
          numericValue: c,
          sparkline: recent
            .map((s) => s.current_a)
            .filter((x): x is number => typeof x === 'number'),
          minThreshold: '0.50A',
          maxThreshold: '22.00A',
          unit: 'A',
        };
      })()
    : {
        key: 'CURR',
        label: 'CURRENT',
        valueText: '—',
        statusLine1: 'NO SENSOR',
        statusLine2: 'UNWIRED',
        severity: 'UNWIRED',
        isWired: false,
        numericValue: null,
        sparkline: [],
        minThreshold: '0.50A',
        maxThreshold: '22.00A',
        unit: 'A',
      };

  const powerCard: SensorCardData =
    powerVal != null
      ? {
          key: 'POWER',
          label: 'POWER',
          valueText: `${powerVal.toFixed(1)}W`,
          statusLine1: powerVal >= 200 ? 'HIGH LOAD' : 'V × I COMPUTED',
          statusLine2: '<200W NORM',
          severity: powerVal >= 200 ? 'WARNING' : 'NOMINAL',
          isWired: true,
          numericValue: powerVal,
          sparkline: recent
            .map((s) =>
              s.power_w != null
                ? s.power_w
                : s.voltage_v != null && s.current_a != null
                  ? s.voltage_v * s.current_a
                  : null
            )
            .filter((x): x is number => typeof x === 'number'),
          minThreshold: '0.0W',
          maxThreshold: '200.0W',
          unit: 'W',
        }
      : {
          key: 'POWER',
          label: 'POWER',
          valueText: '—',
          statusLine1: 'NO SENSOR',
          statusLine2: 'UNWIRED',
          severity: 'UNWIRED',
          isWired: false,
          numericValue: null,
          sparkline: [],
          minThreshold: '0.0W',
          maxThreshold: '200.0W',
          unit: 'W',
        };

  const accelCard: SensorCardData = accelWired
    ? (() => {
        const a = latest!.accel_mag_g!;
        const severity: TelemetrySeverity =
          a > 1.35 || a < 0.7 ? 'CRITICAL' : a > 1.2 || a < 0.8 ? 'WARNING' : 'NOMINAL';
        return {
          key: 'ACCEL',
          label: 'ACCEL MAG',
          valueText: `${a.toFixed(3)}g`,
          statusLine1: a > 1.2 || a < 0.8 ? 'SHOCK / IMPACT' : 'NORMAL 1G',
          statusLine2: '0.80–1.20g',
          severity,
          isWired: true,
          numericValue: a,
          sparkline: recent
            .map((s) => s.accel_mag_g)
            .filter((x): x is number => typeof x === 'number'),
          minThreshold: '0.800g',
          maxThreshold: '1.200g',
          unit: 'g',
        };
      })()
    : {
        key: 'ACCEL',
        label: 'ACCEL MAG',
        valueText: '—',
        statusLine1: 'NO SENSOR',
        statusLine2: 'UNWIRED',
        severity: 'UNWIRED',
        isWired: false,
        numericValue: null,
        sparkline: [],
        minThreshold: '0.800g',
        maxThreshold: '1.200g',
        unit: 'g',
      };

  return [tempCard, voltCard, vibCard, currCard, powerCard, accelCard];
}

export function countHardwareFaults(samples: TelemetrySampleRow[]): number {
  let count = 0;
  for (const s of samples) {
    const f = inferFlags(s);
    if (s.temperature_c != null && (f & 1) !== 0 && s.temperature_c > 100) count++;
    if (s.voltage_v != null && (f & 4) !== 0 && (s.voltage_v < 7.0 || s.voltage_v > 10.0)) count++;
    if (s.current_a != null && (f & 8) !== 0 && s.current_a > 22.0) count++;
  }
  return count;
}

export function downloadTelemetryCsv(samples: TelemetrySampleRow[], sessionLabel: string): void {
  const header = [
    'id',
    'session_id',
    'device_timestamp',
    'phone_time',
    'recorded_at',
    'temperature_c',
    'voltage_v',
    'vibration_g',
    'accel_mag_g',
    'current_a',
    'power_w',
    'mse',
    'mse_ratio',
    'confidence',
    'severity_score',
    'grade',
    'trend',
    'system_status',
    'valid_flags',
    'is_anomaly',
  ].join(',');

  const rows = samples.map((s) =>
    [
      s.id,
      s.session_id,
      `"${s.device_timestamp ?? ''}"`,
      `"${s.phone_time ?? ''}"`,
      `"${s.recorded_at ?? ''}"`,
      s.temperature_c ?? '',
      s.voltage_v ?? '',
      s.vibration_g ?? '',
      s.accel_mag_g ?? '',
      s.current_a ?? '',
      s.power_w ?? '',
      s.mse ?? '',
      s.mse_ratio ?? '',
      s.confidence ?? '',
      s.severity_score ?? '',
      s.grade ?? '',
      s.trend ?? '',
      s.system_status ?? '',
      s.valid_flags ?? '',
      s.is_anomaly ?? '',
    ].join(',')
  );

  triggerCsvDownload([header, ...rows].join('\n'), `entropy_telemetry_${sessionLabel}.csv`);
}

export function downloadFaultsCsv(events: FaultEventRow[], sessionLabel: string): void {
  const header = [
    'id',
    'session_id',
    'event_time',
    'grade',
    'primary_sensor',
    'mse',
    'threshold',
    'mse_ratio',
    'severity_score',
    'confidence',
    'trend',
    'boot_count',
    'uptime_ms',
    'temp_snapshot',
    'volt_snapshot',
    'vib_snapshot',
    'curr_snapshot',
    'accel_snapshot',
  ].join(',');

  const rows = events.map((e) =>
    [
      e.id,
      e.session_id,
      `"${e.event_time ?? ''}"`,
      e.grade,
      `"${e.primary_sensor ?? ''}"`,
      e.mse ?? '',
      e.threshold ?? '',
      e.mse_ratio ?? '',
      e.severity_score ?? '',
      e.confidence ?? '',
      e.trend ?? '',
      e.boot_count ?? '',
      e.uptime_ms ?? '',
      `"${e.temp_snapshot ?? ''}"`,
      `"${e.volt_snapshot ?? ''}"`,
      `"${e.vib_snapshot ?? ''}"`,
      `"${e.curr_snapshot ?? ''}"`,
      `"${e.accel_snapshot ?? ''}"`,
    ].join(',')
  );

  triggerCsvDownload([header, ...rows].join('\n'), `entropy_faults_${sessionLabel}.csv`);
}

function triggerCsvDownload(csv: string, filename: string): void {
  const blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = filename.replace(/[^a-zA-Z0-9_.-]/g, '_');
  document.body.appendChild(a);
  a.click();
  document.body.removeChild(a);
  URL.revokeObjectURL(url);
}
