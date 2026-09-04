import type {
  DiagnosticEventSeverity, DiagnosticHeadroomStatus, DriverInputDiagnosticRecord, DriverState,
  MetricQuality, WeatherFreshness,
} from './types';
import type { DiagnosticStateTone } from './presentation';

const diagnosticBadgeClasses: Record<DiagnosticStateTone, string> = {
  neutral: 'd-badge d-badge-soft',
  healthy: 'd-badge d-badge-soft d-badge-success',
  progress: 'd-badge d-badge-soft d-badge-info',
  warning: 'd-badge d-badge-soft d-badge-warning',
  failure: 'd-badge d-badge-soft d-badge-error',
};

export const diagnosticBadgeClass = (tone: DiagnosticStateTone) => diagnosticBadgeClasses[tone];

const driverBadgeClasses: Record<DriverState, string> = {
  detected: 'd-badge d-badge-soft d-badge-warning',
  initializing: 'd-badge d-badge-soft d-badge-warning',
  operational: 'd-badge d-badge-soft d-badge-success',
  degraded: 'd-badge d-badge-soft d-badge-warning',
  failed: 'd-badge d-badge-soft d-badge-error',
  unavailable: 'd-badge d-badge-soft d-badge-error',
};

export const driverBadgeClass = (state: DriverState) => driverBadgeClasses[state];

const metricCardClasses: Record<MetricQuality, string> = {
  valid: 'd-stat rounded-box border border-success/40 bg-base-200',
  degraded: 'd-stat rounded-box border border-warning/60 bg-base-200',
  stale: 'd-stat rounded-box border border-error/60 bg-base-200',
  invalid: 'd-stat rounded-box border border-error/60 bg-base-200',
  unavailable: 'd-stat rounded-box border border-error/60 bg-base-200',
};

export const metricCardClass = (quality: MetricQuality) => metricCardClasses[quality];

const resourceCardClasses: Record<DiagnosticHeadroomStatus, string> = {
  healthy: 'd-card d-card-border border-t-success/50 bg-base-200 p-5 [&_strong]:mt-2 [&_strong]:block',
  degraded: 'd-card d-card-border border-t-warning bg-base-200 p-5 [&_strong]:mt-2 [&_strong]:block',
  not_present: 'd-card d-card-border border-t-base-content/40 bg-base-200 p-5 [&_strong]:mt-2 [&_strong]:block',
};

export const resourceCardClass = (status: DiagnosticHeadroomStatus) => resourceCardClasses[status];

type InventoryMatch = 'matched' | 'missing' | 'replaced' | 'additional' | 'pending';
const inventoryBadgeClasses: Record<InventoryMatch, string> = {
  matched: 'd-badge d-badge-soft d-badge-success d-badge-sm',
  missing: 'd-badge d-badge-soft d-badge-warning d-badge-sm',
  replaced: 'd-badge d-badge-soft d-badge-warning d-badge-sm',
  additional: 'd-badge d-badge-soft d-badge-warning d-badge-sm',
  pending: 'd-badge d-badge-soft d-badge-warning d-badge-sm',
};

export const inventoryBadgeClass = (match: InventoryMatch) => inventoryBadgeClasses[match];

const inputBadgeClasses: Record<DriverInputDiagnosticRecord['state'], string> = {
  missing: 'd-badge d-badge-soft d-badge-warning d-badge-sm',
  pending: 'd-badge d-badge-soft d-badge-warning d-badge-sm',
  active: 'd-badge d-badge-soft d-badge-success d-badge-sm',
  stale: 'd-badge d-badge-soft d-badge-warning d-badge-sm',
  rejected: 'd-badge d-badge-soft d-badge-error d-badge-sm',
  apply_failed: 'd-badge d-badge-soft d-badge-error d-badge-sm',
};

export const inputBadgeClass = (state: DriverInputDiagnosticRecord['state']) => inputBadgeClasses[state];

const freshnessBadgeClasses: Record<WeatherFreshness, string> = {
  fresh: 'd-badge d-badge-soft d-badge-success',
  stale: 'd-badge d-badge-soft d-badge-warning',
  expired: 'd-badge d-badge-soft d-badge-warning',
  unavailable: 'd-badge d-badge-soft d-badge-warning',
};

export const freshnessBadgeClass = (freshness: WeatherFreshness) => freshnessBadgeClasses[freshness];

const eventMarkerClasses: Record<DiagnosticEventSeverity, string> = {
  info: 'd-status d-status-info mt-2',
  warning: 'd-status d-status-warning mt-2',
  error: 'd-status d-status-error mt-2',
};

export const eventMarkerClass = (severity: DiagnosticEventSeverity) => eventMarkerClasses[severity];
