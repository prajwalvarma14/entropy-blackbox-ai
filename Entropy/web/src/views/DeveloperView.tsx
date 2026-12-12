import React, { useMemo, useState } from 'react';
import { EntropyFramedPanel, GradePill, ValidFlagsDots } from '../components/EntropyChrome';
import {
  DEFAULT_SUPABASE_PUBLISHABLE_KEY,
  DEFAULT_SUPABASE_URL,
  type SupabaseCredentials,
} from '../config/supabase';
import type {
  ApiQueryDiagnostic,
  EcuSessionRow,
  TelemetrySampleRow,
} from '../types/entropy';
import { inferFlags, normalizeGrade } from '../utils/telemetryEvaluator';

interface DeveloperViewProps {
  creds: SupabaseCredentials;
  onUpdateCreds: (next: SupabaseCredentials) => void;
  onResetCreds: () => void;
  session: EcuSessionRow | null;
  sessions: EcuSessionRow[];
  samples: TelemetrySampleRow[];
  tableCounts: Record<string, number | null>;
  diagnostics: ApiQueryDiagnostic[];
  selectedSample: TelemetrySampleRow | null;
  onSelectSample: (s: TelemetrySampleRow) => void;
  onRefreshNow: () => void;
}

export const DeveloperView: React.FC<DeveloperViewProps> = ({
  creds,
  onUpdateCreds,
  onResetCreds,
  session,
  sessions,
  samples,
  tableCounts,
  diagnostics,
  selectedSample,
  onSelectSample,
  onRefreshNow,
}) => {
  const [urlInput, setUrlInput] = useState(creds.url);
  const [keyInput, setKeyInput] = useState(creds.publishableKey);
  const [searchFilter, setSearchFilter] = useState('');
  const [onlyAnomalies, setOnlyAnomalies] = useState(false);
  const [copiedId, setCopiedId] = useState<string | null>(null);

  const activeSample = selectedSample ?? (samples.length ? samples[samples.length - 1] : null);
  const flags = inferFlags(activeSample);

  const filteredSamples = useMemo(() => {
    const q = searchFilter.trim().toLowerCase();
    return [...samples]
      .reverse()
      .filter((s) => {
        if (onlyAnomalies && !s.is_anomaly && normalizeGrade(s.grade) === 'NORMAL') {
          return false;
        }
        if (!q) return true;
        return (
          String(s.id).includes(q) ||
          (s.phone_time ?? '').toLowerCase().includes(q) ||
          (s.device_timestamp ?? '').toLowerCase().includes(q) ||
          (s.grade ?? '').toLowerCase().includes(q) ||
          JSON.stringify(s.raw_json ?? {}).toLowerCase().includes(q)
        );
      })
      .slice(0, 250);
  }, [samples, searchFilter, onlyAnomalies]);

  const bitRows = [
    { bit: 0, mask: '0x01', name: 'TEMP (MAX6675)', field: 'temperature_c', val: activeSample?.temperature_c },
    { bit: 1, mask: '0x02', name: 'VIB (MPU6050 RMS)', field: 'vibration_g', val: activeSample?.vibration_g },
    { bit: 2, mask: '0x04', name: 'VOLT (Divider ADC)', field: 'voltage_v', val: activeSample?.voltage_v },
    { bit: 3, mask: '0x08', name: 'CURR (Shunt / Hall)', field: 'current_a', val: activeSample?.current_a },
    { bit: 4, mask: '0x10', name: 'ACCEL (MPU6050 |a|)', field: 'accel_mag_g', val: activeSample?.accel_mag_g },
  ];

  const handleCopyJson = async (label: string, content: string) => {
    try {
      await navigator.clipboard.writeText(content);
      setCopiedId(label);
      setTimeout(() => setCopiedId(null), 1500);
    } catch {
      // ignore clipboard restrictions
    }
  };

  return (
    <div style={{ display: 'flex', flexDirection: 'column', gap: 14 }}>
      {/* Row 1: Supabase Connection + Table Row Counts */}
      <div className="two-col-grid">
        <EntropyFramedPanel>
          <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center' }}>
              <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                SUPABASE REST ENDPOINT & API KEYS
              </span>
              <span className="t-micro" style={{ color: 'var(--entropy-nominal-green)' }}>
                {creds.url === DEFAULT_SUPABASE_URL ? 'APP DEFAULT KEYS' : 'CUSTOM OVERRIDE'}
              </span>
            </div>

            <div style={{ display: 'flex', flexDirection: 'column', gap: 6 }}>
              <label className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                SUPABASE_URL
              </label>
              <input
                className="hud-input"
                value={urlInput}
                onChange={(e) => setUrlInput(e.target.value)}
                placeholder={DEFAULT_SUPABASE_URL}
              />
              <label className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                SUPABASE_PUBLISHABLE_KEY
              </label>
              <input
                className="hud-input"
                value={keyInput}
                onChange={(e) => setKeyInput(e.target.value)}
                placeholder={DEFAULT_SUPABASE_PUBLISHABLE_KEY}
              />
            </div>

            <div style={{ display: 'flex', gap: 8, flexWrap: 'wrap' }}>
              <button
                type="button"
                className="hud-btn hud-btn-primary"
                onClick={() => onUpdateCreds({ url: urlInput, publishableKey: keyInput })}
              >
                APPLY & RECONNECT
              </button>
              <button
                type="button"
                className="hud-btn"
                onClick={() => {
                  setUrlInput(DEFAULT_SUPABASE_URL);
                  setKeyInput(DEFAULT_SUPABASE_PUBLISHABLE_KEY);
                  onResetCreds();
                }}
              >
                RESET TO APP KEYS
              </button>
              <button type="button" className="hud-btn" onClick={onRefreshNow}>
                TEST / POLL NOW
              </button>
            </div>

            {/* Table counts */}
            <div className="two-col-grid">
              {Object.entries(tableCounts).map(([table, count]) => (
                <div
                  key={table}
                  style={{
                    background: 'var(--entropy-surface-dark)',
                    border: '1px solid var(--entropy-border)',
                    borderRadius: 3,
                    padding: '6px 10px',
                    display: 'flex',
                    justifyContent: 'space-between',
                    alignItems: 'center',
                  }}
                >
                  <span className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                    {table}
                  </span>
                  <span
                    className="t-caption"
                    style={{
                      color: count === null ? 'var(--entropy-critical-red)' : 'var(--entropy-text-primary)',
                      fontWeight: 700,
                    }}
                  >
                    {count === null ? 'ERR' : count}
                  </span>
                </div>
              ))}
            </div>
          </div>
        </EntropyFramedPanel>

        {/* Session & Bitmask Inspector */}
        <EntropyFramedPanel>
          <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
            <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
              ECU_SESSIONS METADATA & VALID_FLAGS BITMASK
            </span>

            {session ? (
              <div className="two-col-grid">
                <MetaCell label="SESSION UUID" value={session.id.slice(0, 18) + '...'} />
                <MetaCell label="DEVICE" value={`${session.device_name} (${session.device_address ?? '—'})`} />
                <MetaCell label="FIRMWARE / PROTO" value={`${session.firmware_version ?? '—'} • ${session.protocol ?? '—'}`} />
                <MetaCell label="BOOT # / NVS THR" value={`#${session.boot_count ?? '—'} • ${session.nvs_threshold?.toFixed(6) ?? '—'}`} />
                <MetaCell label="STARTED_AT" value={new Date(session.started_at).toLocaleString()} />
                <MetaCell label="MODE / ENDED" value={`${session.is_demo_mode ? 'DEMO' : 'LIVE'} • ${session.ended_at ? new Date(session.ended_at).toLocaleTimeString() : 'OPEN'}`} />
              </div>
            ) : (
              <div className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                Viewing ALL {sessions.length} sessions aggregated. Select a specific session in the top bar for per-boot NVS metadata.
              </div>
            )}

            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center', flexWrap: 'wrap', gap: 8 }}>
              <span className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                ACTIVE ROW #{activeSample?.id ?? '—'} BITMASK:
              </span>
              <ValidFlagsDots flags={flags} showLabels />
            </div>

            <div className="dev-table-wrap">
              <table className="dev-table">
                <thead>
                  <tr>
                    <th>Bit</th>
                    <th>Mask</th>
                    <th>Channel</th>
                    <th>Column</th>
                    <th>Wired</th>
                    <th>Value</th>
                  </tr>
                </thead>
                <tbody>
                  {bitRows.map((b) => {
                    const on = (flags & (1 << b.bit)) !== 0;
                    return (
                      <tr key={b.bit}>
                        <td>{b.bit}</td>
                        <td>{b.mask}</td>
                        <td>{b.name}</td>
                        <td style={{ color: 'var(--entropy-text-secondary)' }}>{b.field}</td>
                        <td
                          style={{
                            color: on
                              ? 'var(--entropy-nominal-green)'
                              : 'var(--entropy-text-muted)',
                            fontWeight: 700,
                          }}
                        >
                          {on ? '1 (ON)' : '0 (OFF)'}
                        </td>
                        <td>{typeof b.val === 'number' ? b.val.toFixed(4) : 'null'}</td>
                      </tr>
                    );
                  })}
                </tbody>
              </table>
            </div>
          </div>
        </EntropyFramedPanel>
      </div>

      {/* Row 2: HTTP / PostgREST Telemetry Log */}
      <EntropyFramedPanel>
        <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 8 }}>
          <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
            POSTGREST API DIAGNOSTICS (LAST {diagnostics.length} QUERIES)
          </span>
          <div className="dev-table-wrap" style={{ maxHeight: 180 }}>
            <table className="dev-table">
              <thead>
                <tr>
                  <th>Time</th>
                  <th>Status</th>
                  <th>Latency</th>
                  <th>Rows</th>
                  <th>Path & Query</th>
                </tr>
              </thead>
              <tbody>
                {diagnostics.map((d, idx) => (
                  <tr key={`${d.timestamp}-${idx}`}>
                    <td>{d.timestamp}</td>
                    <td
                      style={{
                        color: d.ok
                          ? 'var(--entropy-nominal-green)'
                          : 'var(--entropy-critical-red)',
                        fontWeight: 700,
                      }}
                    >
                      {d.ok ? `HTTP ${d.status}` : d.error ?? `ERR ${d.status}`}
                    </td>
                    <td>{d.latencyMs} ms</td>
                    <td>{d.rowCount}</td>
                    <td style={{ color: 'var(--entropy-text-secondary)' }}>{d.endpoint}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        </div>
      </EntropyFramedPanel>

      {/* Row 3: Packet Stream Table + Raw JSON Inspector */}
      <div className="two-col-grid">
        <EntropyFramedPanel>
          <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
            <div
              style={{
                display: 'flex',
                justifyContent: 'space-between',
                alignItems: 'center',
                flexWrap: 'wrap',
                gap: 8,
              }}
            >
              <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                TELEMETRY_SAMPLES STREAM ({filteredSamples.length})
              </span>
              <div style={{ display: 'flex', gap: 8, alignItems: 'center' }}>
                <input
                  className="hud-input"
                  style={{ width: 170 }}
                  placeholder="Filter id / time / json..."
                  value={searchFilter}
                  onChange={(e) => setSearchFilter(e.target.value)}
                />
                <button
                  type="button"
                  className={`hud-btn ${onlyAnomalies ? 'hud-btn-amber' : ''}`}
                  onClick={() => setOnlyAnomalies((v) => !v)}
                >
                  ANOMALIES ONLY
                </button>
              </div>
            </div>

            <div className="dev-table-wrap" style={{ maxHeight: 380 }}>
              <table className="dev-table">
                <thead>
                  <tr>
                    <th>ID</th>
                    <th>Phone Time</th>
                    <th>Dev TS</th>
                    <th>Temp</th>
                    <th>Volt</th>
                    <th>Vib</th>
                    <th>MSE</th>
                    <th>Flags</th>
                    <th>Grade</th>
                  </tr>
                </thead>
                <tbody>
                  {filteredSamples.map((row) => {
                    const isSel = activeSample?.id === row.id;
                    return (
                      <tr
                        key={row.id}
                        className={isSel ? 'is-selected' : ''}
                        onClick={() => onSelectSample(row)}
                      >
                        <td style={{ fontWeight: 700 }}>#{row.id}</td>
                        <td>{row.phone_time ?? '—'}</td>
                        <td style={{ color: 'var(--entropy-text-secondary)' }}>
                          {row.device_timestamp ?? '—'}
                        </td>
                        <td>{row.temperature_c !== null ? row.temperature_c.toFixed(1) : '—'}</td>
                        <td>{row.voltage_v !== null ? row.voltage_v.toFixed(2) : '—'}</td>
                        <td>{row.vibration_g !== null ? row.vibration_g.toFixed(3) : '—'}</td>
                        <td style={{ color: 'var(--entropy-orange)' }}>
                          {row.mse !== null ? row.mse.toFixed(4) : '—'}
                        </td>
                        <td>{row.valid_flags ?? '—'}</td>
                        <td>
                          <GradePill grade={normalizeGrade(row.grade)} />
                        </td>
                      </tr>
                    );
                  })}
                </tbody>
              </table>
            </div>
          </div>
        </EntropyFramedPanel>

        <EntropyFramedPanel>
          <div style={{ padding: 14, display: 'flex', flexDirection: 'column', gap: 10 }}>
            <div style={{ display: 'flex', justifyContent: 'space-between', alignItems: 'center' }}>
              <span className="t-section-header" style={{ color: 'var(--entropy-text-body)' }}>
                RAW_JSON PAYLOAD INSPECTOR {activeSample ? `// ROW #${activeSample.id}` : ''}
              </span>
              {activeSample && (
                <button
                  type="button"
                  className="hud-btn"
                  onClick={() =>
                    handleCopyJson('row', JSON.stringify(activeSample, null, 2))
                  }
                >
                  {copiedId === 'row' ? 'COPIED!' : 'COPY FULL ROW'}
                </button>
              )}
            </div>

            {activeSample ? (
              <>
                <div className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                  recorded_at: {activeSample.recorded_at} • session_id: {activeSample.session_id}
                </div>
                <pre className="json-pre" style={{ maxHeight: 350 }}>
                  {JSON.stringify(activeSample.raw_json ?? activeSample, null, 2)}
                </pre>
              </>
            ) : (
              <div className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
                Select any row from the telemetry_samples table to inspect its raw ESP32 JSON packet.
              </div>
            )}
          </div>
        </EntropyFramedPanel>
      </div>
    </div>
  );
};

const MetaCell: React.FC<{ label: string; value: string }> = ({ label, value }) => (
  <div
    style={{
      background: 'var(--entropy-surface-dark)',
      border: '1px solid var(--entropy-border)',
      borderRadius: 3,
      padding: '6px 9px',
    }}
  >
    <div className="t-micro" style={{ color: 'var(--entropy-text-muted)' }}>
      {label}
    </div>
    <div className="t-caption" style={{ color: 'var(--entropy-text-primary)', fontWeight: 600 }}>
      {value}
    </div>
  </div>
);
