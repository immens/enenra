import type {
  ConfigurationResponse, HistoryResponse, PlatformDiagnosticsResponse, StationResponse,
  SystemHealthResponse,
} from './types';

type Update<T> = { value?: T; unchanged: boolean; etag?: string };

export type OwnerPasswordTransaction = 'create' | 'replace' | 'remove';
export type OwnerPasswordPayload = { current_password?: string; new_password?: string };

interface OwnerPasswordResponse {
  status: string;
}

export class OwnerPasswordMutationError extends Error {
  readonly statusCode: number;
  readonly retryAfterSeconds?: number;

  constructor(statusCode: number, retryAfterSeconds?: number) {
    super(`Owner password request failed: HTTP ${statusCode}`);
    this.statusCode = statusCode;
    this.retryAfterSeconds = retryAfterSeconds;
  }
}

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

export async function mutateOwnerPassword(
  transaction: OwnerPasswordTransaction,
  payload: OwnerPasswordPayload,
  signal?: AbortSignal,
): Promise<OwnerPasswordResponse> {
  const response = await fetch(`/api/owner-password/${transaction}`, {
    method: 'POST',
    headers: {
      'Content-Type': 'application/json',
      'X-Enenra-Request': '1',
    },
    body: JSON.stringify(payload),
    cache: 'no-store',
    credentials: 'omit',
    redirect: 'error',
    referrerPolicy: 'same-origin',
    signal,
  });
  if (!response.ok) {
    const retryHeader = response.headers.get('Retry-After');
    const retryAfterSeconds = retryHeader === null ? undefined : Number.parseInt(retryHeader, 10);
    throw new OwnerPasswordMutationError(
      response.status,
      Number.isFinite(retryAfterSeconds) ? retryAfterSeconds : undefined,
    );
  }
  return await response.json() as OwnerPasswordResponse;
}
