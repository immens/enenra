import type {
  ConfigurationMutationAcceptedResponse, ConfigurationMutationOperationResponse,
  ConfigurationMutationRequest, ConfigurationResponse, DiagnosticEventsResponse,
  DiagnosticsOverviewResponse, HistoryResponse,
  DriverInputDiagnosticsResponse, InventoryControlAcceptedResponse, InventoryControlCommand,
  InventoryControlOperationResponse, InventoryControlRequest, InventoryDiagnosticsResponse,
  MaintenanceAcceptedResponse, MaintenanceDiagnosticsResponse, MaintenanceRequest,
  ManualTimeAcceptedResponse, ManualTimeOperationResponse, ManualTimeRequest,
  NetworkConfigurationAcceptedResponse, NetworkConfigurationOperationResponse, NetworkCredentialsRequest,
  NetworkDiagnosticsResponse, NetworkProfileRequest, PlatformDiagnosticsResponse, StationResponse, SystemHealthResponse,
  SystemTimeResponse, TimeZoneCatalogResponse, WeatherResponse,
} from './types';

type Update<T> = { value?: T; unchanged: boolean; etag?: string };

export type OwnerPasswordTransaction = 'create' | 'replace';
export type OwnerPasswordPayload = { current_password?: string; new_password?: string };

interface OwnerPasswordResponse {
  status: string;
}

export class MutationHttpError extends Error {
  constructor(
    operation: string,
    readonly statusCode: number,
    readonly retryAfterSeconds?: number,
  ) {
    super(`${operation} request failed: HTTP ${statusCode}`);
  }
}

async function fetchEntity<T>(path: string, etag?: string, signal?: AbortSignal): Promise<Update<T>> {
  const headers = new Headers();
  if (etag) headers.set('If-None-Match', etag);
  const controller = new AbortController();
  const abort = () => controller.abort(signal?.reason);
  if (signal?.aborted) abort();
  else signal?.addEventListener('abort', abort, { once: true });
  // Include response.json(): receiving headers alone does not complete a read.
  const timer = setTimeout(() => controller.abort(new DOMException('Read timed out; retrying is safe.', 'TimeoutError')), 10_000);
  try {
    const response = await fetch(path, { headers, signal: controller.signal, cache: 'no-store' });
    if (response.status === 304) return { unchanged: true, etag };
    if (!response.ok) throw new Error(`${path}: HTTP ${response.status}`);
    return {
      value: await response.json() as T,
      unchanged: false,
      etag: response.headers.get('ETag') ?? undefined,
    };
  } finally {
    clearTimeout(timer);
    signal?.removeEventListener('abort', abort);
  }
}

export interface GeocodingResult {
  id: number;
  name: string;
  latitude: number;
  longitude: number;
  timezone?: string;
  admin1?: string;
  country?: string;
}

function isLocation(value: unknown): value is GeocodingResult {
  if (!value || typeof value !== 'object') return false;
  const { id, name, latitude, longitude, timezone, admin1, country } = value as Partial<GeocodingResult>;
  return Number.isSafeInteger(id) && typeof name === 'string' && name.trim().length > 0 &&
    typeof latitude === 'number' && Math.abs(latitude) <= 90 &&
    typeof longitude === 'number' && Math.abs(longitude) <= 180 &&
    [timezone, admin1, country].every((part) => part === undefined || typeof part === 'string');
}

export async function searchLocations(name: string, language: string, signal: AbortSignal): Promise<GeocodingResult[]> {
  const endpoint = new URL('https://geocoding-api.open-meteo.com/v1/search');
  endpoint.search = new URLSearchParams({ name, count: '5', language, format: 'json' }).toString();
  const controller = new AbortController();
  const abort = () => controller.abort(signal.reason);
  if (signal.aborted) abort();
  else signal.addEventListener('abort', abort, { once: true });
  const timer = setTimeout(() => controller.abort(new DOMException('Search timed out', 'TimeoutError')), 10_000);
  try {
    const response = await fetch(endpoint, {
      signal: controller.signal, cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer',
    });
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    const payload: unknown = await response.json();
    if (payload && typeof payload === 'object' && !Array.isArray(payload)) {
      if (!('results' in payload)) return [];
      const results = payload.results;
      if (Array.isArray(results) && results.length <= 5 && results.every(isLocation)) return results;
    }
    throw new Error('Invalid location results');
  } finally {
    clearTimeout(timer);
    signal.removeEventListener('abort', abort);
  }
}

export const fetchStation = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<StationResponse>('/api/station', etag, signal);

// Serialize chart streams, including their response bodies. Start the timeout only at dispatch.
let historyTail = Promise.resolve();
export const fetchHistory = (metricId?: string, bucketCount?: number, etag?: string, signal?: AbortSignal) => {
  const parameters: string[] = [];
  if (metricId) parameters.push(`metric=${encodeURIComponent(metricId)}`);
  if (bucketCount !== undefined) parameters.push(`buckets=${bucketCount}`);
  const query = parameters.length === 0 ? '' : `?${parameters.join('&')}`;
  const read = () => {
    if (signal?.aborted) throw signal.reason;
    return fetchEntity<HistoryResponse>(`/api/history${query}`, etag, signal);
  };
  const result = historyTail.then(read);
  historyTail = result.then(() => {}, () => {});
  return result;
};

