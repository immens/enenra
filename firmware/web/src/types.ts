export type MetricQuality = 'valid' | 'degraded' | 'stale' | 'invalid' | 'unavailable';
export type ConditionLevel = 'good' | 'fair' | 'poor' | 'very_poor';
export type IoOperation = 'none' | 'probe' | 'write' | 'read' | 'write_read';
export type DriverState = 'detected' | 'initializing' | 'operational' | 'degraded' | 'failed' |
  'unavailable';

export interface Condition {
  available: boolean;
  level: ConditionLevel | null;
  quality: MetricQuality;
  reason: string;
}

type AssessmentDomain = 'co2' | 'particulate' | 'voc' | 'nox' | 'formaldehyde' | 'comfort';

export type AssessmentDiagnosticsResponse =
  | { state: 'starting'; evaluated_ms: null; domains: null }
  | {
    state: 'ready';
    evaluated_ms: number;
    domains: Record<AssessmentDomain, Condition & { factor: StationAttentionFactor }>;
  };

export type MetricGroup = 'gases' | 'particles' | 'microclimate' | 'auxiliary';

export interface DiagnosticsOverviewResponse {
  station_copied_ms: number | null;
  runtime_copied_ms: number | null;
  assessment: AssessmentDiagnosticsResponse | null;
  devices: StationDevice[] | null;
  maintenance: MaintenanceDiagnosticsResponse | null;
  network: NetworkDiagnosticsResponse | null;
  mqtt: MqttDiagnosticsResponse | null;
  light: AmbientLightDiagnosticsResponse | null;
  time: SystemTimeResponse | null;
}

export interface StationMetric {
  id: string;
  value: number | string | null;
  unit: string;
  group: MetricGroup;
  show_in_summary: boolean;
  acquired_ms: number;
  age_ms: number | null;
  quality: MetricQuality;
  reason: string;
  source: string;
  assessment: (Condition & { factor: StationAttentionFactor }) | null;
}

export interface SummaryChoice { metric: string; group: MetricGroup; proxy: boolean }
export type StationSummary = SummaryChoice[];

export interface StationDevice {
  instance: string;
  family: string;
  manufacturer: string;
  model: string;
  bus: number;
  address: number;
  state: DriverState;
  last_success_ms: number;
  last_success_age_ms: number | null;
  last_error: { status: string; context: string; io_operation: IoOperation; detail: number };
  consecutive_errors: number;
  acquisition_error_count: number;
  last_acquisition_error: null | {
    status: string;
    context: string;
    io_operation: IoOperation;
    detail: number;
    occurred_ms: number;
    age_ms: number | null;
  };
  device_status: {
    supported: boolean;
    available: boolean;
    checked_ms: number | null;
    age_ms: number | null;
    last_error: { status: string; context: string; io_operation: IoOperation; detail: number };
    raw_status: number;
    fault_mask: number;
  };
}

export interface StationResponse {
  state: 'starting' | 'ready';
  generation: number;
  created_ms: number | null;
  age_ms: number | null;
  summary: StationSummary | null;
  attention: null | {
    overall: Condition;
    profile: {
      id: string;
      base_factory_version: number;
      configuration_generation: number;
      modified: boolean;
      excluded_factors: AttentionFactor[];
    };
    factor: StationAttentionFactor;
    action: AttentionAction;
    action_text: string;
  };
  faults: Array<Pick<StationDevice, 'model' | 'state'> & { hardware_fault: boolean }>;
  metrics: StationMetric[];
}

export type WeatherFreshness = 'unavailable' | 'fresh' | 'stale' | 'expired';
export type WeatherResultStatus = 'none' | 'success' | 'busy' | 'dns_failed' |
  'connection_failed' | 'tls_failed' | 'timeout' | 'http_error' | 'authentication_failed' | 'rate_limited' |
  'quota_exhausted' | 'unsupported_profile' | 'location_unavailable' |
  'response_too_large' | 'payload_invalid' | 'cancelled' | 'internal_error' | 'provider_error';

export type WeatherCondition = 'unknown' | 'clear' | 'partly_cloudy' | 'cloudy' | 'overcast' |
  'fog' | 'drizzle' | 'rain' | 'showers' | 'snow' | 'snow_showers' | 'sleet' | 'freezing_rain' |
  'hail' | 'thunderstorm' | 'haze' | 'dust' | 'sandstorm' | 'smoke' | 'smog';
