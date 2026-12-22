import { weatherIcons, type IconName } from 'enenra-icons';
import type {
  AmbientLightDiagnosticsResponse,
  AttentionAction, AttentionFactor, ConditionLevel, DriverInputDiagnosticRecord, DriverState,
  InventoryDiagnosticsResponse, InventoryLoadStatus, InventoryReconciliationStatus, IoOperation,
  MaintenanceDeviceDiagnostic, MaintenanceOperation, MaintenanceState, MaintenanceSubmissionState,
  ManualTimeOperationResponse, MetricGroup, MetricQuality, MqttDiagnosticsResponse, NetworkDiagnosticsResponse,
  StationAttentionFactor, SystemHealthIssue, SystemHealthResponse, SystemSubsystemStatus,
  SystemControlState, SystemControlStatus, SystemTimeResponse, WeatherFreshness, WeatherResponse,
  WeatherResultStatus, WeatherCondition,
} from './types';

export const metricGroupLabels: Record<MetricGroup, string> = {
  gases: 'Gases', particles: 'Particles', microclimate: 'Microclimate', auxiliary: 'Other readings',
};

export type DiagnosticStateTone = 'neutral' | 'healthy' | 'progress' | 'warning' | 'failure';

export const intervalLabel = (milliseconds: number) => {
  const seconds = Math.max(0, Math.floor(milliseconds / 1_000));
  if (seconds < 60) return `${seconds} s`;
  const minutes = Math.floor(seconds / 60);
  if (minutes < 60) return `${minutes} min`;
  const hours = Math.floor(minutes / 60);
  if (hours < 48) return `${hours} h`;
  return `${Math.floor(hours / 24)} d`;
};

const maintenanceOperationLabels: Record<MaintenanceOperation, string> = {
  fan_cleaning: 'Clean fan',
  set_automatic_self_calibration: 'Apply ASC setting',
  forced_recalibration: 'Calibrate against reference',
  factory_reset: 'Reset sensor to factory settings',
};
export const maintenanceOperationLabel = (operation: MaintenanceOperation) =>
  maintenanceOperationLabels[operation];

const ascReferenceDescriptions: Record<MaintenanceDeviceDiagnostic['automatic_calibration']['reference_schedule'], string> = {
  unavailable: 'Reference exposure requirements are not available.',
  daily_reference: 'Manufacturer requirement: continuous operation for at least 7 days, with approximately 400 ppm reference air for at least 1 hour every day. Do not enable ASC where this exposure is not achievable.',
  weekly_reference: 'Manufacturer requirement: exposure to the configured reference (factory default 400 ppm) for more than 3 minutes per accumulated week of operation, using uninterrupted measurement sessions of at least 4 hours. Do not enable ASC where this exposure is not achievable.',
};
export const ascReferenceDescription = (schedule: MaintenanceDeviceDiagnostic['automatic_calibration']['reference_schedule']) =>
  ascReferenceDescriptions[schedule];

type DiagnosticServiceState = SystemHealthResponse['status'] |
  AmbientLightDiagnosticsResponse['state'] |
  MqttDiagnosticsResponse['state'] |
  NetworkDiagnosticsResponse['station']['state'] |
  WeatherResponse['state'];

const diagnosticStateTones: Record<DiagnosticServiceState, DiagnosticStateTone> = {
  disabled: 'neutral',
  initializing: 'progress',
  operational: 'healthy',
  unavailable: 'failure',
  healthy: 'healthy',
  connected: 'healthy',
  ready: 'healthy',
  starting: 'progress',
  waiting_for_network: 'progress',
  waiting_for_time: 'progress',
  waiting_for_dependencies: 'progress',
  connecting: 'progress',
  fetching: 'progress',
  degraded: 'warning',
  reconnect_wait: 'warning',
  stale: 'warning',
  failed: 'failure',
  fault: 'failure',
  provider_failed: 'failure',
};

