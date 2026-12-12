import React, { useMemo } from 'react';
import { EntropyFramedPanel, SensorSparklineSvg } from '../components/EntropyChrome';
import { MseTrendFillChart } from '../components/charts/MseTrendFillChart';
import { MultiChannelChart, type SeriesConfig } from '../components/charts/MultiChannelChart';
import { TemperatureRollingChart } from '../components/charts/TemperatureRollingChart';
import {
  CHART_TIME_WINDOWS,
  type ChartTimeWindowKey,
  type EcuSessionRow,
  type TelemetrySampleRow,
} from '../types/entropy';
import { DEFAULT_THRESHOLD, downloadTelemetryCsv } from '../utils/telemetryEvaluator';

interface ChartsViewProps {
  session: EcuSessionRow | null;
  samples: TelemetrySampleRow[];
  timeWindow: ChartTimeWindowKey;
  onChangeTimeWindow: (w: ChartTimeWindowKey) => void;
}

export const ChartsView: React.FC<ChartsViewProps> = ({
  session,
  samples,
  timeWindow,
  onChangeTimeWindow,
}) => {
  const windowCfg =
    CHART_TIME_WINDOWS.find((w) => w.key === timeWindow) ?? CHART_TIME_WINDOWS[0];

  const windowSamples = useMemo(
    () => samples.slice(-windowCfg.maxPoints),
    [samples, windowCfg.maxPoints]
  );

  const threshold = session?.nvs_threshold ?? DEFAULT_THRESHOLD;
  const latest = windowSamples.length > 0 ? windowSamples[windowSamples.length - 1] : null;

  const temps = windowSamples
    .map((s) => s.temperature_c)
    .filter((v): v is number => typeof v === 'number');
  const tempMin = temps.length ? Math.min(...temps) : null;
  const tempMax = temps.length ? Math.max(...temps) : null;
  const tempAvg = temps.length ? temps.reduce((a, b) => a + b, 0) / temps.length : null;

  const mses = windowSamples
    .map((s) => s.mse)
    .filter((v): v is number => typeof v === 'number');
  const mseMax = mses.length ? Math.max(...mses) : null;
  const mseAvg = mses.length ? mses.reduce((a, b) => a + b, 0) / mses.length : null;

  const voltPoints = windowSamples
    .map((s) => s.voltage_v)
    .filter((v): v is number => typeof v === 'number')
    .slice(-30);
  const vibPoints = windowSamples
    .map((s) => s.vibration_g)
    .filter((v): v is number => typeof v === 'number')
    .slice(-30);
  const currPoints = windowSamples
    .map((s) => s.current_a)
    .filter((v): v is number => typeof v === 'number')
    .slice(-30);
  const accelPoints = windowSamples
    .map((s) => s.accel_mag_g)
    .filter((v): v is number => typeof v === 'number')
    .slice(-30);

  const hasRawImuAccel = useMemo(
    () =>
      windowSamples.some(
        (s) =>
          s.raw_json &&
          (typeof s.raw_json.ax === 'number' ||
            typeof s.raw_json.ay === 'number' ||
            typeof s.raw_json.az === 'number')
      ),
    [windowSamples]
  );

  const hasRawImuGyro = useMemo(
    () =>
      windowSamples.some(
        (s) =>
          s.raw_json &&
          (typeof s.raw_json.gx === 'number' ||
            typeof s.raw_json.gy === 'number' ||
            typeof s.raw_json.gz === 'number')
      ),
    [windowSamples]
  );

  const electricalMechSeries: SeriesConfig[] = useMemo(
    () => [
      {
        key: 'VOLT',
        label: 'Voltage (V)',
        color: '#2DD4BF',
        unit: 'V',
        decimals: 2,
        accessor: (s) => s.voltage_v,
      },
      {
        key: 'VIB',
        label: 'Vibration (g)',
        color: '#FF5A1F',
        unit: 'g',
        decimals: 3,
        accessor: (s) => s.vibration_g,
      },
      {
        key: 'CURR',
        label: 'Current (A)',
        color: '#F59E0B',
        unit: 'A',
        decimals: 2,
        accessor: (s) => s.current_a,
      },
      {
        key: 'ACCEL',
        label: 'Accel Mag (g)',
        color: '#38BDF8',
        unit: 'g',
        decimals: 3,
        accessor: (s) => s.accel_mag_g,
      },
    ],
    []
  );

  const imuAccelSeries: SeriesConfig[] = useMemo(
    () => [
      {
        key: 'AX',
        label: 'ax (g)',
        color: '#FF5A1F',
        unit: 'g',
        decimals: 3,
        accessor: (s) => (typeof s.raw_json?.ax === 'number' ? s.raw_json.ax : null),
      },
      {
        key: 'AY',
        label: 'ay (g)',
        color: '#2DD4BF',
        unit: 'g',
        decimals: 3,
        accessor: (s) => (typeof s.raw_json?.ay === 'number' ? s.raw_json.ay : null),
      },
      {
        key: 'AZ',
        label: 'az (g)',
        color: '#38BDF8',
        unit: 'g',
        decimals: 3,
        accessor: (s) => (typeof s.raw_json?.az === 'number' ? s.raw_json.az : null),
      },
    ],
    []
  );

  const imuGyroSeries: SeriesConfig[] = useMemo(
    () => [
      {
        key: 'GX',
        label: 'gx (°/s)',
        color: '#F59E0B',
        unit: '°/s',
        decimals: 1,
        accessor: (s) => (typeof s.raw_json?.gx === 'number' ? s.raw_json.gx : null),
      },
      {
        key: 'GY',
        label: 'gy (°/s)',
        color: '#2DD4BF',
        unit: '°/s',
        decimals: 1,
        accessor: (s) => (typeof s.raw_json?.gy === 'number' ? s.raw_json.gy : null),
      },
      {
        key: 'GZ',
        label: 'gz (°/s)',
        color: '#EF4444',
        unit: '°/s',
        decimals: 1,
        accessor: (s) => (typeof s.raw_json?.gz === 'number' ? s.raw_json.gz : null),
      },
    ],
    []
  );

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 14 }}>
      {/* Window Selector + Export */}
      <div
        style={{
          display: 'flex',
          justifyContent: 'space-between',
          alignItems: 'center',
          flexWrap: 'wrap',
          gap: 10,
        }}
      >
        <div style={{ display: 'flex', gap: 6, flexWrap: 'wrap' }}>
          {CHART_TIME_WINDOWS.map((win) => {
            const active = win.key === timeWindow;
            return (
              <button
                key={win.key}
                type="button"
                onClick={() => onChangeTimeWindow(win.key)}
                className={`hud-btn ${active ? 'hud-btn-primary' : ''}`}
              >
                {win.label}
              </button>
            );
          })}
        </div>

        <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
          <span className="t-caption" style={{ color: 'var(--entropy-text-secondary)' }}>
            PLOTTING {windowSamples.length} / {samples.length} SAMPLES
          </span>
          <button
            type="button"
            className="hud-btn hud-btn-primary"
            onClick={() =>
              downloadTelemetryCsv(samples, session?.device_name ?? 'all_sessions')
            }
            disabled={samples.length === 0}
          >
            EXPORT CSV ({samples.length})
          </button>
        </div>
      </div>

      {/* Chart 1 + Chart 2 side-by-side on wide screens */}
      <div className="two-col-grid">
        <EntropyFramedPanel>
          <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center' }}>
              <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                TEMPERATURE LINE CHART
              </span>
              <span className="t-caption" style={{ color: 'var(--entropy-orange)', fontWeight: 700 }}>
                {temps.length ? `${temps[temps.length - 1].toFixed(1)}°C` : '—'}
              </span>
            </div>

            <TemperatureRollingChart samples={windowSamples} height={210} />

            <div style={{ display: 'flex', justifyContent: 'space-between', gap: 8, flexWrap: 'wrap' }}>
              <StatPill label="MIN" value={tempMin !== null ? `${tempMin.toFixed(1)}°C` : '—'} />
              <StatPill label="AVG" value={tempAvg !== null ? `${tempAvg.toFixed(1)}°C` : '—'} />
              <StatPill label="MAX" value={tempMax !== null ? `${tempMax.toFixed(1)}°C` : '—'} />
            </div>
          </div>
        </EntropyFramedPanel>

        <EntropyFramedPanel>
          <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center' }}>
              <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                MSE TREND // THR {threshold.toFixed(4)}
              </span>
              <span
                className="t-caption"
                style={{
                  color:
                    (latest?.mse ?? 0) >= threshold
                      ? 'var(--entropy-critical-red)'
                      : 'var(--entropy-nominal-green)',
                  fontWeight: 700,
                }}
              >
                {typeof latest?.mse === 'number' ? latest.mse.toFixed(4) : '—'}
              </span>
            </div>

            <MseTrendFillChart samples={windowSamples} threshold={threshold} height={210} />

            <div style={{ display: 'flex', justifyContent: 'space-between', gap: 8, flexWrap: 'wrap' }}>
              <StatPill label="THR" value={threshold.toFixed(4)} />
              <StatPill label="AVG" value={mseAvg !== null ? mseAvg.toFixed(4) : '—'} />
              <StatPill label="PEAK" value={mseMax !== null ? mseMax.toFixed(4) : '—'} />
            </div>
          </div>
        </EntropyFramedPanel>
      </div>

      {/* Chart 3 — 4 Sensor Sparkline Cards (last 30 samples) */}
      <EntropyFramedPanel>
        <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
          <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
            SENSOR SPARKLINES (LAST 30 SAMPLES)
          </span>
          <div className="sparkline-strip">
            <SparklineCard
              title="Voltage (V)"
              values={voltPoints}
              valueText={
                voltPoints.length ? `${voltPoints[voltPoints.length - 1].toFixed(2)} V` : '—'
              }
              color="var(--entropy-nominal-green)"
            />
            <SparklineCard
              title="Vibration (g)"
              values={vibPoints}
              valueText={
                vibPoints.length ? `${vibPoints[vibPoints.length - 1].toFixed(3)} g` : '—'
              }
              color="var(--entropy-orange)"
            />
            <SparklineCard
              title="Current (A)"
              values={currPoints}
              valueText={
                currPoints.length ? `${currPoints[currPoints.length - 1].toFixed(2)} A` : '—'
              }
              color="var(--entropy-amber)"
            />
            <SparklineCard
              title="Accel Mag (g)"
              values={accelPoints}
              valueText={
                accelPoints.length ? `${accelPoints[accelPoints.length - 1].toFixed(3)} g` : '—'
              }
              color="var(--entropy-low-blue)"
            />
          </div>
        </div>
      </EntropyFramedPanel>

      {/* Chart 4 — Engineer Multi-Channel Overlay */}
      <EntropyFramedPanel>
        <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
          <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
            ENGINEER MULTI-CHANNEL OVERLAY // VOLT · VIB · CURR · ACCEL
          </span>
          <MultiChannelChart samples={windowSamples} series={electricalMechSeries} height={210} />
        </div>
      </EntropyFramedPanel>

      {/* Chart 5 — Raw IMU 6-Axis Kinematics from raw_json (Engineer POV) */}
      {(hasRawImuAccel || hasRawImuGyro) && (
        <div className="two-col-grid">
          {hasRawImuAccel && (
            <EntropyFramedPanel>
              <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
                <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                  RAW IMU ACCELEROMETER (raw_json ax / ay / az)
                </span>
                <MultiChannelChart samples={windowSamples} series={imuAccelSeries} height={190} />
              </div>
            </EntropyFramedPanel>
          )}
          {hasRawImuGyro && (
            <EntropyFramedPanel>
              <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
                <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                  RAW IMU GYROSCOPE (raw_json gx / gy / gz)
                </span>
                <MultiChannelChart samples={windowSamples} series={imuGyroSeries} height={190} />
              </div>
            </EntropyFramedPanel>
          )}
        </div>
      )}
    </div>
  );
};