export type WeatherOrigin = 'unknown' | 'observation' | 'model' | 'mixed';

interface WeatherRecord {
  condition: WeatherCondition | null;
  origin: WeatherOrigin | null;
  utc_unix_seconds: number | null;
  resolution_seconds: number | null;
  period: { start_utc_seconds: number; end_utc_seconds: number } | null;
  air_temperature_c: number | null;
  precipitation_mm: number | null;
}

interface CurrentWeather extends WeatherRecord {
  freshness: WeatherFreshness;
  expiry_ms: number | null;
  apparent_temperature_c: number | null;
  relative_humidity_percent: number | null;
  dew_point_c: number | null;
  wind_speed_kmh: number | null;
  wind_direction_degrees: number | null;
  wind_gusts_kmh: number | null;
  visibility_m: number | null;
}

interface ForecastWeather extends WeatherRecord {
  utc_unix_seconds: number;
  any_probability_percent: number | null;
  rain_probability_percent: number | null;
  snow_probability_percent: number | null;
}

export type WeatherCurrentField = 'condition' | 'air_temperature_c' | 'precipitation_mm' |
  'apparent_temperature_c' | 'relative_humidity_percent' | 'dew_point_c' | 'wind_speed_kmh' |
  'wind_direction_degrees' | 'wind_gusts_kmh' | 'visibility_m';
export type WeatherProbabilityField = 'any_probability_percent' | 'rain_probability_percent' |
  'snow_probability_percent';
type WeatherForecastField = 'condition' | 'air_temperature_c' | 'precipitation_mm' |
  WeatherProbabilityField;

export interface WeatherProviderChoice {
  id: string;
  name: string;
  available: boolean;
  credential_key: string | null;
  fixed_refresh_ms: number | null;
}

export interface WeatherResponse {
  provider_id: string;
  providers: WeatherProviderChoice[];
  provider: null | {
    id: string;
    access_profile: string;
    name: string;
    attribution_url: string;
    current_fields: WeatherCurrentField[];
    forecast_fields: WeatherForecastField[];
    forecast_resolution_seconds: number;
    forecast_horizon_hours: number;
    maximum_requests: number;
    requires_key: boolean;
    minimum_refresh_ms: number;
    current_retention_ms: number;
    forecast_retention_ms: number;
  };
  state: 'disabled' | 'waiting_for_dependencies' | 'fetching' | 'ready' |
    'stale' | 'provider_failed';
  location: { latitude: number | null; longitude: number | null; time_zone: string };
  refresh_interval: '15_minutes' | '30_minutes' | '1_hour' | '3_hours';
  effective_refresh_ms: number;
  revision: number;
  captured_ms: number;
  provider_issued_utc_seconds: number | null;
  acquisition: {
    utc_unix_seconds: number | null;
    monotonic_ms: number | null;
    age_ms: number | null;
  };
  result: {
    status: WeatherResultStatus;
    detail: number;
    transport_error: { tls_code: number; certificate_flags: number; socket_errno: number };
    http_status: number;
    retry_after_seconds: number;
    consecutive_failures: number;
    next_action_ms: number | null;
  };
  current: CurrentWeather;
  forecast: {
    freshness: WeatherFreshness;
    expiry_ms: number | null;
    window_start_utc_seconds: number | null;
    window_end_utc_seconds: number | null;
    records: ForecastWeather[];
  };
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

/** Legacy wire hint for older clients. Resource sizing depends on the workload. */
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
    compiled_date: string;
    compiled_time: string;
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
    mqtt_worker: PlatformDiagnosticsResponse['resources']['weather_worker'];
    gui_task: PlatformDiagnosticsResponse['resources']['weather_worker'];
    weather_worker: {
      available: boolean;
      task_stack?: {
        headroom_status: Exclude<DiagnosticHeadroomStatus, 'not_present'>;
        total_bytes: number;
        minimum_free_bytes: number;
        peak_used_percent: number;
      };
      task_execution?: {
        affinity_core: number;
        observed_core: number;
        priority: number;
      };
    };
  };
  features: {
    sensor_driver_capacity: number;
    sensor_station: boolean;
    network: boolean;
    trend_history: boolean;
    web_status: boolean;
    mqtt_telemetry: boolean;
    rgb_output: boolean;
    protected_storage: boolean;
  };
}

