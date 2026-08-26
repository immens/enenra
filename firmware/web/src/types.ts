export type MetricQuality = 'valid' | 'degraded' | 'stale' | 'invalid' | 'unavailable';
export type ConditionLevel = 'good' | 'fair' | 'poor' | 'very_poor';

export interface Condition {
  available: boolean;
  level: ConditionLevel | null;
  quality: MetricQuality;
  reason: string;
}

export interface StationMetric {
  id: string;
  value: number | string | null;
  unit: string;
  acquired_ms: number;
  age_ms: number | null;
  quality: MetricQuality;
  reason: string;
  source: string;
}

export interface StationDevice {
  instance: string;
  family: string;
  manufacturer: string;
  model: string;
  bus: number;
  address: number;
  state: string;
  last_success_ms: number;
  last_success_age_ms: number | null;
  last_error: { status: string; context: string; detail: number };
  consecutive_errors: number;
}

export interface StationResponse {
  state: 'starting' | 'ready';
  generation: number;
  created_ms: number | null;
  age_ms: number | null;
  attention: null | {
    overall: Condition;
    factor: string;
    action: string;
    action_text: string;
  };
  devices: StationDevice[];
  metrics: StationMetric[];
}

export type SystemSubsystemStatus = 'starting' | 'healthy' | 'degraded' | 'failed';
export type SystemHealthIssue =
  | 'none'
  | 'project_storage_unavailable'
  | 'configuration_unavailable'
  | 'configuration_safe_defaults'
  | 'authentication_unavailable'
  | 'inventory_unavailable'
  | 'inventory_mismatch'
  | 'station_unavailable';

export interface SystemHealthResponse {
  revision: number;
  uptime_ms: number;
  status: SystemSubsystemStatus;
  issue: SystemHealthIssue;
  subsystems: {
    project_storage: { status: SystemSubsystemStatus; detail: number };
    configuration: {
      status: SystemSubsystemStatus;
      initialization: string | null;
      load: string;
      generation: number;
      storage_detail: number;
    };
    authentication: {
      status: SystemSubsystemStatus;
      authority: 'starting' | 'open' | 'configured' | 'failed_closed';
      storage_detail: number;
      crypto_detail: number;
    };
    inventory: {
      status: SystemSubsystemStatus;
      load: string;
      reconciliation: string | null;
      generation: number;
      storage_detail: number;
      accepted: number;
      found: number;
      matched: number;
      missing: number;
      replaced: number;
      additional: number;
    };
    station: { status: SystemSubsystemStatus };
  };
}

export type DiagnosticHeadroomStatus = 'healthy' | 'degraded' | 'not_present';

export interface MemoryPoolDiagnostics {
  present: boolean;
  headroom_status: DiagnosticHeadroomStatus;
  total_bytes: number;
  free_bytes: number;
  minimum_free_bytes: number;
  largest_free_block_bytes: number;
  used_percent: number;
  peak_used_percent: number;
}

export interface PlatformDiagnosticsResponse {
  uptime_ms: number;
  build: {
    project: string;
    version: string;
    idf_version: string;
    app_elf_sha256: string;
    board_profile: string;
  };
  platform: {
    target: 'esp32s3';
    core_count: number;
    silicon_revision: number;
    configured_cpu_mhz: number;
    reset: { reason: string; code: number };
  };
  resources: {
    internal_heap: MemoryPoolDiagnostics;
    psram: MemoryPoolDiagnostics;
    web_task_stack: {
      headroom_status: Exclude<DiagnosticHeadroomStatus, 'not_present'>;
      total_bytes: number;
      minimum_free_bytes: number;
      peak_used_percent: number;
    };
    station_loop: {
      available: boolean;
      window_duration_ms?: number;
      cycle_count?: number;
      cycle_wall_total_us?: number;
      cycle_wall_max_us?: number;
      cycle_wall_share_percent?: number;
      scheduler_late_max_ms?: number;
      station_task_stack?: {
        available: boolean;
        headroom_status?: Exclude<DiagnosticHeadroomStatus, 'not_present'>;
        total_bytes?: number;
        minimum_free_bytes?: number;
        peak_used_percent?: number;
      };
    };
  };
  features: {
    sensor_driver_capacity: number;
    sensor_station: boolean;
    network: boolean;
    trend_history: boolean;
    web_status: boolean;
    rgb_output: boolean;
    ssd1306_output: boolean;
    protected_storage: boolean;
  };
}

