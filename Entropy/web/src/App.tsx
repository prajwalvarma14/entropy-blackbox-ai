import React, { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import {
  DevTerminalIcon,
  EntropyFramedPanel,
  MicrochipIcon,
  NavAlertIcon,
  NavChartIcon,
  NavPulseIcon,
  SyncStatusChip,
} from './components/EntropyChrome';
import {
  createEntropyRealtimeClient,
  fetchDiagnosticReports,
  fetchEcuSessions,
  fetchFaultEvents,
  fetchTableCounts,
  fetchTelemetrySamples,
  fetchTelemetrySamplesAfter,
  getSupabaseCredentials,
  resetSupabaseCredentials,
  saveSupabaseCredentials,
  type SupabaseCredentials,
} from './config/supabase';
import type {
  ApiQueryDiagnostic,
  ChartTimeWindowKey,
  DiagnosticReportRow,
  EcuSessionRow,
  FaultEventRow,
  TelemetrySampleRow,
} from './types/entropy';
import { ChartsView } from './views/ChartsView';
import { DeveloperView } from './views/DeveloperView';
import { FaultsView } from './views/FaultsView';
import { LiveDashboardView } from './views/LiveDashboardView';

type TabKey = 'LIVE' | 'CHARTS' | 'FAULTS' | 'DEV';

function mergeTelemetrySamples(
  existing: TelemetrySampleRow[],
  incoming: TelemetrySampleRow[],
  maxKeep = 3600
): TelemetrySampleRow[] {
  if (incoming.length === 0) return existing;
  const seen = new Set(existing.map((r) => r.id));
  const additions = incoming.filter((r) => !seen.has(r.id));
  if (additions.length === 0) return existing;
  const merged = [...existing, ...additions].sort((a, b) => a.id - b.id);
  return merged.length > maxKeep ? merged.slice(merged.length - maxKeep) : merged;
}

export const App: React.FC = () => {
  const [activeTab, setActiveTab] = useState<TabKey>('LIVE');
  const [creds, setCreds] = useState<SupabaseCredentials>(() => getSupabaseCredentials());
  const [sessions, setSessions] = useState<EcuSessionRow[]>([]);
  const [selectedSessionId, setSelectedSessionId] = useState<string>('');
  const [autoFollowLatest, setAutoFollowLatest] = useState<boolean>(true);
  const [samples, setSamples] = useState<TelemetrySampleRow[]>([]);
  const [faultEvents, setFaultEvents] = useState<FaultEventRow[]>([]);
  const [diagnosticReports, setDiagnosticReports] = useState<DiagnosticReportRow[]>([]);
  const [tableCounts, setTableCounts] = useState<Record<string, number | null>>({});
  const [diagnostics, setDiagnostics] = useState<ApiQueryDiagnostic[]>([]);
  const [timeWindow, setTimeWindow] = useState<ChartTimeWindowKey>('FULL');
  const [pollIntervalMs, setPollIntervalMs] = useState<number>(2000);
  const [isSyncing, setIsSyncing] = useState<boolean>(false);
  const [realtimeStatus, setRealtimeStatus] = useState<string>('CONNECTING');
  const [lastBatchBadge, setLastBatchBadge] = useState<{ count: number; via: string } | null>(null);
  const [lastError, setLastError] = useState<string>('');
  const [lastSyncAt, setLastSyncAt] = useState<string>('');
  const [selectedDevSample, setSelectedDevSample] = useState<TelemetrySampleRow | null>(null);

  const maxSampleIdRef = useRef<number>(0);
  const selectedSessionRef = useRef<string>('');
  const autoFollowRef = useRef<boolean>(true);
  const batchTimerRef = useRef<number | null>(null);

  selectedSessionRef.current = selectedSessionId;
  autoFollowRef.current = autoFollowLatest;

  useEffect(() => {
    maxSampleIdRef.current = samples.length > 0 ? samples[samples.length - 1].id : 0;
  }, [samples]);

  const flashBatchBadge = useCallback((count: number, via: string) => {
    if (count <= 0) return;
    setLastBatchBadge({ count, via });
    if (batchTimerRef.current) {
      window.clearTimeout(batchTimerRef.current);
    }
    batchTimerRef.current = window.setTimeout(() => {
      setLastBatchBadge(null);
    }, 3500);
  }, []);

  const pushDiagnostic = useCallback((d: ApiQueryDiagnostic) => {
    setDiagnostics((prev) => [d, ...prev].slice(0, 30));
  }, []);

  const loadFullSession = useCallback(
    async (overrideSessionId?: string) => {
      setIsSyncing(true);
      setLastError('');
      try {
        const sessRes = await fetchEcuSessions(creds, 50);
        pushDiagnostic(sessRes.diagnostic);
        setSessions(sessRes.data);

        const targetId =
          overrideSessionId ??
          (selectedSessionRef.current || sessRes.data[0]?.id || 'ALL');

        if (!selectedSessionRef.current && sessRes.data[0]?.id) {
          setSelectedSessionId(sessRes.data[0].id);
        }

        const [sampleRes, faultRes, diagRes, counts] = await Promise.all([
          fetchTelemetrySamples(creds, targetId, 1500),
          fetchFaultEvents(creds, targetId, 200),
          fetchDiagnosticReports(creds, targetId, 100),
          fetchTableCounts(creds),
        ]);

        pushDiagnostic(sampleRes.diagnostic);
        pushDiagnostic(faultRes.diagnostic);
        pushDiagnostic(diagRes.diagnostic);

        setSamples(sampleRes.data);
        setFaultEvents(faultRes.data);
        setDiagnosticReports(diagRes.data);
        setTableCounts(counts);
        setLastSyncAt(new Date().toLocaleTimeString('en-US', { hour12: false }));
      } catch (err) {
        if (err && typeof err === 'object' && 'diagnostic' in err) {
          pushDiagnostic((err as { diagnostic: ApiQueryDiagnostic }).diagnostic);
        }
        setLastError(err instanceof Error ? err.message : 'Supabase sync failed');
      } finally {
        setIsSyncing(false);
      }
    },
    [creds, pushDiagnostic]
  );

  const pollIncrementalDelta = useCallback(async () => {
    try {
      const sessRes = await fetchEcuSessions(creds, 20);
      setSessions(sessRes.data);

      const newestSessionId = sessRes.data[0]?.id;
      const currentSessionId = selectedSessionRef.current || newestSessionId || 'ALL';

      if (
        autoFollowRef.current &&
        newestSessionId &&
        currentSessionId !== 'ALL' &&
        newestSessionId !== currentSessionId
      ) {
        setSelectedSessionId(newestSessionId);
        await loadFullSession(newestSessionId);
        return;
      }

      const afterId = maxSampleIdRef.current;
      const [tailRes, faultRes, diagRes] = await Promise.all([
        afterId > 0
          ? fetchTelemetrySamplesAfter(creds, currentSessionId, afterId, 500)
          : fetchTelemetrySamples(creds, currentSessionId, 1500),
        fetchFaultEvents(creds, currentSessionId, 200),
        fetchDiagnosticReports(creds, currentSessionId, 100),
      ]);

      if (tailRes.data.length > 0) {
        setSamples((prev) => mergeTelemetrySamples(prev, tailRes.data));
        pushDiagnostic(tailRes.diagnostic);
        flashBatchBadge(tailRes.data.length, 'POLL');
      }
      setFaultEvents(faultRes.data);
      setDiagnosticReports(diagRes.data);
      setLastSyncAt(new Date().toLocaleTimeString('en-US', { hour12: false }));
      setLastError('');
    } catch (err) {
      setLastError(err instanceof Error ? err.message : 'Incremental poll failed');
    }
  }, [creds, flashBatchBadge, loadFullSession, pushDiagnostic]);

  useEffect(() => {
    void loadFullSession();
  }, [loadFullSession]);

  useEffect(() => {
    if (pollIntervalMs <= 0) return;
    const id = window.setInterval(() => {
      void pollIncrementalDelta();
    }, pollIntervalMs);
    return () => window.clearInterval(id);
  }, [pollIntervalMs, pollIncrementalDelta]);

  useEffect(() => {
    const client = createEntropyRealtimeClient(creds);
    setRealtimeStatus('CONNECTING');

    const channel = client
      .channel('entropy-live-telemetry')
      .on(
        'postgres_changes',
        { event: 'INSERT', schema: 'public', table: 'telemetry_samples' },
        (payload) => {
          const row = payload.new as TelemetrySampleRow;
          const activeId = selectedSessionRef.current;
          if (!activeId || activeId === 'ALL' || row.session_id === activeId) {
            setSamples((prev) => mergeTelemetrySamples(prev, [row]));
            setLastSyncAt(new Date().toLocaleTimeString('en-US', { hour12: false }));
            flashBatchBadge(1, 'WS');
          }
        }
      )
      .on(
        'postgres_changes',
        { event: 'INSERT', schema: 'public', table: 'ecu_sessions' },
        (payload) => {
          const newSess = payload.new as EcuSessionRow;
          setSessions((prev) => {
            if (prev.some((s) => s.id === newSess.id)) return prev;
            return [newSess, ...prev];
          });
          if (autoFollowRef.current && selectedSessionRef.current !== 'ALL') {
            setSelectedSessionId(newSess.id);
            void loadFullSession(newSess.id);
          }
        }
      )
      .on(
        'postgres_changes',
        { event: 'UPDATE', schema: 'public', table: 'ecu_sessions' },
        (payload) => {
          const updated = payload.new as EcuSessionRow;
          setSessions((prev) => prev.map((s) => (s.id === updated.id ? updated : s)));
        }
      )
      .on(
        'postgres_changes',
        { event: 'INSERT', schema: 'public', table: 'fault_events' },
        (payload) => {
          const ev = payload.new as FaultEventRow;
          const activeId = selectedSessionRef.current;
          if (!activeId || activeId === 'ALL' || ev.session_id === activeId) {
            setFaultEvents((prev) => (prev.some((f) => f.id === ev.id) ? prev : [ev, ...prev]));
          }
        }
      )
      .on(
        'postgres_changes',
        { event: 'INSERT', schema: 'public', table: 'diagnostic_reports' },
        (payload) => {
          const rep = payload.new as DiagnosticReportRow;
          const activeId = selectedSessionRef.current;
          if (!activeId || activeId === 'ALL' || rep.session_id === activeId) {
            setDiagnosticReports((prev) => [rep, ...prev]);
          }
        }
      )
      .subscribe((status) => {
        setRealtimeStatus(status);
      });

    return () => {
      void client.removeChannel(channel);
    };
  }, [creds, flashBatchBadge, loadFullSession]);

  const activeSession = useMemo(
    () => sessions.find((s) => s.id === selectedSessionId) ?? null,
    [sessions, selectedSessionId]
  );

  const syncChip = useMemo(() => {
    if (lastError) return { status: 'ERROR' as const, label: '✗ SYNC ERROR' };
    if (isSyncing) return { status: 'SYNCING' as const, label: '⟳ SYNCING...' };
    if (pollIntervalMs <= 0 && realtimeStatus !== 'SUBSCRIBED') {
      return { status: 'PAUSED' as const, label: '○ POLL PAUSED' };
    }
    const modeLabel =
      realtimeStatus === 'SUBSCRIBED'
        ? `● WS + ${pollIntervalMs > 0 ? `${pollIntervalMs / 1000}S` : 'MANUAL'}`
        : `● LIVE ${pollIntervalMs / 1000}S`;
    return {
      status: 'LIVE' as const,
      label: `${modeLabel}${lastSyncAt ? ` • ${lastSyncAt}` : ''}`,
    };
  }, [lastError, isSyncing, pollIntervalMs, realtimeStatus, lastSyncAt]);

  return (
    <div className="entropy-app-shell">
      <main className="entropy-main">
        {/* Top HUD Header */}
        <EntropyFramedPanel
          backgroundColor="var(--entropy-bg)"
          borderColor="rgba(38, 42, 49, 0.7)"
        >
          <div className="hud-topbar">
            <div className="hud-brand">
              <div className="hud-chip-icon">
                <MicrochipIcon color="var(--entropy-orange)" size={21} />
              </div>
              <div style={{ display: 'flex', flexDirection: 'column', gap: 2 }}>
                <div style={{ display: 'flex', alignItems: 'center', gap: 8, flexWrap: 'wrap' }}>
                  <span className="t-app-title" style={{ color: 'var(--entropy-text-primary)' }}>
                    ENTROPY
                  </span>
                  <span
                    className="pill"
                    style={{
                      color: 'var(--entropy-orange)',
                      border: '1px solid var(--entropy-orange-dim)',
                      background: 'var(--entropy-orange-badge-bg)',
                      fontSize: 9,
                      padding: '2px 6px',
                    }}
                  >
                    ENGINEER // DEV POV
                  </span>
                  {lastBatchBadge && (
                    <span
                      className="pill"
                      style={{
                        color: 'var(--entropy-nominal-green)',
                        border: '1px solid var(--entropy-nominal-green)',
                        background: 'rgba(45, 212, 191, 0.14)',
                        fontSize: 9,
                        padding: '2px 6px',
                      }}
                    >
                      +{lastBatchBadge.count} NEW ({lastBatchBadge.via})
                    </span>
                  )}
                </div>
                <span className="t-micro" style={{ color: 'var(--entropy-text-secondary)' }}>
                  // {activeSession?.device_name ?? 'SUPABASE STREAM'} •{' '}
                  {activeSession?.firmware_version ?? 'FW v2.1'} •{' '}
                  {activeSession ? `BOOT #${activeSession.boot_count ?? 1}` : `${sessions.length} SESSIONS`}
                </span>
              </div>
            </div>

            <div className="hud-controls">
              <select
                className="hud-select"
                value={selectedSessionId || 'ALL'}
                onChange={(e) => {
                  const next = e.target.value;
                  setSelectedSessionId(next);
                  const isNewest = next === sessions[0]?.id;
                  setAutoFollowLatest(isNewest);
                  void loadFullSession(next);
                }}
                aria-label="Select ECU session"
              >
                {sessions.map((s) => (
                  <option key={s.id} value={s.id}>
                    {s.device_name} • Boot #{s.boot_count ?? 1} •{' '}
                    {new Date(s.started_at).toLocaleString()}
                    {s.is_demo_mode ? ' [SIM]' : ''}
                  </option>
                ))}
                <option value="ALL">ALL SESSIONS ({sessions.length})</option>
              </select>

              <button
                type="button"
                className={`hud-btn ${autoFollowLatest ? 'hud-btn-amber' : ''}`}
                onClick={() => {
                  const next = !autoFollowLatest;
                  setAutoFollowLatest(next);
                  if (next && sessions[0]?.id && sessions[0].id !== selectedSessionId) {
                    setSelectedSessionId(sessions[0].id);
                    void loadFullSession(sessions[0].id);
                  }
                }}
                title="Automatically switch to newly started sessions from the phone app"
              >
                {autoFollowLatest ? '● AUTO-FOLLOW' : '○ PINNED'}
              </button>

              <select
                className="hud-select"
                value={pollIntervalMs}
                onChange={(e) => setPollIntervalMs(Number(e.target.value))}
                aria-label="Polling interval"
              >
                <option value={2000}>TAIL 2s</option>
                <option value={5000}>TAIL 5s</option>
                <option value={15000}>TAIL 15s</option>
                <option value={0}>WS ONLY</option>
              </select>

              <button
                type="button"
                className="hud-btn"
                onClick={() => void loadFullSession()}
                disabled={isSyncing}
              >
                REFRESH
              </button>

              <SyncStatusChip
                status={syncChip.status}
                label={syncChip.label}
                onClick={() => setActiveTab('DEV')}
              />
            </div>
          </div>
        </EntropyFramedPanel>

        {lastError && (
          <div
            style={{
              background: 'rgba(239, 68, 68, 0.14)',
              border: '1px solid var(--entropy-critical-red)',
              borderRadius: 4,
              padding: '9px 12px',
              display: 'flex',
              justifyContent: 'space-between',
              alignItems: 'center',
              gap: 10,
            }}
          >
            <span className="t-caption" style={{ color: 'var(--entropy-critical-red)' }}>
              SUPABASE REST ERROR: {lastError}
            </span>
            <button type="button" className="hud-btn" onClick={() => setActiveTab('DEV')}>
              CHECK API CONFIG
            </button>
          </div>
        )}

        {activeTab === 'LIVE' && (
          <LiveDashboardView
            session={activeSession}
            samples={samples}
            onOpenCharts={() => setActiveTab('CHARTS')}
            onOpenDevRow={(row) => {
              setSelectedDevSample(row);
              setActiveTab('DEV');
            }}
          />
        )}

        {activeTab === 'CHARTS' && (
          <ChartsView
            session={activeSession}
            samples={samples}
            timeWindow={timeWindow}
            onChangeTimeWindow={setTimeWindow}
          />
        )}

        {activeTab === 'FAULTS' && (
          <FaultsView
            session={activeSession}
            samples={samples}
            faultEvents={faultEvents}
            diagnosticReports={diagnosticReports}
          />
        )}

        {activeTab === 'DEV' && (
          <DeveloperView
            creds={creds}
            onUpdateCreds={(next) => {
              saveSupabaseCredentials(next);
              setCreds(next);
            }}
            onResetCreds={() => {
              resetSupabaseCredentials();
              setCreds(getSupabaseCredentials());
            }}
            session={activeSession}
            sessions={sessions}
            samples={samples}
            tableCounts={tableCounts}
            diagnostics={diagnostics}
            selectedSample={selectedDevSample}
            onSelectSample={setSelectedDevSample}
            onRefreshNow={() => void loadFullSession()}
          />
        )}
      </main>

      <nav className="bottom-nav-dock" aria-label="Primary telemetry views">
        <div className="bottom-nav-inner">
          <NavTab
            label="LIVE"
            active={activeTab === 'LIVE'}
            onClick={() => setActiveTab('LIVE')}
            icon={(color) => <NavPulseIcon color={color} />}
          />
          <NavTab
            label="CHARTS"
            active={activeTab === 'CHARTS'}
            onClick={() => setActiveTab('CHARTS')}
            icon={(color) => <NavChartIcon color={color} />}
          />
          <NavTab
            label="FAULTS"
            active={activeTab === 'FAULTS'}
            badgeCount={faultEvents.length}
            onClick={() => setActiveTab('FAULTS')}
            icon={(color) => <NavAlertIcon color={color} />}
          />
          <NavTab
            label="DEV // RAW"
            active={activeTab === 'DEV'}
            onClick={() => setActiveTab('DEV')}
            icon={(color) => <DevTerminalIcon color={color} />}
          />
        </div>
      </nav>
    </div>
  );
};

const NavTab: React.FC<{
  label: string;
  active: boolean;
  badgeCount?: number;
  onClick: () => void;
  icon: (color: string) => React.ReactNode;
}> = ({ label, active, badgeCount = 0, onClick, icon }) => {
  const iconColor = active ? 'var(--entropy-orange)' : 'var(--entropy-text-secondary)';
  return (
    <button
      type="button"
      className={`nav-tab ${active ? 'is-active' : ''}`}
      onClick={onClick}
    >
      <div className="nav-tab-bar" />
      <div style={{ position: 'relative', padding: '1px 6px' }}>
        {icon(iconColor)}
        {badgeCount > 0 && (
          <span
            style={{
              position: 'absolute',
              top: 0,
              right: 2,
              width: 7,
              height: 7,
              borderRadius: '50%',
              background: 'var(--entropy-critical-red)',
            }}
          />
        )}
      </div>
      <span
        className="t-micro"
        style={{
          fontSize: 9,
          fontWeight: active ? 700 : 500,
          color: active ? 'var(--entropy-orange)' : 'var(--entropy-text-muted)',
        }}
      >
        {label}
      </span>
    </button>
  );
};

export default App;
