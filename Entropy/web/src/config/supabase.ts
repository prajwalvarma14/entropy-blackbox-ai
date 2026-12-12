import { createClient, type SupabaseClient } from '@supabase/supabase-js';
import type {
  ApiQueryDiagnostic,
  DiagnosticReportRow,
  EcuSessionRow,
  FaultEventRow,
  TelemetrySampleRow,
} from '../types/entropy';

// Default Supabase project keys mirrored from app/src/main/java/com/example/entropy/data/SupabaseConfig.kt
export const DEFAULT_SUPABASE_URL = 'https://pgjdjebspppgtkfqapzx.supabase.co';
export const DEFAULT_SUPABASE_PUBLISHABLE_KEY =
  'sb_publishable_X5kSnJbH9deDYTpfL-MsUQ_0mu9sd8A';

const STORAGE_URL_KEY = 'entropy_supabase_url';
const STORAGE_KEY_KEY = 'entropy_supabase_key';

export interface SupabaseCredentials {
  url: string;
  publishableKey: string;
}

export function getSupabaseCredentials(): SupabaseCredentials {
  if (typeof window === 'undefined') {
    return { url: DEFAULT_SUPABASE_URL, publishableKey: DEFAULT_SUPABASE_PUBLISHABLE_KEY };
  }
  const url = window.localStorage.getItem(STORAGE_URL_KEY)?.trim() || DEFAULT_SUPABASE_URL;
  const publishableKey =
    window.localStorage.getItem(STORAGE_KEY_KEY)?.trim() || DEFAULT_SUPABASE_PUBLISHABLE_KEY;
  return { url: url.replace(/\/+$/, ''), publishableKey };
}

export function saveSupabaseCredentials(creds: SupabaseCredentials): void {
  if (typeof window === 'undefined') return;
  window.localStorage.setItem(STORAGE_URL_KEY, creds.url.trim().replace(/\/+$/, ''));
  window.localStorage.setItem(STORAGE_KEY_KEY, creds.publishableKey.trim());
}

export function resetSupabaseCredentials(): void {
  if (typeof window === 'undefined') return;
  window.localStorage.removeItem(STORAGE_URL_KEY);
  window.localStorage.removeItem(STORAGE_KEY_KEY);
}

interface RestResult<T> {
  data: T;
  diagnostic: ApiQueryDiagnostic;
  totalCount?: number;
}

async function restGet<T>(
  pathAndQuery: string,
  creds: SupabaseCredentials,
  options?: { withCount?: boolean }
): Promise<RestResult<T>> {
  const endpoint = `${creds.url}/rest/v1/${pathAndQuery}`;
  const t0 = performance.now();
  const headers: Record<string, string> = {
    apikey: creds.publishableKey,
    Accept: 'application/json',
  };
  if (creds.publishableKey.startsWith('eyJ')) {
    headers.Authorization = `Bearer ${creds.publishableKey}`;
  }
  if (options?.withCount) {
    headers.Prefer = 'count=exact';
  }

  try {
    const res = await fetch(endpoint, { method: 'GET', headers });
    const latencyMs = Math.round(performance.now() - t0);
    const timestamp = new Date().toLocaleTimeString('en-US', { hour12: false });

    if (!res.ok) {
      const errText = await res.text().catch(() => '');
      const errMsg = `HTTP ${res.status}: ${errText.slice(0, 140) || res.statusText}`;
      throw Object.assign(new Error(errMsg), {
        diagnostic: {
          endpoint: pathAndQuery,
          status: res.status,
          ok: false,
          latencyMs,
          rowCount: 0,
          timestamp,
          error: errMsg,
        } satisfies ApiQueryDiagnostic,
      });
    }

    const data = (await res.json()) as T;
    const contentRange = res.headers.get('content-range');
    let totalCount: number | undefined;
    if (contentRange && contentRange.includes('/')) {
      const totalStr = contentRange.split('/')[1];
      const parsed = Number(totalStr);
      if (Number.isFinite(parsed)) totalCount = parsed;
    }

    const rowCount = Array.isArray(data) ? data.length : 1;
    return {
      data,
      totalCount,
      diagnostic: {
        endpoint: pathAndQuery,
        status: res.status,
        ok: true,
        latencyMs,
        rowCount,
        timestamp,
      },
    };
  } catch (err) {
    const latencyMs = Math.round(performance.now() - t0);
    const timestamp = new Date().toLocaleTimeString('en-US', { hour12: false });
    if (err && typeof err === 'object' && 'diagnostic' in err) {
      throw err;
    }
    const msg = err instanceof Error ? err.message : 'Network error';
    throw Object.assign(new Error(msg), {
      diagnostic: {
        endpoint: pathAndQuery,
        status: 0,
        ok: false,
        latencyMs,
        rowCount: 0,
        timestamp,
        error: msg,
      } satisfies ApiQueryDiagnostic,
    });
  }
}