export interface AmbientLightDiagnosticsResponse {
  model: 'VEML7700';
  state: 'disabled' | 'initializing' | 'operational' | 'unavailable';
  identified: boolean;
  device_id: number;
  current: boolean;
  sample: { lux: number; raw: number; saturated: boolean; age_ms: number } | null;
  last_error: { status: string; context: string; operation: IoOperation; detail: number };
  error_count: number;
  last_failure: { error: AmbientLightDiagnosticsResponse['last_error']; age_ms: number } | null;
}

export interface MqttDiagnosticsResponse {
  enabled: boolean;
  state: 'disabled' | 'waiting_for_network' | 'waiting_for_time' | 'connecting' | 'connected' | 'fault';
  session_usable: boolean;
  last_error: { status: string; detail: number };
  last_publication: {
    generation: number | null;
    timestamp_ms: number | null;
    age_ms: number | null;
  };
  counters: {
    connections: number;
    disconnects: number;
    publication_failures: number;
  };
}

export interface SystemTimeResponse {
  validity: 'unavailable' | 'valid';
  source: 'none' | 'rtc' | 'sntp' | 'manual';
  time_zone: string;
  catalog_version: string;
  captured_ms: number;
  utc_unix_seconds: number | null;
  last_synchronization: {
    result: 'none' | 'success' | 'failed';
    source: 'none' | 'rtc' | 'sntp' | 'manual';
    unix_seconds: number | null;
    age_ms: number | null;
    attempt_age_ms: number | null;
    detail: number;
  };
}

export interface ManualTimeRequest {
  utc_unix_seconds: number;
  client_request_id: number;
  owner_password?: string;
}

export interface ManualTimeAcceptedResponse {
  status: 'accepted';
  request_id: number;
  client_request_id: number;
}

export interface ManualTimeOperationResponse {
  state: 'idle' | 'queued' | 'running' | 'succeeded' | 'warning' | 'failed';
  status: 'none' | 'applied' | 'invalid_time' | 'platform_error' |
    'system_updated_rtc_failed';
  request_id: number;
  client_request_id: number;
  requested_utc_unix_seconds: number;
  started_ms: number;
  completed_ms: number;
  detail: number;
}

export interface TimeZoneCatalogResponse {
  catalog_version: string;
  count: number;
  zones: string[];
}

export type DiagnosticEventSeverity = 'info' | 'warning' | 'error';

export interface DiagnosticEventRecord {
  sequence: number;
  timestamp_ms: number;
  category: 'lifecycle' | 'inventory' | 'source_selection' | 'maintenance' | 'recovery';
  severity: DiagnosticEventSeverity;
  event: string;
  subject: string | null;
  related: string | null;
  preferred: string | null;
  capability: string | null;
  previous_state: string | null;
  current_state: string | null;
  status: string;
  context: string;
  io_operation: IoOperation;
  detail: number;
  operation: string | null;
  inventory: null | { accepted: number; found: number; missing: number; replaced: number };
}

export interface DiagnosticEventsResponse {
  revision: number;
  capacity: number;
  count: number;
  overwritten: number;
  events: DiagnosticEventRecord[];
}

export interface DriverInputDiagnosticRecord {
  target: { instance: string; family: string; model: string; bus: number; address: number };
  capability: string;
  purpose: 'runtime_compensation' | 'calibration_reference';
  requirement: 'optional' | 'required';
  quality_policy: 'valid_only' | 'valid_or_degraded';
  maximum_age_ms: number;
  minimum_application_interval_ms: number;
  state: 'missing' | 'pending' | 'active' | 'stale' | 'rejected' | 'apply_failed';
  last_result: { status: string; context: string; io_operation: IoOperation; detail: number };
  last_observed_ms: number | null;
  last_application: 'none' | 'applied' | 'unchanged' | 'staged';
  last_applied_ms: number | null;
  last_applied_provenance: null | { producer: string; sources: string[] };
}

export interface DriverInputDiagnosticsResponse {
  state: 'starting' | 'ready';
  captured_ms: number | null;
  inputs: DriverInputDiagnosticRecord[];
}