const StatPill: React.FC<{ label: string; value: string }> = ({ label, value }) => (
  <div
    style={{
      display: 'inline-flex',
      alignItems: 'center',
      gap: 6,
      background: 'var(--entropy-surface-dark)',
      border: '1px solid var(--entropy-border)',
      borderRadius: 3,
      padding: '4px 10px',
    }}
  >
    <span className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
      {label}
    </span>
    <span className="t-caption" style={{ color: 'var(--entropy-text-primary)', fontWeight: 700 }}>
      {value}
    </span>
  </div>
);

const SparklineCard: React.FC<{
  title: string;
  values: number[];
  valueText: string;
  color: string;
}> = ({ title, values, valueText, color }) => (
  <div
    style={{
      background: 'var(--entropy-surface-dark)',
      border: '1px solid var(--entropy-border)',
      borderRadius: 4,
      padding: 10,
      display: 'flex',
      flexDirection: 'column',
      gap: 6,
    }}
  >
    <span className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
      {title}
    </span>
    <span
      className="t-caption"
      style={{
        color: values.length ? color : 'var(--entropy-text-muted)',
        fontWeight: 700,
        fontSize: 13,
      }}
    >
      {valueText}
    </span>
    {values.length >= 2 ? (
      <SensorSparklineSvg samples={values} color={color} height={46} />
    ) : (
      <div style={{ height: 46, display: 'flex', alignItems: 'center' }}>
        <span className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
          UNWIRED
        </span>
      </div>
    )}
  </div>
);