const ambientLightStateLabels: Record<AmbientLightDiagnosticsResponse['state'], string> = {
  disabled: 'Disabled', initializing: 'Initializing', operational: 'Operational', unavailable: 'Unavailable',
};

export const ambientLightStateLabel = (state: AmbientLightDiagnosticsResponse['state'] | undefined) =>
  state === undefined ? 'Reading…' : ambientLightStateLabels[state];

const tokenLabels: Record<string, string> = {
  veml7700: 'VEML7700',
  ap: 'AP',
  bme280: 'BME280',
  bmp280: 'BMP280',
  bmp58x: 'BMP58x',
  co2: 'CO₂',
  crc: 'CRC',
  dhcp: 'DHCP',
  dns: 'DNS',
  http: 'HTTP',
  i2c: 'I²C',
  iaq: 'IAQ',
  ip: 'IP',
  ipv4: 'IPv4',
  mqtt: 'MQTT',
  nvs: 'NVS',
  psram: 'PSRAM',
  rgb: 'RGB',
  scd30: 'SCD30',
  scd4x: 'SCD4x',
  sensirion: 'Sensirion',
  sgp30: 'SGP30',
  sgp40: 'SGP40',
  sgp41: 'SGP41',
  sgp4x: 'SGP4x',
  sfa4x: 'SFA4x',
  sfa40: 'SFA40',
  sht4x: 'SHT4x',
  sntp: 'SNTP',
  sps30: 'SPS30',
  tcp: 'TCP',
  tls: 'TLS',
  utc: 'UTC',
  voc: 'VOC',
  nox: 'NOx',
  wifi: 'Wi-Fi',
};

// Describe sensor capabilities, independently of the active source for each reading.
export const sensorPurpose: Record<string, string> = {
  scd30: 'CO₂', scd4x: 'CO₂', sht4x: 'Temperature, humidity', bmp58x: 'Pressure',
  sgp30: 'eCO₂, tVOC', sgp40: 'VOC Index', sgp41: 'VOC and NOx indices',
  sfa4x: 'Formaldehyde', sps30: 'PM2.5 and PM10',
};

const metricLabels: Record<string, string> = {
  carbon_dioxide: 'CO₂',
  temperature: 'Temperature',
  relative_humidity: 'Humidity',
  atmospheric_pressure: 'Pressure',
  pm_mass_concentration_1_0: 'PM1.0',
  pm_mass_concentration_2_5: 'PM2.5',
  pm_mass_concentration_4_0: 'PM4',
  pm_mass_concentration_10: 'PM10',
  pm_number_concentration_0_5: 'PM0.5 count',
  pm_number_concentration_1_0: 'PM1.0 count',
  pm_number_concentration_2_5: 'PM2.5 count',
  pm_number_concentration_4_0: 'PM4 count',
  pm_number_concentration_10: 'PM10 count',
  typical_particle_size: 'Typical particle size',
  total_volatile_organic_compounds: 'tVOC',
  equivalent_carbon_dioxide: 'eCO₂',
  voc_index: 'VOC Index',
  nox_index: 'NOx Index',
  formaldehyde: 'Formaldehyde',
  formaldehyde_condition: 'Formaldehyde condition',
  absolute_humidity: 'Absolute humidity',
  co2_condition: 'CO₂ condition',
  particulate_condition: 'Particulate condition',
  voc_condition: 'VOC condition',
  nox_condition: 'NOx condition',
  comfort_condition: 'Comfort condition',
  overall_attention: 'Overall attention',
  dominant_factor: 'Dominant factor',
  primary_action: 'Primary action',
};

const conditionLevelLabels: Record<ConditionLevel, string> = {
  good: 'Good',
  fair: 'Fair',
  poor: 'Poor',
  very_poor: 'Very poor',
};

