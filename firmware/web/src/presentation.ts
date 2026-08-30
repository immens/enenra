import type {
  IoOperation, MqttDiagnosticsResponse, NetworkDiagnosticsResponse, SystemHealthResponse,
  WeatherFreshness, WeatherResponse,
} from './types';

export type DiagnosticStateTone = 'neutral' | 'healthy' | 'progress' | 'warning' | 'failure';

type DiagnosticServiceState = SystemHealthResponse['status'] |
  MqttDiagnosticsResponse['state'] |
  NetworkDiagnosticsResponse['station']['state'] |
  WeatherResponse['state'];

const diagnosticStateTones: Record<DiagnosticServiceState, DiagnosticStateTone> = {
  disabled: 'neutral',
  healthy: 'healthy',
  connected: 'healthy',
  ready: 'healthy',
  starting: 'progress',
  waiting_for_network: 'progress',
  waiting_for_dependencies: 'progress',
  connecting: 'progress',
  fetching: 'progress',
  degraded: 'warning',
  reconnect_wait: 'warning',
  unconfigured: 'warning',
  stale: 'warning',
  failed: 'failure',
  fault: 'failure',
  provider_failed: 'failure',
};

const tokenLabels: Record<string, string> = {
  ap: 'AP',
  bme280: 'BME280',
  bmp280: 'BMP280',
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
  sntp: 'SNTP',
  sps30: 'SPS30',
  ssd1306: 'SSD1306',
  tcp: 'TCP',
  tls: 'TLS',
  utc: 'UTC',
  voc: 'VOC',
  wifi: 'Wi-Fi',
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
  absolute_humidity: 'Absolute humidity',
  co2_condition: 'CO₂ condition',
  particulate_condition: 'Particulate condition',
  voc_condition: 'VOC condition',
  comfort_condition: 'Comfort condition',
  overall_attention: 'Overall attention',
  dominant_factor: 'Dominant factor',
  primary_action: 'Primary action',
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
};

const qualityReasonLabels: Record<string, string> = {
  accuracy_not_guaranteed: 'Accuracy limited',
};

const weatherStateLabels: Record<WeatherResponse['state'], string> = {
  disabled: 'Disabled',
  unconfigured: 'Not configured',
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
  const words = value.split(/[._-]+/).filter(Boolean).map((word) =>
    tokenLabels[word.toLowerCase()] ?? word.toLowerCase());
  if (words.length === 0) return fallback;
  if (!(words[0].toLowerCase() in tokenLabels)) {
    words[0] = words[0].charAt(0).toUpperCase() + words[0].slice(1);
  }
  return words.join(' ');
};

export const metricLabel = (id: string) => metricLabels[id] ?? identifierLabel(id);

export const ioOperationLabel = (operation: IoOperation) => ioOperationLabels[operation];

export const unitLabel = (unit: string) => unitLabels[unit] ?? identifierLabel(unit);

export const metricStatusLabel = (quality: string, reason: string) =>
  reason && reason !== 'none'
    ? qualityReasonLabels[reason] ?? identifierLabel(reason)
    : identifierLabel(quality);

export const weatherStateLabel = (state: WeatherResponse['state'] | undefined) =>
  state === undefined ? 'Unavailable' : weatherStateLabels[state];

export const weatherFreshnessLabel = (freshness: WeatherFreshness | undefined) =>
  freshness === undefined ? 'Unavailable' : weatherFreshnessLabels[freshness];

export const diagnosticStateTone = (state: DiagnosticServiceState | undefined): DiagnosticStateTone =>
  state === undefined ? 'progress' : diagnosticStateTones[state];
