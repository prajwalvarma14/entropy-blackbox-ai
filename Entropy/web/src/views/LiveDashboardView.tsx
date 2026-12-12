import React, { useState } from 'react';
import {
  EntropyFramedPanel,
  GradePill,
  LedIndicatorBar,
  MseRatioGaugeBar,
  SensorSparklineSvg,
  TrendBadge,
  ValidFlagsDots,
  ConfidenceArcGauge,
  CriticalFaultBadge,
} from '../components/EntropyChrome';
import { MseOscilloscopeChart } from '../components/charts/MseOscilloscopeChart';
import { MultiChannelChart } from '../components/charts/MultiChannelChart';
import type { EcuSessionRow, SensorCardData, TelemetrySampleRow } from '../types/entropy';
import {
  DEFAULT_THRESHOLD,
  buildSixSensors,
  countHardwareFaults,
  gradeColor,
  inferFlags,
  normalizeGrade,
  normalizeSystemStatus,
  normalizeTrend,
  severityColor,
} from '../utils/telemetryEvaluator';

interface LiveDashboardViewProps {
  session: EcuSessionRow | null;
  samples: TelemetrySampleRow[];
  onOpenCharts: () => void;
  onOpenDevRow: (sample: TelemetrySampleRow) => void;
}

export const LiveDashboardView: React.FC<LiveDashboardViewProps> = ({
  session,
  samples,
  onOpenCharts,
  onOpenDevRow,
}) => {
  const [selectedSensor, setSelectedSensor] = useState<SensorCardData | null>(null);

  const latest = samples.length > 0 ? samples[samples.length - 1] : null;
  const sensors = buildSixSensors(samples);
  const threshold = session?.nvs_threshold ?? DEFAULT_THRESHOLD;
  const mse = latest?.mse ?? 0;
  const mseRatio = latest?.mse_ratio ?? (threshold > 0 ? mse / threshold : 0);
  const grade = normalizeGrade(latest?.grade);
  const status = normalizeSystemStatus(latest?.system_status);
  const trend = normalizeTrend(latest?.trend);
  const confidence = latest?.confidence ?? 0;
  const severityScore = latest?.severity_score ?? 0;
  const flags = inferFlags(latest);
  const isCritical = grade === 'CRITICAL';
  const isFaultBadge = grade === 'CRITICAL' || grade === 'HIGH';
  const hwFaults = countHardwareFaults(samples);

  const bannerConfig = (() => {
    switch (status) {
      case 'NORMAL':
        return {
          accent: 'var(--entropy-nominal-green)',
          label: '● SYSTEM NOMINAL',
          bg: 'rgba(45, 212, 191, 0.14)',
          pulse: false,
        };
      case 'PENDING':
        return {
          accent: 'var(--entropy-amber)',
          label: '▲ ANOMALY PENDING',
          bg: 'rgba(245, 158, 11, 0.14)',
          pulse: true,
        };
      case 'ANOMALY':
        return {
          accent: 'var(--entropy-critical-red)',
          label: isCritical ? '■ CRITICAL ANOMALY' : '■ ANOMALY DETECTED',
          bg: isCritical ? 'var(--entropy-critical-red-bg)' : 'rgba(239, 68, 68, 0.2)',
          pulse: true,
        };
      case 'SENSOR_FAULT':
        return {
          accent: 'var(--entropy-amber)',
          label: '▲ SENSOR FAULT',
          bg: 'rgba(245, 158, 11, 0.18)',
          pulse: false,
        };
      case 'AI_FAULT':
        return {
          accent: 'var(--entropy-critical-red)',
          label: '■ TELEMETRY ENGINE FAULT',
          bg: 'rgba(239, 68, 68, 0.2)',
          pulse: true,
        };
    }
  })();

  const gradeAccent = gradeColor(grade);
  const oscSamples = samples.slice(-120);

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 14 }}>
      {/* 1. System Status Banner */}
      <div
        className={`status-banner ${bannerConfig.pulse ? 'is-pulsing' : ''}`}
        style={{
          background: bannerConfig.bg,
          border: `1.2px solid ${bannerConfig.accent}`,
          cursor: 'pointer',
        }}
        onClick={onOpenCharts}
      >
        <div style={{ display: 'flex', flexDirection: 'column', gap: 3 }}>
          <span
            style={{
              color: bannerConfig.accent,
              fontSize: 14,
              fontWeight: 700,
              letterSpacing: 1,
            }}
          >
            {bannerConfig.label}
          </span>
          <span className="t-caption" style={{ color: 'var(--entropy-text-primary)' }}>
            SEVERITY {severityScore.toFixed(1)}/10 • MSE {mse.toFixed(4)} • SAMPLES {samples.length}{' '}
            • HW FAULTS {hwFaults}
          </span>
        </div>
        <div style={{ display: 'flex', alignItems: 'center', gap: 8 }}>
          <TrendBadge trend={trend} />
          <GradePill grade={grade} />
        </div>
      </div>

      {/* 2. 6 Sensor Telemetry Tiles (3x2 desktop / 2x3 tablet) */}
      <div className="sensor-grid">
        {sensors.map((sensor) => {
          const accent = severityColor(sensor.severity);
          const voltFillPct =
            sensor.key === 'VOLT' && sensor.isWired && sensor.numericValue !== null
              ? Math.max(5, Math.min(100, ((sensor.numericValue - 6.5) / 3.5) * 100))
              : 0;

          return (
            <EntropyFramedPanel
              key={sensor.key}
              borderColor={
                sensor.isWired
                  ? `color-mix(in srgb, ${accent} 45%, transparent)`
                  : 'rgba(38, 42, 49, 0.55)'
              }
              onClick={() => setSelectedSensor(sensor)}
            >
              <div
                style={{
                  padding: '11px 12px',
                  display: 'flex',
                  flexDirection: 'column',
                  gap: 7,
                }}
              >
                <div
                  style={{
                    display: 'flex',
                    justifyContent: 'space-between',
                    alignItems: 'center',
                  }}
                >
                  <span
                    className="t-card-label"
                    style={{
                      color: sensor.isWired
                        ? 'var(--entropy-text-body)'
                        : 'var(--entropy-text-muted)',
                    }}
                  >
                    {sensor.label}
                  </span>
                  <LedIndicatorBar color={accent} />
                </div>

                <div
                  style={{
                    display: 'flex',
                    justifyContent: 'space-between',
                    alignItems: 'flex-end',
                  }}
                >
                  <span
                    className="t-card-metric"
                    style={{
                      color: sensor.isWired
                        ? 'var(--entropy-text-primary)'
                        : 'var(--entropy-text-muted)',
                    }}
                  >
                    {sensor.valueText}
                  </span>

                  {sensor.key === 'VOLT' && sensor.isWired && sensor.numericValue !== null && (
                    <div
                      style={{
                        width: 28,
                        height: 12,
                        borderRadius: 2,
                        background: 'var(--entropy-border)',
                        padding: 1,
                      }}
                    >
                      <div
                        style={{
                          width: `${voltFillPct}%`,
                          height: '100%',
                          borderRadius: 1,
                          background: accent,
                        }}
                      />
                    </div>
                  )}
                </div>

                {sensor.isWired ? (
                  <SensorSparklineSvg samples={sensor.sparkline} color={accent} height={26} />
                ) : (
                  <div style={{ height: 26, display: 'flex', alignItems: 'center' }}>
                    <span className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
                      NOT WIRED
                    </span>
                  </div>
                )}

                <div
                  style={{
                    display: 'flex',
                    justifyContent: 'space-between',
                    alignItems: 'center',
                  }}
                >
                  <span
                    className="t-micro"
                    style={{
                      color: sensor.isWired ? accent : 'var(--entropy-text-muted)',
                      fontWeight: 700,
                    }}
                  >
                    {sensor.statusLine1}
                  </span>
                  <span
                    className="t-micro"
                    style={{
                      color: sensor.isWired
                        ? 'var(--entropy-text-secondary)'
                        : 'var(--entropy-text-muted)',
                    }}
                  >
                    {sensor.statusLine2}
                  </span>
                </div>
              </div>
            </EntropyFramedPanel>
          );
        })}
      </div>

      {/* 3. Telemetry // MSE Meter & Oscilloscope (No AI text/assistant) */}
      <EntropyFramedPanel>
        <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 12 }}>
          <div
            style={{
              display: 'flex',
              justifyContent: 'space-between',
              alignItems: 'center',
              flexWrap: 'wrap',
              gap: 8,
            }}
          >
            <div className="t-section-header">
              <span style={{ color: 'var(--entropy-text-body)' }}>TELEMETRY </span>
              <span style={{ color: gradeAccent, fontWeight: 700 }}>// MSE METER</span>
            </div>
            <div style={{ display: 'flex', gap: 6, alignItems: 'center' }}>
              <TrendBadge trend={trend} />
              <GradePill grade={grade} />
            </div>
          </div>

          <div
            style={{
              display: 'flex',
              justifyContent: 'space-between',
              alignItems: 'center',
              flexWrap: 'wrap',
              gap: 12,
            }}
          >
            <div style={{ display: 'flex', flexDirection: 'column', gap: 4 }}>
              <span className="t-hero-metric" style={{ color: 'var(--entropy-text-primary)' }}>
                {mse.toFixed(4)}
              </span>
              <span className="t-caption" style={{ color: 'var(--entropy-text-secondary)' }}>
                THR {threshold.toFixed(4)} • SCORE {severityScore.toFixed(1)}/10 • LAST{' '}
                {latest?.phone_time ?? latest?.device_timestamp ?? '—'}
              </span>
            </div>

            {isFaultBadge ? (
              <CriticalFaultBadge
                title={`${grade} FAULT`}
                subtitle={`THRESHOLD (>${threshold.toFixed(4)})`}
              />
            ) : (
              <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
                <div style={{ textAlign: 'right' }}>
                  <div className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                    CONFIDENCE
                  </div>
                  <div className="t-caption" style={{ color: gradeAccent, fontWeight: 700 }}>
                    {Math.round(confidence * 100)}% SCORE
                  </div>
                </div>
                <ConfidenceArcGauge confidence={confidence} accentColor={gradeAccent} />
              </div>
            )}
          </div>

          <ValidFlagsDots flags={flags} showLabels />

          <MseRatioGaugeBar mseRatio={mseRatio} />

          <MseOscilloscopeChart samples={oscSamples} threshold={threshold} height={225} />
        </div>
      </EntropyFramedPanel>

      {/* 4. Engineer Quick Packet Strip */}
      {latest && (
        <EntropyFramedPanel>
          <div
            style={{
              padding: '10px 14px',
              display: 'flex',
              justifyContent: 'space-between',
              alignItems: 'center',
              flexWrap: 'wrap',
              gap: 10,
            }}
          >
            <div style={{ display: 'flex', flexDirection: 'column', gap: 2 }}>
              <span className="t-section-header" style={{ color: 'var(--entropy-text-secondary)' }}>
                LATEST SUPABASE ROW // #{latest.id}
              </span>
              <span className="t-caption" style={{ color: 'var(--entropy-text-muted)' }}>
                DEV_TS {latest.device_timestamp ?? '—'} • PHONE {latest.phone_time ?? '—'} •
                RECORDED {new Date(latest.recorded_at).toLocaleString()}
              </span>
            </div>
            <button type="button" className="hud-btn" onClick={() => onOpenDevRow(latest)}>
              INSPECT RAW JSON →
            </button>
          </div>
        </EntropyFramedPanel>
      )}

      {/* Sensor Channel Detail Modal */}
      {selectedSensor && (
        <div className="modal-backdrop" onClick={() => setSelectedSensor(null)}>
          <div className="modal-card" onClick={(e) => e.stopPropagation()}>
            <div
              style={{
                display: 'flex',
                justifyContent: 'space-between',
                alignItems: 'center',
              }}
            >
              <div>
                <div className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                  SENSOR // {selectedSensor.label} CHANNEL
                </div>
                <div className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                  {session?.device_name ?? 'ALL SESSIONS'} • {samples.length} SAMPLES
                </div>
              </div>
              <LedIndicatorBar color={severityColor(selectedSensor.severity)} />
            </div>

            <div className="t-hero-metric">{selectedSensor.valueText}</div>
            <div className="t-caption" style={{ color: 'var(--entropy-orange)' }}>
              {selectedSensor.statusLine1} // {selectedSensor.statusLine2}
            </div>

            <div className="two-col-grid">
              <div
                style={{
                  background: 'var(--entropy-surface-dark)',
                  border: '1px solid var(--entropy-border)',
                  borderRadius: 4,
                  padding: 10,
                }}
              >
                <div className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                  MIN LIMIT
                </div>
                <div className="t-card-metric">{selectedSensor.minThreshold}</div>
              </div>
              <div
                style={{
                  background: 'var(--entropy-surface-dark)',
                  border: '1px solid var(--entropy-border)',
                  borderRadius: 4,
                  padding: 10,
                }}
              >
                <div className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                  MAX LIMIT
                </div>
                <div className="t-card-metric">{selectedSensor.maxThreshold}</div>
              </div>
            </div>

            <MultiChannelChart
              samples={samples.slice(-300)}
              height={180}
              series={[
                {
                  key: selectedSensor.key,
                  label: selectedSensor.label,
                  color: severityColor(selectedSensor.severity),
                  unit: selectedSensor.unit,
                  decimals: selectedSensor.key === 'VIB' || selectedSensor.key === 'ACCEL' ? 3 : 2,
                  accessor: (s) => {
                    switch (selectedSensor.key) {
                      case 'TEMP':
                        return s.temperature_c;
                      case 'VOLT':
                        return s.voltage_v;
                      case 'VIB':
                        return s.vibration_g;
                      case 'CURR':
                        return s.current_a;
                      case 'POWER':
                        return s.power_w;
                      case 'ACCEL':
                        return s.accel_mag_g;
                    }
                  },
                },
              ]}
            />

            <button
              type="button"
              className="hud-btn hud-btn-primary"
              style={{ justifyContent: 'center', height: 38 }}
              onClick={() => setSelectedSensor(null)}
            >
              CLOSE
            </button>
          </div>
        </div>
      )}
    </div>
  );
};