const attentionFactorLabels: Record<StationAttentionFactor, string> = {
  none: 'No current factor',
  pm2_5: 'PM2.5',
  pm10: 'PM10',
  formaldehyde: 'Formaldehyde',
  carbon_dioxide: 'CO₂',
  tvoc: 'tVOC',
  voc_index: 'VOC Index',
  nox_index: 'NOx Index',
  humidity_high: 'High humidity',
  humidity_low: 'Low humidity',
  temperature_high: 'High temperature',
  temperature_low: 'Low temperature',
};

const attentionActionLabels: Record<AttentionAction, string> = {
  none: 'No recommendation',
  improve_ventilation_if_outdoor_air_allows: 'Improve ventilation if outdoor air allows',
  reduce_particle_sources: 'Reduce particle sources',
  reduce_voc_sources_and_ventilate_if_outdoor_air_allows:
    'Reduce VOC sources and ventilate if outdoor air allows',
  warm_room: 'Warm the room',
  cool_room: 'Cool the room',
  increase_humidity_cautiously: 'Increase humidity cautiously',
  reduce_humidity: 'Reduce humidity',
  reduce_combustion_sources_and_ventilate_if_outdoor_air_allows:
    'Reduce combustion sources and ventilate if outdoor air allows',
  reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows:
    'Reduce formaldehyde sources and ventilate if outdoor air allows',
};

const metricQualityLabels: Record<MetricQuality, string> = {
  valid: 'Valid',
  degraded: 'Degraded',
  stale: 'Stale',
  invalid: 'Invalid',
  unavailable: 'Unavailable',
};

const systemSubsystemStatusLabels: Record<SystemSubsystemStatus, string> = {
  starting: 'Starting',
  healthy: 'Healthy',
  degraded: 'Degraded',
  failed: 'Failed',
};

const systemHealthIssueLabels: Record<SystemHealthIssue, string> = {
  none: 'No current issue',
  project_storage_unavailable: 'Project storage unavailable',
  configuration_unavailable: 'Configuration unavailable',
  configuration_safe_defaults: 'Configuration safe defaults',
  authentication_unavailable: 'Authentication unavailable',
  inventory_unavailable: 'Inventory unavailable',
  inventory_mismatch: 'Inventory mismatch',
  station_unavailable: 'Station unavailable',
};

type AuthenticationAuthority = SystemHealthResponse['subsystems']['authentication']['authority'];
const authenticationAuthorityLabels: Record<AuthenticationAuthority, string> = {
  starting: 'Starting',
  open: 'Open',
  configured: 'Configured',
  failed_closed: 'Failed closed',
};

const mqttStateLabels: Record<MqttDiagnosticsResponse['state'], string> = {
  disabled: 'Disabled',
  waiting_for_network: 'Waiting for network',
  waiting_for_time: 'Waiting for time synchronization',
  connecting: 'Connecting',
  connected: 'Connected',
  fault: 'Fault',
};

const networkStationStateLabels: Record<NetworkDiagnosticsResponse['station']['state'], string> = {
  disabled: 'Disabled',
  connecting: 'Connecting',
  connected: 'Connected',
  reconnect_wait: 'Waiting to reconnect',
  fault: 'Fault',
};

const networkAssignmentLabels: Record<NetworkDiagnosticsResponse['station']['assignment'], string> = {
  dhcp: 'DHCP',
  static_ipv4: 'Static IPv4',
};

const timeValidityLabels: Record<SystemTimeResponse['validity'], string> = {
  unavailable: 'Unavailable',
  valid: 'Valid',
};

const timeSourceLabels: Record<SystemTimeResponse['source'], string> = {
  none: 'None',
  sntp: 'SNTP',
  manual: 'Manual',
};

const timeSynchronizationResultLabels: Record<
  SystemTimeResponse['last_synchronization']['result'], string
> = {
  none: 'None',
  success: 'Success',
  failed: 'Failed',
};

const manualTimeStatusLabels: Record<ManualTimeOperationResponse['status'], string> = {
  none: 'No operation',
  applied: 'Applied',
  invalid_time: 'Invalid time',
  platform_error: 'Platform error',
};

