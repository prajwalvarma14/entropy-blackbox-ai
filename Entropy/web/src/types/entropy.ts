export type SeverityGrade = 'NORMAL' | 'LOW' | 'MEDIUM' | 'HIGH' | 'CRITICAL';

export type TelemetrySeverity =
  | 'CRITICAL'
  | 'WARNING'
  | 'NOMINAL'
  | 'COLD'
  | 'HIGH_BLUE'
  | 'UNWIRED';

export type TrendDirection = 'STABLE' | 'RISING' | 'FALLING' | 'UNSTABLE';

export type SystemStatus =
  | 'NORMAL'
  | 'ANOMALY'
  | 'PENDING'
  | 'SENSOR_FAULT'
  | 'AI_FAULT';

export type ChartTimeWindowKey = '1M' | '5M' | 'FULL' | 'ALL';

export interface ChartTimeWindowOption {
  key: ChartTimeWindowKey;
  label: string;
  maxPoints: number;
}

export const CHART_TIME_WINDOWS: ChartTimeWindowOption[] = [
  { key: '1M', label: '1 min', maxPoints: 60 },
  { key: '5M', label: '5 min', maxPoints: 300 },
  { key: 'FULL', label: 'Full session', maxPoints: 3600 },
  { key: 'ALL', label: 'All rows', maxPoints: 10000 },
];

export interface EcuSessionRow {
  id: string;
  device_name: string;
  device_address: string | null;
  firmware_version: string | null;
  protocol: string | null;
  boot_count: number | null;
  nvs_threshold: number | null;
  is_demo_mode: boolean | null;
  started_at: string;
  ended_at: string | null;
}

export interface RawTelemetryJson {
  ax?: number;
  ay?: number;
  az?: number;
  gx?: number;
  gy?: number;
  gz?: number;
  ts?: number;
  mpu?: boolean;
  temp_c?: number;
  voltage_v?: number;
  mse?: number;
  mse_ratio?: number;
  type?: string;
  flags?: number;
  grade?: string;
  power?: number | null;
  score?: number;
  trend?: string;
  status?: string;
  current?: number | null;
  voltage?: number | null;
  accel_mag?: number | null;
  vibration?: number | null;
  confidence?: number;
  temperature?: number | null;
  raw?: string;
  [key: string]: unknown;
}

export interface TelemetrySampleRow {
  id: number;
  session_id: string;
  device_timestamp: string | null;
  phone_time: string | null;
  temperature_c: number | null;
  voltage_v: number | null;
  vibration_g: number | null;
  accel_mag_g: number | null;
  current_a: number | null;
  power_w: number | null;
  mse: number | null;
  mse_ratio: number | null;
  confidence: number | null;
  severity_score: number | null;
  grade: string | null;
  trend: string | null;
  system_status: string | null;
  valid_flags: number | null;
  is_anomaly: boolean | null;
  raw_json: RawTelemetryJson | null;
  recorded_at: string;
}

export interface FaultEventRow {
  id: string;
  session_id: string;
  event_time: string | null;
  grade: string;
  mse: number | null;
  threshold: number | null;
  mse_ratio: number | null;
  confidence: number | null;
  primary_sensor: string | null;
  primary_label: string | null;
  severity_score: number | null;
  trend: string | null;
  uptime_ms: number | null;
  boot_count: number | null;
  temp_snapshot: string | null;
  vib_snapshot: string | null;
  volt_snapshot: string | null;
  curr_snapshot: string | null;
  accel_snapshot: string | null;
  ai_explanation: string | null;
  created_at?: string;
}

export interface DiagnosticReportRow {
  id?: string | number;
  session_id: string;
  check_type: string;
  status_or_code: string;
  is_healthy: boolean | null;
  mse_value: number | null;
  threshold_value: number | null;
  summary: string | null;
  raw_payload: string | null;
  created_at?: string;
}

export interface SensorCardData {
  key: 'TEMP' | 'VOLT' | 'VIB' | 'CURR' | 'POWER' | 'ACCEL';
  label: string;
  valueText: string;
  statusLine1: string;
  statusLine2: string;
  severity: TelemetrySeverity;
  isWired: boolean;
  numericValue: number | null;
  sparkline: number[];
  minThreshold: string;
  maxThreshold: string;
  unit: string;
}

export interface ApiQueryDiagnostic {
  endpoint: string;
  status: number;
  ok: boolean;
  latencyMs: number;
  rowCount: number;
  timestamp: string;
  error?: string;
}
