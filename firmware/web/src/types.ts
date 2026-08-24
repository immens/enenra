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