const driverStateLabels: Record<DriverState, string> = {
  detected: 'Detected',
  initializing: 'Initializing',
  operational: 'Operational',
  degraded: 'Degraded',
  failed: 'Failed',
  unavailable: 'Unavailable',
};

const maintenanceStateLabels: Record<MaintenanceState, string> = {
  unavailable: 'Unavailable',
  idle: 'Idle',
  accepted: 'Accepted',
  running: 'Running',
  succeeded: 'Succeeded',
  failed: 'Failed',
};

const maintenanceSubmissionStateLabels: Record<MaintenanceSubmissionState, string> = {
  idle: 'Idle',
  queued: 'Queued',
  accepted: 'Accepted',
  running: 'Running',
  succeeded: 'Succeeded',
  failed: 'Failed',
  busy: 'Busy',
  unavailable: 'Unavailable',
};

const driverInputStateLabels: Record<DriverInputDiagnosticRecord['state'], string> = {
  missing: 'Missing',
  pending: 'Pending',
  active: 'Active',
  stale: 'Stale',
  rejected: 'Rejected',
  apply_failed: 'Apply failed',
};

const driverInputPurposeLabels: Record<DriverInputDiagnosticRecord['purpose'], string> = {
  runtime_compensation: 'Runtime compensation',
  calibration_reference: 'Calibration reference',
};

const driverInputRequirementLabels: Record<DriverInputDiagnosticRecord['requirement'], string> = {
  optional: 'Optional',
  required: 'Required',
};

const driverInputQualityPolicyLabels: Record<
  DriverInputDiagnosticRecord['quality_policy'], string
> = {
  valid_only: 'Valid only',
  valid_or_degraded: 'Valid or accuracy-limited',
};

const systemControlStateLabels: Record<SystemControlState, string> = {
  idle: 'Idle',
  rescan_requested: 'Rescan requested',
  rescanning: 'Rescanning',
  awaiting_rescan_decision: 'Awaiting rescan decision',
  accept_requested: 'Accept requested',
  restart_required: 'Restart required',
};

const systemControlStatusLabels: Record<SystemControlStatus, string> = {
  ok: 'OK',
  unchanged: 'Unchanged',
  invalid_state: 'Invalid state',
  no_authoritative_inventory: 'No authoritative inventory',
  invalid_proposal: 'Invalid proposal',
  reconciliation_failed: 'Reconciliation failed',
  discovery_failed: 'Discovery failed',
  storage_error: 'Storage error',
};

const inventoryLoadStatusLabels: Record<InventoryLoadStatus, string> = {
  not_loaded: 'Not loaded',
  valid: 'Valid',
  absent: 'Absent',
  corrupt: 'Corrupt',
  incompatible: 'Incompatible',
  storage_error: 'Storage error',
};

const inventoryReconciliationStatusLabels: Record<InventoryReconciliationStatus, string> = {
  ok: 'OK',
  invalid_accepted: 'Invalid accepted inventory',
  invalid_found: 'Invalid observed inventory',
  capacity_exceeded: 'Capacity exceeded',
};

type InventoryObservationKind = NonNullable<
  InventoryDiagnosticsResponse['observation']
>['kind'];
const inventoryObservationKindLabels: Record<Exclude<InventoryObservationKind, null>, string> = {
  current_discovery: 'Current discovery',
  rescan_proposal: 'Rescan proposal',
};

type InventoryDeviceMatch = InventoryDiagnosticsResponse['accepted'][number]['match'];
const inventoryDeviceMatchLabels: Record<Exclude<InventoryDeviceMatch, null>, string> = {
  matched: 'Matched',
  missing: 'Missing',
  replaced: 'Replaced',
};

// The generic fallback is reserved for extensible technical identifiers. Keep known semantic IDs
// readable even if a future diagnostic surface routes one through that fallback by mistake.
const knownIdentifierLabels: Readonly<Record<string, string>> = {
  ...metricLabels,
  ...attentionFactorLabels,
  ...attentionActionLabels,
  none: 'None',
  calibration_rejected: 'Calibration rejected by the sensor',
};