export interface InventoryDiagnosticDevice {
  instance: string;
  family: string;
  manufacturer: string;
  model: string;
  manufacturer_serial: null | { format: 'numeric' | 'text'; value: string };
  firmware: null | { major: number; minor: number };
  bus: number;
  address: number;
  capabilities: string[];
}

export interface InventoryDiagnosticsResponse {
  state: 'starting' | 'ready';
  captured_ms: number | null;
  repository: null | { load: InventoryLoadStatus; generation: number | null; storage_detail: number };
  control: null | {
    state: SystemControlState;
    last_status: SystemControlStatus;
    base_generation: number | null;
    has_proposal: boolean;
    proposed_devices: number;
  };
  observation: null | {
    kind: 'current_discovery' | 'rescan_proposal' | null;
    reconciliation: InventoryReconciliationStatus | null;
    summary: {
      accepted: number;
      observed: number;
      matched: number;
      missing: number;
      replaced: number;
      additional: number;
    };
  };
  accepted: Array<{
    expected: InventoryDiagnosticDevice;
    match: 'matched' | 'missing' | 'replaced' | null;
    observed: InventoryDiagnosticDevice | null;
  }>;
  additional: InventoryDiagnosticDevice[];
}

export type InventoryControlCommand = 'rescan' | 'accept' | 'reject';

export interface InventoryControlRequest {
  expected_generation: number;
  client_request_id: number;
  owner_password?: string;
}

export interface InventoryControlAcceptedResponse {
  status: 'accepted';
  request_id: number;
  client_request_id: number;
}

export interface InventoryControlOperationResponse {
  command: InventoryControlCommand;
  state: 'idle' | 'queued' | 'accepted' | 'rejected';
  status: 'none' | 'accepted' | 'generation_conflict' | 'invalid_state' |
    'no_authoritative_inventory';
  request_id: number;
  client_request_id: number;
  expected_generation: number;
}

export type MaintenanceOperation = 'fan_cleaning' | 'set_automatic_self_calibration' |
  'forced_recalibration' | 'factory_reset';
export type MaintenanceState = 'unavailable' | 'idle' | 'accepted' | 'running' |
  'succeeded' | 'failed';
export type MaintenanceSubmissionState = 'idle' | 'queued' | 'accepted' | 'running' |
  'succeeded' | 'failed' | 'busy' | 'unavailable';

export interface MaintenanceResult {
  status: string;
  context: string;
  io_operation: IoOperation;
  detail: number;
}

export interface MaintenanceDeviceDiagnostic {
  instance: string;
  family: string;
  manufacturer: string;
  model: string;
  bus: number;
  address: number;
  operations: MaintenanceOperation[];
  automatic_calibration: {
    supported: boolean;
    enabled: boolean | null;
    checked_ms: number;
    last_error: MaintenanceResult;
    minimum_reference_ppm: number;
    maximum_reference_ppm: number;
    preparation_ms: number;
    reference_schedule: 'unavailable' | 'daily_reference' | 'weekly_reference';
  };
  maintenance: {
    available: boolean;
    operation: MaintenanceOperation | null;
    state: MaintenanceState;
    result: MaintenanceResult;
    requested_ms: number;
    started_ms: number;
    completed_ms: number;
    deadline_ms: number;
    outcome_uncertain: boolean;
  };
}

export interface MaintenanceDiagnosticsResponse {
  state: 'startup' | 'ready';
  captured_ms: number;
  devices: MaintenanceDeviceDiagnostic[];
  control: {
    state: MaintenanceSubmissionState;
    result: MaintenanceResult;
    request_id: number;
    client_request_id: number;
    instance: string | null;
    operation: MaintenanceOperation | null;
    requested_ms: number;
    started_ms: number;
    completed_ms: number;
    deadline_ms: number;
    outcome_uncertain: boolean;
  };
}

export interface MaintenanceRequest {
  instance: string;
  operation: MaintenanceOperation;
  client_request_id: number;
  owner_password?: string;
  value?: number;
  confirmed?: boolean;
}

