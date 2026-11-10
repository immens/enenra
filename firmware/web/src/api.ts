import type {
  AmbientLightDiagnosticsResponse, AssessmentDiagnosticsResponse,
  ConfigurationMutationAcceptedResponse, ConfigurationMutationOperationResponse,
  ConfigurationMutationRequest, ConfigurationResponse, DiagnosticEventsResponse, HistoryResponse,
  DriverInputDiagnosticsResponse, InventoryControlAcceptedResponse, InventoryControlCommand,
  InventoryControlOperationResponse, InventoryControlRequest, InventoryDiagnosticsResponse,
  MaintenanceAcceptedResponse, MaintenanceDiagnosticsResponse, MaintenanceRequest,
  ManualTimeAcceptedResponse, ManualTimeOperationResponse, ManualTimeRequest,
  NetworkConfigurationAcceptedResponse, NetworkConfigurationOperationResponse, NetworkCredentialsRequest,
  NetworkDiagnosticsResponse, NetworkProfileRequest,
  MqttDiagnosticsResponse, PlatformDiagnosticsResponse, StationResponse, SystemHealthResponse,
  SystemTimeResponse, TimeZoneCatalogResponse, WeatherResponse,
} from './types';

type Update<T> = { value?: T; unchanged: boolean; etag?: string };

export type OwnerPasswordTransaction = 'create' | 'replace';
export type OwnerPasswordPayload = { current_password?: string; new_password?: string };

interface OwnerPasswordResponse {
  status: string;
}

export class OwnerPasswordMutationError extends Error {
  readonly statusCode: number;
  readonly retryAfterSeconds?: number;

  constructor(statusCode: number, retryAfterSeconds?: number) {
    super(`Device password request failed: HTTP ${statusCode}`);
    this.statusCode = statusCode;
    this.retryAfterSeconds = retryAfterSeconds;
  }
}

export class NetworkConfigurationMutationError extends Error {
  readonly statusCode: number;
  readonly retryAfterSeconds?: number;

  constructor(statusCode: number, retryAfterSeconds?: number) {
    super(`Network configuration request failed: HTTP ${statusCode}`);
    this.statusCode = statusCode;
    this.retryAfterSeconds = retryAfterSeconds;
  }
}

export class ConfigurationMutationError extends Error {
  readonly statusCode: number;
  readonly retryAfterSeconds?: number;

  constructor(statusCode: number, retryAfterSeconds?: number) {
    super(`Configuration request failed: HTTP ${statusCode}`);
    this.statusCode = statusCode;
    this.retryAfterSeconds = retryAfterSeconds;
  }
}

export class InventoryControlMutationError extends Error {
  readonly statusCode: number;
  readonly retryAfterSeconds?: number;

  constructor(statusCode: number, retryAfterSeconds?: number) {
    super(`Inventory control request failed: HTTP ${statusCode}`);
    this.statusCode = statusCode;
    this.retryAfterSeconds = retryAfterSeconds;
  }
}

export class MaintenanceMutationError extends Error {
  readonly statusCode: number;
  readonly retryAfterSeconds?: number;

  constructor(statusCode: number, retryAfterSeconds?: number) {
    super(`Maintenance request failed: HTTP ${statusCode}`);
    this.statusCode = statusCode;
    this.retryAfterSeconds = retryAfterSeconds;
  }
}

export class ManualTimeMutationError extends Error {
  readonly statusCode: number;
  readonly retryAfterSeconds?: number;

  constructor(statusCode: number, retryAfterSeconds?: number) {
    super(`Manual time request failed: HTTP ${statusCode}`);
    this.statusCode = statusCode;
    this.retryAfterSeconds = retryAfterSeconds;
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

export const fetchStation = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<StationResponse>('/api/station', etag, signal);

export const fetchHistory = (metricId?: string, bucketCount?: number, etag?: string, signal?: AbortSignal) => {
  const parameters: string[] = [];
  if (metricId) parameters.push(`metric=${encodeURIComponent(metricId)}`);
  if (bucketCount !== undefined) parameters.push(`buckets=${bucketCount}`);
  const query = parameters.length === 0 ? '' : `?${parameters.join('&')}`;
  return fetchEntity<HistoryResponse>(`/api/history${query}`, etag, signal);
};

export const fetchWeather = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<WeatherResponse>('/api/weather', etag, signal);

export const fetchConfiguration = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<ConfigurationResponse>('/api/config', etag, signal);

export const fetchSystemHealth = (etag?: string, signal?: AbortSignal) =>
  fetchEntity<SystemHealthResponse>('/api/diagnostics/system', etag, signal);

export const fetchPlatformDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<PlatformDiagnosticsResponse>('/api/diagnostics/platform', undefined, signal);

export const fetchAssessmentDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<AssessmentDiagnosticsResponse>('/api/diagnostics/assessment', undefined, signal);

export const fetchMqttDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<MqttDiagnosticsResponse>('/api/diagnostics/mqtt', undefined, signal);

export const fetchAmbientLightDiagnostics = (signal?: AbortSignal) =>
  fetchEntity<AmbientLightDiagnosticsResponse>('/api/diagnostics/light', undefined, signal);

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

export const fetchConfigurationMutationOperation = (signal?: AbortSignal) =>
  fetchEntity<ConfigurationMutationOperationResponse>(
    '/api/configuration-operation', undefined, signal,
  );

export async function mutateConfiguration(
  payload: ConfigurationMutationRequest,
  signal?: AbortSignal,
): Promise<ConfigurationMutationAcceptedResponse> {
  const response = await fetch('/api/config', {
    method: 'PATCH',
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
    throw new ConfigurationMutationError(
      response.status,
      Number.isFinite(retryAfterSeconds) ? retryAfterSeconds : undefined,
    );
  }
  return await response.json() as ConfigurationMutationAcceptedResponse;
}

async function mutateNetworkConfiguration(
  path: '/api/network/credentials' | '/api/network/profile',
  payload: NetworkCredentialsRequest | NetworkProfileRequest,
  signal?: AbortSignal,
): Promise<NetworkConfigurationAcceptedResponse> {
  const response = await fetch(path, {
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
    throw new NetworkConfigurationMutationError(
      response.status,
      Number.isFinite(retryAfterSeconds) ? retryAfterSeconds : undefined,
    );
  }
  return await response.json() as NetworkConfigurationAcceptedResponse;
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
  const response = await fetch(`/api/inventory/${command}`, {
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
    throw new InventoryControlMutationError(
      response.status,
      Number.isFinite(retryAfterSeconds) ? retryAfterSeconds : undefined,
    );
  }
  return await response.json() as InventoryControlAcceptedResponse;
}

export async function mutateMaintenance(
  payload: MaintenanceRequest,
  signal?: AbortSignal,
): Promise<MaintenanceAcceptedResponse> {
  const response = await fetch('/api/maintenance/execute', {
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
    throw new MaintenanceMutationError(
      response.status,
      Number.isFinite(retryAfterSeconds) ? retryAfterSeconds : undefined,
    );
  }
  return await response.json() as MaintenanceAcceptedResponse;
}

export async function synchronizeManualTime(
  payload: ManualTimeRequest,
  signal?: AbortSignal,
): Promise<ManualTimeAcceptedResponse> {
  const response = await fetch('/api/time/synchronize', {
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
    throw new ManualTimeMutationError(
      response.status,
      Number.isFinite(retryAfterSeconds) ? retryAfterSeconds : undefined,
    );
  }
  return await response.json() as ManualTimeAcceptedResponse;
}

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