export async function fetchEcuSessions(
  creds: SupabaseCredentials,
  limit = 50
): Promise<RestResult<EcuSessionRow[]>> {
  return restGet<EcuSessionRow[]>(
    `ecu_sessions?select=*&order=started_at.desc&limit=${limit}`,
    creds,
    { withCount: true }
  );
}

/**
 * Fetches telemetry samples for a session (or all sessions if sessionId === 'ALL'),
 * ordering newest first and reversing to chronological order so large sessions get the latest N rows.
 */
export async function fetchTelemetrySamples(
  creds: SupabaseCredentials,
  sessionId: string,
  limit = 1500
): Promise<RestResult<TelemetrySampleRow[]>> {
  const filter = sessionId === 'ALL' ? '' : `session_id=eq.${encodeURIComponent(sessionId)}&`;
  const res = await restGet<TelemetrySampleRow[]>(
    `telemetry_samples?${filter}select=*&order=id.desc&limit=${limit}`,
    creds,
    { withCount: true }
  );
  return {
    ...res,
    data: [...res.data].reverse(),
  };
}

/**
 * Lightweight incremental tail query: fetches only rows newer than `afterId`.
 */
export async function fetchTelemetrySamplesAfter(
  creds: SupabaseCredentials,
  sessionId: string,
  afterId: number,
  limit = 500
): Promise<RestResult<TelemetrySampleRow[]>> {
  const sessionFilter = sessionId === 'ALL' ? '' : `session_id=eq.${encodeURIComponent(sessionId)}&`;
  return restGet<TelemetrySampleRow[]>(
    `telemetry_samples?${sessionFilter}id=gt.${afterId}&select=*&order=id.asc&limit=${limit}`,
    creds
  );
}

export function createEntropyRealtimeClient(creds: SupabaseCredentials): SupabaseClient {
  return createClient(creds.url, creds.publishableKey, {
    auth: {
      persistSession: false,
      autoRefreshToken: false,
    },
    realtime: {
      params: {
        eventsPerSecond: 20,
      },
    },
  });
}

export async function fetchFaultEvents(
  creds: SupabaseCredentials,
  sessionId: string,
  limit = 200
): Promise<RestResult<FaultEventRow[]>> {
  const filter = sessionId === 'ALL' ? '' : `session_id=eq.${encodeURIComponent(sessionId)}&`;
  return restGet<FaultEventRow[]>(
    `fault_events?${filter}select=*&order=id.desc&limit=${limit}`,
    creds,
    { withCount: true }
  );
}

export async function fetchDiagnosticReports(
  creds: SupabaseCredentials,
  sessionId: string,
  limit = 100
): Promise<RestResult<DiagnosticReportRow[]>> {
  const filter = sessionId === 'ALL' ? '' : `session_id=eq.${encodeURIComponent(sessionId)}&`;
  return restGet<DiagnosticReportRow[]>(
    `diagnostic_reports?${filter}select=*&order=id.desc&limit=${limit}`,
    creds,
    { withCount: true }
  );
}

export async function fetchTableCounts(
  creds: SupabaseCredentials
): Promise<Record<string, number | null>> {
  const tables = ['ecu_sessions', 'telemetry_samples', 'fault_events', 'diagnostic_reports'];
  const entries = await Promise.all(
    tables.map(async (table) => {
      try {
        const res = await restGet<Array<{ id: unknown }>>(`${table}?select=id&limit=1`, creds, {
          withCount: true,
        });
        return [table, res.totalCount ?? res.data.length] as const;
      } catch {
        return [table, null] as const;
      }
    })
  );
  return Object.fromEntries(entries);
}