export interface MaintenanceAcceptedResponse {
  status: 'accepted';
  request_id: number;
  client_request_id: number;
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

export interface HistoryProfileBands {
  configuration_revision: number;
  lower: [number, number, number] | null;
  upper: [number, number, number] | null;
}

export interface HistoryResponse {
  revision: number;
  bucket_duration_ms: number;
  oldest_start_ms: number;
  bucket_count: number;
  wall_time: null | {
    captured_ms: number;
    utc_unix_seconds: number;
    time_zone: string;
    source: 'rtc' | 'sntp' | 'manual';
  };
  series: null | {
    metric: { id: string; unit: string };
    bands?: HistoryProfileBands | null;
    buckets: Array<{
      start_ms: number;
      end_ms: number;
      value: HistoryAggregate | null;
    }>;
  };
  metrics: Array<{ id: string; unit: string; has_samples: boolean }>;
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

export type AttentionFactor = 'pm2_5' | 'pm10' | 'formaldehyde' | 'carbon_dioxide' | 'nox_index' | 'voc_index' | 'tvoc' |
  'humidity_high' | 'humidity_low' | 'temperature_high' | 'temperature_low';

export type StationAttentionFactor = AttentionFactor | 'none';

export type AttentionAction = 'none' | 'improve_ventilation_if_outdoor_air_allows' |
  'reduce_particle_sources' | 'reduce_voc_sources_and_ventilate_if_outdoor_air_allows' |
  'warm_room' | 'cool_room' | 'increase_humidity_cautiously' | 'reduce_humidity' |
  'reduce_combustion_sources_and_ventilate_if_outdoor_air_allows' |
  'reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows';

export type SystemControlState = 'idle' | 'rescan_requested' | 'rescanning' |
  'awaiting_rescan_decision' | 'accept_requested' | 'restart_required';

export type SystemControlStatus = 'ok' | 'unchanged' | 'invalid_state' |
  'no_authoritative_inventory' | 'invalid_proposal' | 'reconciliation_failed' |
  'discovery_failed' | 'storage_error';

export type InventoryLoadStatus = 'not_loaded' | 'valid' | 'absent' | 'corrupt' |
  'incompatible' | 'storage_error';

export type InventoryReconciliationStatus = 'ok' | 'invalid_accepted' | 'invalid_found' |
  'capacity_exceeded';

export interface EvaluatorAttentionProfile {
  carbon_dioxide: [number, number, number];
  tvoc: [number, number, number];
  voc_index: [number, number, number];
  nox_index: [number, number, number];
  pm2_5: [number, number, number];
  pm10: [number, number, number];
  formaldehyde: [number, number, number];
  temperature: [number, number, number, number, number, number];
  relative_humidity: [number, number, number, number, number, number];
  recovery_margin: [number, number, number, number, number, number, number, number, number];
  particulate_window_seconds: 60 | 180 | 300;
  worsening_dwell_seconds: number;
  recovery_dwell_seconds: number;
  factor_order: [AttentionFactor, AttentionFactor, AttentionFactor, AttentionFactor,
    AttentionFactor, AttentionFactor, AttentionFactor, AttentionFactor, AttentionFactor, AttentionFactor,
    AttentionFactor];
  factor_actions: [AttentionAction, AttentionAction, AttentionAction, AttentionAction,
    AttentionAction, AttentionAction, AttentionAction, AttentionAction, AttentionAction, AttentionAction,
    AttentionAction];
}

export type ConfigurationValue = string | number | boolean | NetworkIpTimeProfile |
  EvaluatorAttentionProfile | null;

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

export type ConfigurationMutationValue = string | number | boolean | EvaluatorAttentionProfile;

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
    'persistence_failed_rolled_back' | 'persistence_outcome_unknown' | 'rollback_failed';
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
  station_ipv4: string | null;
}

export interface NetworkDiagnosticsResponse {
  station: {
    configured: boolean;
    state: 'disabled' | 'connecting' | 'connected' | 'reconnect_wait' | 'fault';
    accepted_ssid: string;
    assignment: 'dhcp' | 'static_ipv4';
    ipv4: string | null;
    hostname: string;
    mdns_name: string;
  };
  captive: {
    active: boolean;
    state: 'inactive' | 'captive_available' | 'candidate_connecting' |
      'candidate_usable_ip' | 'successful_handover' | 'closed';
    clients: number;
    candidate_active: boolean;
    candidate_ready_to_commit: boolean;
  };
  recovery: {
    last_failure: { status: string; detail: number };
    reconnect_attempts: number;
    next_action_ms: number | null;
    next_action_in_ms: number | null;
    dropped_platform_events: number;
  };
}