export const fetchWeather = (signal?: AbortSignal) =>
  fetchEntity<WeatherResponse>('/api/weather', undefined, signal);

export const fetchConfiguration = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<ConfigurationResponse>('/api/config', etag, signal);

export const fetchSystemHealth = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<SystemHealthResponse>('/api/diagnostics/system', etag, signal);

export const fetchPlatformDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<PlatformDiagnosticsResponse>('/api/diagnostics/platform', undefined, signal);

export const fetchDiagnosticsOverview = (signal?: AbortSignal) =>
  fetchEntity<DiagnosticsOverviewResponse>('/api/diagnostics/overview', undefined, signal);

export const fetchNetworkDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<NetworkDiagnosticsResponse>('/api/diagnostics/network', undefined, signal);

export const fetchSystemTime = (signal?: AbortSignal) =>
  fetchEntity<SystemTimeResponse>('/api/diagnostics/time', undefined, signal);

export const fetchTimeZoneCatalog = (signal?: AbortSignal) =>
  fetchEntity<TimeZoneCatalogResponse>('/api/time-zones', undefined, signal);

export const fetchManualTimeOperation = (signal?: AbortSignal) =>
  fetchEntity<ManualTimeOperationResponse>(
    '/api/time/synchronization-operation', undefined, signal,
  );

export const fetchDiagnosticEvents = (signal?: AbortSignal) =>
  fetchEntity<DiagnosticEventsResponse>('/api/diagnostics/events', undefined, signal);

export const fetchDriverInputDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<DriverInputDiagnosticsResponse>('/api/diagnostics/driver-inputs', undefined, signal);

export const fetchInventoryDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<InventoryDiagnosticsResponse>('/api/diagnostics/inventory', undefined, signal);

export const fetchMaintenanceDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<MaintenanceDiagnosticsResponse>('/api/diagnostics/maintenance', undefined, signal);

export const fetchInventoryControlOperation = (signal?: AbortSignal) =>
  fetchEntity<InventoryControlOperationResponse>(
    '/api/inventory/control-operation', undefined, signal,
  );

export const fetchNetworkConfigurationOperation = (signal?: AbortSignal) =>
  fetchEntity<NetworkConfigurationOperationResponse>(
    '/api/network/configuration-operation', undefined, signal,
  );

export const fetchConfigurationMutationOperation = (clientRequestId: number, signal?: AbortSignal) =>
  fetchEntity<ConfigurationMutationOperationResponse>(
    `/api/configuration-operation?client_request_id=${clientRequestId}`, undefined, signal,
  );

async function sendMutation<T>(
  path: string,
  payload: object,
  operation: string,
  signal?: AbortSignal,
  method: 'POST' | 'PATCH' = 'POST',
): Promise<T> {
  const response = await fetch(path, {
    method,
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
    throw new MutationHttpError(
      operation, response.status,
      Number.isFinite(retryAfterSeconds) ? retryAfterSeconds : undefined,
    );
  }
  return await response.json() as T;
}

export async function mutateConfiguration(
  payload: ConfigurationMutationRequest,
  signal?: AbortSignal,
): Promise<ConfigurationMutationAcceptedResponse> {
  return sendMutation<ConfigurationMutationAcceptedResponse>(
    '/api/config', payload, 'Configuration', signal, 'PATCH',
  );
}

async function mutateNetworkConfiguration(
  path: '/api/network/credentials' | '/api/network/profile',
  payload: NetworkCredentialsRequest | NetworkProfileRequest,
  signal?: AbortSignal,
): Promise<NetworkConfigurationAcceptedResponse> {
  return sendMutation<NetworkConfigurationAcceptedResponse>(
    path, payload, 'Network configuration', signal,
  );
}

export const mutateNetworkCredentials = (payload: NetworkCredentialsRequest, signal?: AbortSignal) =>
  mutateNetworkConfiguration('/api/network/credentials', payload, signal);

export const mutateNetworkProfile = (payload: NetworkProfileRequest, signal?: AbortSignal) =>
  mutateNetworkConfiguration('/api/network/profile', payload, signal);

export async function mutateInventoryControl(
  command: InventoryControlCommand,
  payload: InventoryControlRequest,
  signal?: AbortSignal,
): Promise<InventoryControlAcceptedResponse> {
  return sendMutation<InventoryControlAcceptedResponse>(
    `/api/inventory/${command}`, payload, 'Inventory control', signal,
  );
}

export async function mutateMaintenance(
  payload: MaintenanceRequest,
  signal?: AbortSignal,
): Promise<MaintenanceAcceptedResponse> {
  return sendMutation<MaintenanceAcceptedResponse>(
    '/api/maintenance/execute', payload, 'Maintenance', signal,
  );
}

export async function synchronizeManualTime(
  payload: ManualTimeRequest,
  signal?: AbortSignal,
): Promise<ManualTimeAcceptedResponse> {
  return sendMutation<ManualTimeAcceptedResponse>(
    '/api/time/synchronize', payload, 'Manual time', signal,
  );
}

export async function mutateOwnerPassword(
  transaction: OwnerPasswordTransaction,
  payload: OwnerPasswordPayload,
  signal?: AbortSignal,
): Promise<OwnerPasswordResponse> {
  return sendMutation<OwnerPasswordResponse>(
    `/api/owner-password/${transaction}`, payload, 'Device password', signal,
  );
}