const unitLabels: Record<string, string> = {
  none: '',
  ppm: 'ppm',
  degC: '°C',
  percent_rh: '% RH',
  hPa: 'hPa',
  ug_per_m3: 'µg/m³',
  particles_per_cm3: 'particles/cm³',
  um: 'µm',
  ppb: 'ppb',
  g_per_m3: 'g/m³',
  index_points: 'index points',
};

const qualityReasonLabels: Record<string, string> = {
  accuracy_not_guaranteed: 'Accuracy limited',
  warming_window: 'Assessment window warming up',
};

const weatherStateLabels: Record<WeatherResponse['state'], string> = {
  disabled: 'Disabled',
  waiting_for_dependencies: 'Waiting for network and time',
  fetching: 'Fetching weather',
  ready: 'Ready',
  stale: 'Stale data',
  provider_failed: 'Provider unavailable',
};

const weatherFreshnessLabels: Record<WeatherFreshness, string> = {
  unavailable: 'Unavailable',
  fresh: 'Fresh',
  stale: 'Stale',
  expired: 'Expired',
};

const espTransportDetailLabels: Partial<Record<number, string>> = {
  0x7001: 'Too many HTTP redirects',
  0x7002: 'HTTP connection could not be opened',
  0x7003: 'HTTP request data could not be sent',
  0x7004: 'HTTP response headers could not be read',
  0x7005: 'Unsupported HTTP transport',
  0x7006: 'HTTP connection is still pending',
  0x7007: 'HTTP transport would block',
  0x7008: 'HTTP connection was closed by the peer',
  0x7009: 'HTTP response was not modified',
  0x700a: 'HTTP byte range was rejected',
  0x700b: 'HTTP response timed out',
  0x700c: 'HTTP response was incomplete',
  0x801d: 'TLS response could not be read',
};

const weatherResultDetailLabel = (status: WeatherResultStatus, detail: number) => {
  if (detail === 0) return undefined;
  const code = `0x${detail.toString(16).toUpperCase()}`;
  const transportLabel = espTransportDetailLabels[detail];
  if (transportLabel !== undefined) return `${transportLabel} (${code})`;
  if (status === 'dns_failed') return `Hostname lookup failed (${code})`;
  if (status === 'tls_failed') return `TLS operation failed (${code})`;
  return `Platform error ${code}`;
};

// Values follow the TLS library pinned by ESP-IDF; unknown values retain their exact signed code.
const weatherTlsErrors: Record<number, string> = {
  [-80]: 'Connection reset by peer',
  [-135]: 'TLS library rejected a parameter',
  [-141]: 'TLS allocation failed: insufficient memory',
  [-0x2700]: 'Certificate verification failed',
  [-0x6600]: 'TLS handshake parameter mismatch',
  [-0x6800]: 'TLS operation timed out',
  [-0x6e00]: 'TLS handshake negotiation failed',
  [-0x7200]: 'Invalid TLS record',
  [-0x7780]: 'Server sent a fatal TLS alert',
};

const weatherTransportErrorLabel = (error: WeatherResponse['result']['transport_error']) => {
  const parts: string[] = [];
  if (error.tls_code !== 0) {
    const code = `${error.tls_code < 0 ? '-' : ''}0x${Math.abs(error.tls_code).toString(16).toUpperCase()}`;
    parts.push(`${weatherTlsErrors[error.tls_code] ?? 'TLS library error'} (${code})`);
  }
  const flags = error.certificate_flags;
  if (flags !== 0) {
    const reasons = [
      [0x01, 'expired'], [0x04, 'hostname mismatch'], [0x08, 'untrusted chain'], [0x0200, 'not yet valid'],
    ] as const;
    const labels = reasons.filter(([flag]) => (flags & flag) !== 0).map(([, label]) => label);
    parts.push(`Certificate: ${labels.length ? labels.join(', ') : 'verification flags'} (0x${flags.toString(16).toUpperCase()})`);
  }
  if (error.socket_errno !== 0) parts.push(`Socket errno ${error.socket_errno} (operation context)`);
  return parts.join(' · ');
};

