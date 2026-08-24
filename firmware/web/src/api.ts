import type {
  ConfigurationResponse, HistoryResponse, PlatformDiagnosticsResponse, StationResponse,
  SystemHealthResponse,
} from './types';

type Update<T> = { value?: T; unchanged: boolean; etag?: string };

async function fetchEntity<T>(path: string, etag?: string, signal?: AbortSignal): Promise<Update<T>> {
  const headers = new Headers();
  if (etag) headers.set('If-None-Match', etag);
  const response = await fetch(path, { headers, signal, cache: 'no-store' });
  if (response.status === 304) return { unchanged: true, etag };
  if (!response.ok) throw new Error(`${path}: HTTP ${response.status}`);
  return {
    value: await response.json() as T,
    unchanged: false,
    etag: response.headers.get('ETag') ?? undefined,
  };
}

export const fetchStation = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<StationResponse>('/api/station', etag, signal);

export const fetchHistory = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<HistoryResponse>('/api/history', etag, signal);

export const fetchConfiguration = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<ConfigurationResponse>('/api/config', etag, signal);

export const fetchSystemHealth = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<SystemHealthResponse>('/api/diagnostics/system', etag, signal);

export const fetchPlatformDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<PlatformDiagnosticsResponse>('/api/diagnostics/platform', undefined, signal);
