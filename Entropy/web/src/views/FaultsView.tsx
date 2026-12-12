import React, { useMemo, useState } from 'react';
import { EntropyFramedPanel, GradePill } from '../components/EntropyChrome';
import type {
  DiagnosticReportRow,
  EcuSessionRow,
  FaultEventRow,
  SeverityGrade,
  TelemetrySampleRow,
} from '../types/entropy';
import {
  countHardwareFaults,
  downloadFaultsCsv,
  gradeColor,
  normalizeGrade,
  translatePrimaryFault,
} from '../utils/telemetryEvaluator';

interface FaultsViewProps {
  session: EcuSessionRow | null;
  samples: TelemetrySampleRow[];
  faultEvents: FaultEventRow[];
  diagnosticReports: DiagnosticReportRow[];
}

export const FaultsView: React.FC<FaultsViewProps> = ({
  session,
  samples,
  faultEvents,
  diagnosticReports,
}) => {
  const [gradeFilter, setGradeFilter] = useState<SeverityGrade | null>(null);
  const [selectedEvent, setSelectedEvent] = useState<FaultEventRow | null>(null);

  const filteredEvents = useMemo(() => {
    if (!gradeFilter) return faultEvents;
    return faultEvents.filter((e) => normalizeGrade(e.grade) === gradeFilter);
  }, [faultEvents, gradeFilter]);

  const anomalySamplesCount = useMemo(
    () => samples.filter((s) => s.is_anomaly || normalizeGrade(s.grade) !== 'NORMAL').length,
    [samples]
  );

  const hwFaults = useMemo(() => countHardwareFaults(samples), [samples]);

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 14 }}>
      {/* Session Stats Bar */}
      <div
        style={{
          background: 'var(--entropy-surface)',
          border: '1px solid var(--entropy-border)',
          borderRadius: 4,
          padding: '10px 14px',
          display: 'flex',
          justifyContent: 'space-between',
          alignItems: 'center',
          flexWrap: 'wrap',
          gap: 10,
        }}
      >
        <span className="t-caption" style={{ color: 'var(--entropy-text-primary)', fontWeight: 700 }}>
          {faultEvents.length} fault events | {anomalySamplesCount} anomalous samples | {hwFaults}{' '}
          hw threshold breaches | Boot #{session?.boot_count ?? '—'}
        </span>
        <button
          type="button"
          className="hud-btn hud-btn-primary"
          onClick={() => downloadFaultsCsv(faultEvents, session?.device_name ?? 'all')}
          disabled={faultEvents.length === 0}
        >
          EXPORT FAULT REPORT (CSV)
        </button>
      </div>

      {/* Severity Filter Chips */}
      <div style={{ display: 'flex', gap: 6, flexWrap: 'wrap' }}>
        <button
          type="button"
          className={`hud-btn ${gradeFilter === null ? 'hud-btn-primary' : ''}`}
          onClick={() => setGradeFilter(null)}
        >
          ALL ({faultEvents.length})
        </button>
        {(['LOW', 'MEDIUM', 'HIGH', 'CRITICAL'] as SeverityGrade[]).map((g) => (
          <button
            key={g}
            type="button"
            className={`hud-btn ${gradeFilter === g ? 'hud-btn-primary' : ''}`}
            onClick={() => setGradeFilter(gradeFilter === g ? null : g)}
          >
            {g}
          </button>
        ))}
      </div>

      {/* Fault Events List */}
      <EntropyFramedPanel>
        <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
          <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
            FAULT_EVENTS LOG ({filteredEvents.length})
          </span>

          {filteredEvents.length === 0 ? (
            <div
              style={{
                background: 'var(--entropy-surface-dark)',
                border: '1px solid rgba(45, 212, 191, 0.35)',
                borderRadius: 4,
                padding: 16,
                display: 'flex',
                flexDirection: 'column',
                gap: 4,
              }}
            >
              <span
                className="t-caption"
                style={{ color: 'var(--entropy-nominal-green)', fontWeight: 700 }}
              >
                ● NO FAULT EVENTS RECORDED IN SUPABASE FOR THIS FILTER
              </span>
              <span className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                Checked table `fault_events` for session {session?.id ?? 'ALL'}.
              </span>
            </div>
          ) : (
            <div style={{ display: 'flex', flexDirection: 'column', gap: 8 }}>
              {filteredEvents.map((ev) => {
                const g = normalizeGrade(ev.grade);
                const color = gradeColor(g);
                return (
                  <div
                    key={ev.id}
                    onClick={() => setSelectedEvent(ev)}
                    style={{
                      display: 'flex',
                      background: 'var(--entropy-surface-dark)',
                      border: '1px solid var(--entropy-border)',
                      borderRadius: 4,
                      overflow: 'hidden',
                      cursor: 'pointer',
                    }}
                  >
                    <div style={{ width: 5, background: color, flexShrink: 0 }} />
                    <div
                      style={{
                        flex: 1,
                        padding: '10px 12px',
                        display: 'flex',
                        justifyContent: 'space-between',
                        alignItems: 'center',
                        gap: 10,
                        flexWrap: 'wrap',
                      }}
                    >
                      <div style={{ display: 'flex', flexDirection: 'column', gap: 4 }}>
                        <span className="t-caption" style={{ color: 'var(--entropy-text-primary)', fontWeight: 700 }}>
                          {ev.event_time ?? ev.created_at ?? '—'} •{' '}
                          {translatePrimaryFault(ev.primary_sensor)}
                        </span>
                        <span className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                          T={ev.temp_snapshot ?? '—'}  V={ev.volt_snapshot ?? '—'}  Vib=
                          {ev.vib_snapshot ?? '—'}  I={ev.curr_snapshot ?? '—'}  Acc=
                          {ev.accel_snapshot ?? '—'}
                        </span>
                        <span className="t-micro" style={{ color, fontWeight: 700 }}>
                          MSE {(ev.mse_ratio ?? 0).toFixed(2)}× threshold • Score{' '}
                          {(ev.severity_score ?? 0).toFixed(1)}/10
                        </span>
                      </div>
                      <GradePill grade={g} />
                    </div>
                  </div>
                );
              })}
            </div>
          )}
        </div>
      </EntropyFramedPanel>

      {/* Diagnostic Reports Table (Watchdog / Self-Test / Fusion) */}
      <EntropyFramedPanel>
        <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
          <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
            DIAGNOSTIC_REPORTS ({diagnosticReports.length})
          </span>

          {diagnosticReports.length === 0 ? (
            <div
              className="t-micro"
              style={{
                padding: 12,
                background: 'var(--entropy-surface-dark)',
                border: '1px solid var(--entropy-border)',
                borderRadius: 4,
                color: 'var(--entropy-text-secondary)',
              }}
            >
              No self-test, sensor-fusion, or watchdog diagnostic reports uploaded yet.
            </div>
          ) : (
            <div className="dev-table-wrap">
              <table className="dev-table">
                <thead>
                  <tr>
                    <th>Check Type</th>
                    <th>Status / Code</th>
                    <th>Healthy</th>
                    <th>MSE</th>
                    <th>Threshold</th>
                    <th>Summary</th>
                    <th>Raw Payload</th>
                  </tr>
                </thead>
                <tbody>
                  {diagnosticReports.map((rep, idx) => (
                    <tr key={rep.id ?? idx}>
                      <td style={{ fontWeight: 700 }}>{rep.check_type}</td>
                      <td>{rep.status_or_code}</td>
                      <td
                        style={{
                          color:
                            rep.is_healthy === true
                              ? 'var(--entropy-nominal-green)'
                              : rep.is_healthy === false
                                ? 'var(--entropy-critical-red)'
                                : 'var(--entropy-text-muted)',
                        }}
                      >
                        {rep.is_healthy === null ? '—' : rep.is_healthy ? 'PASS' : 'FAIL'}
                      </td>
                      <td>{rep.mse_value !== null ? rep.mse_value.toFixed(4) : '—'}</td>
                      <td>{rep.threshold_value !== null ? rep.threshold_value.toFixed(4) : '—'}</td>
                      <td>{rep.summary ?? '—'}</td>
                      <td style={{ color: 'var(--entropy-text-secondary)' }}>
                        {rep.raw_payload ?? '—'}
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </div>
          )}
        </div>
      </EntropyFramedPanel>

      {/* Detail Modal */}
      {selectedEvent && (
        <div className="modal-backdrop" onClick={() => setSelectedEvent(null)}>
          <div className="modal-card" onClick={(e) => e.stopPropagation()}>
            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center' }}>
              <span
                className="t-section-header"
                style={{ color: gradeColor(normalizeGrade(selectedEvent.grade)) }}
              >
                {translatePrimaryFault(selectedEvent.primary_sensor)}
              </span>
              <GradePill grade={normalizeGrade(selectedEvent.grade)} />
            </div>

            <div className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
              Event ID: {selectedEvent.id} • Time: {selectedEvent.event_time ?? '—'} • Boot #
              {selectedEvent.boot_count ?? '—'} • Uptime: {selectedEvent.uptime_ms ?? '—'}ms
            </div>

            <div className="t-caption">
              MSE {(selectedEvent.mse ?? 0).toFixed(4)} vs Thr{' '}
              {(selectedEvent.threshold ?? 0).toFixed(4)} (
              {(selectedEvent.mse_ratio ?? 0).toFixed(2)}×) • Confidence{' '}
              {Math.round((selectedEvent.confidence ?? 0) * 100)}% • Trend{' '}
              {selectedEvent.trend ?? '—'}
            </div>

            <div className="sensor-grid">
              <SnapBox label="TEMP" value={selectedEvent.temp_snapshot} />
              <SnapBox label="BATTERY" value={selectedEvent.volt_snapshot} />
              <SnapBox label="VIB" value={selectedEvent.vib_snapshot} />
              <SnapBox label="CURRENT" value={selectedEvent.curr_snapshot} />
              <SnapBox label="ACCEL" value={selectedEvent.accel_snapshot} />
              <SnapBox
                label="SEVERITY"
                value={`${(selectedEvent.severity_score ?? 0).toFixed(1)}/10`}
              />
            </div>

            <button
              type="button"
              className="hud-btn hud-btn-primary"
              style={{ justifyContent: 'center', height: 38 }}
              onClick={() => setSelectedEvent(null)}
            >
              CLOSE
            </button>
          </div>
        </div>
      )}
    </div>
  );
};

const SnapBox: React.FC<{ label: string; value: string | null }> = ({ label, value }) => (
  <div
    style={{
      background: 'var(--entropy-surface-dark)',
      border: '1px solid var(--entropy-border)',
      borderRadius: 3,
      padding: 8,
    }}
  >
    <div className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
      {label}
    </div>
    <div className="t-caption" style={{ fontWeight: 700 }}>
      {value ?? '—'}
    </div>
  </div>
);