export const weatherResultLabel = (result?: WeatherResponse['result']) => {
  if (!result) return 'Unavailable';
  const { status, detail, http_status, transport_error } = result;
  const http = http_status ? `HTTP\u00a0${http_status}` : '';
  const transport = weatherTransportErrorLabel(transport_error);
  // The deadline covers the entire request, including work after the HTTP status arrives.
  if (status === 'timeout') {
    const outcome = http ? `Timed out after ${http}` : 'Request timed out';
    const code = detail ? ` (0x${detail.toString(16).toUpperCase()})` : '';
    return [outcome + code, transport].filter(Boolean).join(' · ');
  }
  return [identifierLabel(status), http, weatherResultDetailLabel(status, detail), transport]
    .filter(Boolean).join(' · ');
};

const ioOperationLabels: Record<IoOperation, string> = {
  none: 'No bus operation',
  probe: 'Address probe',
  write: 'Command write',
  read: 'Response read',
  write_read: 'Combined write/read',
};

export const identifierLabel = (
  value: string | null | undefined,
  fallback = 'Unavailable',
) => {
  if (!value) return fallback;
  const knownLabel = knownIdentifierLabels[value];
  if (knownLabel !== undefined) return knownLabel;
  const words = value.split(/[._-]+/).filter(Boolean).map((word) =>
    tokenLabels[word.toLowerCase()] ?? word.toLowerCase());
  if (words.length === 0) return fallback;
  if (!(words[0].toLowerCase() in tokenLabels)) {
    words[0] = words[0].charAt(0).toUpperCase() + words[0].slice(1);
  }
  return words.join(' ');
};

const weatherConditionIcons: Record<WeatherCondition, IconName> = weatherIcons;
export const weatherIconName = (value: WeatherCondition | null): IconName =>
  value === null ? 'weather.unknown' : weatherConditionIcons[value] ?? 'weather.unknown';

export const qualityIconName = (quality: MetricQuality, reason: string): IconName | undefined => {
  if (reason === 'warming_up' || reason === 'warming_window') return 'quality.warming';
  switch (quality) {
    case 'valid': return undefined;
    case 'degraded': return 'quality.limited';
    case 'stale': return 'quality.stale';
    case 'invalid': return 'quality.invalid';
    case 'unavailable': return 'quality.unavailable';
  }
};

export const metricLabel = (id: string) => metricLabels[id] ?? identifierLabel(id);

export const conditionLevelLabel = (level: ConditionLevel | null | undefined, fallback = 'Starting') =>
  level === null || level === undefined ? fallback : conditionLevelLabels[level];

export const attentionFactorLabel = (
  factor: StationAttentionFactor | null | undefined,
  fallback = 'No current factor',
) => factor === null || factor === undefined ? fallback : attentionFactorLabels[factor];

export function attentionReasonLabel(factor: AttentionFactor): string {
  const label = attentionFactorLabels[factor];
  switch (factor) {
    case 'humidity_high':
    case 'humidity_low':
    case 'temperature_high':
    case 'temperature_low':
      return label;
    default:
      return `${label} elevated`;
  }
}

export const attentionActionLabel = (action: AttentionAction) => attentionActionLabels[action];

export const ioOperationLabel = (operation: IoOperation) => ioOperationLabels[operation];

export const unitLabel = (unit: string) => unitLabels[unit] ?? identifierLabel(unit);

export const metricStatusLabel = (quality: MetricQuality, reason: string) =>
  reason && reason !== 'none'
    ? qualityReasonLabels[reason] ?? identifierLabel(reason)
    : metricQualityLabels[quality];