export interface HistoryAggregate {
  mean: number;
  min: number;
  max: number;
  count: number;
  quality: MetricQuality;
  reason: string;
  source_changed: boolean;
}

export interface HistoryResponse {
  revision: number;
  bucket_duration_ms: number;
  oldest_start_ms: number;
  bucket_count: number;
  wall_time: null;
  metrics: Array<{ id: string; unit: string }>;
  buckets: Array<{
    start_ms: number;
    end_ms: number;
    values: Array<HistoryAggregate | null>;
  }>;
}

export interface NetworkIpTimeProfile {
  assignment: 'dhcp' | 'static';
  static_ipv4: {
    address: string;
    prefix_length: number;
    gateway: string | null;
    dns: string[];
  };
  sntp_servers: string[];
}

export type ConfigurationValue = string | boolean | NetworkIpTimeProfile | null;

export interface ConfigurationSetting {
  id: number;
  key: string;
  type: 'enumerated' | 'boolean' | 'utf8' | 'structured';
  mutability: 'live' | 'restart_required';
  sensitivity: 'non_secret' | 'secret';
  disclosure: 'ordinary' | 'expert';
  minimum_size: number;
  maximum_size: number;
  options: string[];
  active: ConfigurationValue;
  default: ConfigurationValue;
  configured: boolean | null;
}

export interface ConfigurationResponse {
  state: 'starting' | 'ready';
  revision: number;
  settings: ConfigurationSetting[];
}

export type ConfigurationMutationValue = string | boolean;

export interface ConfigurationMutationRequest {
  expected_revision: number;
  client_request_id: number;
  owner_password?: string;
  updates: Record<string, ConfigurationMutationValue>;
}

export interface ConfigurationMutationAcceptedResponse {
  status: 'accepted';
  request_id: number;
  client_request_id: number;
}

export interface ConfigurationMutationOperationResponse {
  state: 'idle' | 'queued' | 'succeeded' | 'failed';
  status: 'none' | 'applied' | 'revision_conflict' | 'invalid_update' | 'apply_failed' |
    'persistence_failed_rolled_back' | 'rollback_failed';
  request_id: number;
  client_request_id: number;
  expected_revision: number;
  resulting_revision: number;
}

export interface NetworkCredentialsRequest {
  expected_revision: number;
  client_request_id: number;
  owner_password?: string;
  ssid: string;
  passphrase: string;
  hidden: boolean;
}

export interface NetworkProfileRequest {
  expected_revision: number;
  client_request_id: number;
  owner_password?: string;
  assignment: 'dhcp' | 'static';
  address: string;
  prefix_length: number;
  gateway: string | null;
  dns_servers: string[];
  sntp_servers: string[];
}

export interface NetworkConfigurationAcceptedResponse {
  status: 'accepted';
  request_id: number;
  client_request_id: number;
}

export type NetworkConfigurationOperationState =
  'idle' | 'queued' | 'rejected' | 'trial' | 'committing' | 'succeeded' | 'failed';

export interface NetworkConfigurationOperationResponse {
  state: NetworkConfigurationOperationState;
  request_id: number;
  client_request_id: number;
  start_status: string | null;
  operation_id: number;
  status: string;
  runtime_status: string;
  platform_failure: string;
  expected_revision: number;
  resulting_revision: number;
  detail: number;
  mdns_name: string;
}