export const systemSubsystemStatusLabel = (status: SystemSubsystemStatus) =>
  systemSubsystemStatusLabels[status];

export const systemHealthIssueLabel = (issue: SystemHealthIssue) => systemHealthIssueLabels[issue];

export const authenticationAuthorityLabel = (authority: AuthenticationAuthority) =>
  authenticationAuthorityLabels[authority];

export const mqttStateLabel = (state: MqttDiagnosticsResponse['state'] | undefined) =>
  state === undefined ? 'Unavailable' : mqttStateLabels[state];

export const networkStationStateLabel = (
  state: NetworkDiagnosticsResponse['station']['state'] | undefined,
) => state === undefined ? 'Unavailable' : networkStationStateLabels[state];

export const networkAssignmentLabel = (
  assignment: NetworkDiagnosticsResponse['station']['assignment'] | undefined,
) => assignment === undefined ? 'Unavailable' : networkAssignmentLabels[assignment];

export const timeValidityLabel = (validity: SystemTimeResponse['validity'] | undefined) =>
  validity === undefined ? 'Unavailable' : timeValidityLabels[validity];

export const timeSourceLabel = (source: SystemTimeResponse['source'] | undefined) =>
  source === undefined ? 'None' : timeSourceLabels[source];

export const timeSynchronizationResultLabel = (
  result: SystemTimeResponse['last_synchronization']['result'] | undefined,
) => result === undefined ? 'None' : timeSynchronizationResultLabels[result];

export const manualTimeStatusLabel = (status: ManualTimeOperationResponse['status']) =>
  manualTimeStatusLabels[status];

export const driverStateLabel = (state: DriverState) => driverStateLabels[state];

export const maintenanceStateLabel = (state: MaintenanceState) => maintenanceStateLabels[state];

export const maintenanceSubmissionStateLabel = (state: MaintenanceSubmissionState) =>
  maintenanceSubmissionStateLabels[state];

export const driverInputStateLabel = (state: DriverInputDiagnosticRecord['state']) =>
  driverInputStateLabels[state];

export const driverInputPurposeLabel = (purpose: DriverInputDiagnosticRecord['purpose']) =>
  driverInputPurposeLabels[purpose];

export const driverInputRequirementLabel = (
  requirement: DriverInputDiagnosticRecord['requirement'],
) => driverInputRequirementLabels[requirement];

export const driverInputQualityPolicyLabel = (
  policy: DriverInputDiagnosticRecord['quality_policy'],
) => driverInputQualityPolicyLabels[policy];

export const systemControlStateLabel = (state: SystemControlState) => systemControlStateLabels[state];

export const systemControlStatusLabel = (status: SystemControlStatus) =>
  systemControlStatusLabels[status];

export const inventoryLoadStatusLabel = (status: InventoryLoadStatus | undefined) =>
  status === undefined ? 'Unavailable' : inventoryLoadStatusLabels[status];

export const inventoryReconciliationStatusLabel = (
  status: InventoryReconciliationStatus | null | undefined,
) => status === null || status === undefined ? 'Unavailable' : inventoryReconciliationStatusLabels[status];

export const inventoryObservationKindLabel = (kind: InventoryObservationKind) =>
  kind === null ? 'Unavailable' : inventoryObservationKindLabels[kind];

export const inventoryDeviceMatchLabel = (match: InventoryDeviceMatch, fallback = 'Not observed') =>
  match === null ? fallback : inventoryDeviceMatchLabels[match];

export const weatherStateLabel = (state: WeatherResponse['state'] | undefined) =>
  state === undefined ? 'Unavailable' : weatherStateLabels[state];

export const weatherFreshnessLabel = (freshness: WeatherFreshness | undefined) =>
  freshness === undefined ? 'Unavailable' : weatherFreshnessLabels[freshness];

export const diagnosticStateTone = (state: DiagnosticServiceState | undefined): DiagnosticStateTone =>
  state === undefined ? 'progress' : diagnosticStateTones[state];
