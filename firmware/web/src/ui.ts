import { useEffect, useState } from 'preact/hooks';
import type {
  DiagnosticEventSeverity, DriverInputDiagnosticRecord, DriverState,
} from './types';
import type { DiagnosticStateTone } from './presentation';

export function useInlineDetails() {
  const [media] = useState(() => matchMedia('(max-width: 39.99rem), (pointer: coarse)'));
  const [inline, setInline] = useState(media.matches);
  useEffect(() => {
    const change = () => setInline(media.matches);
    media.addEventListener('change', change);
    return () => media.removeEventListener('change', change);
  }, [media]);
  return inline;
}

const diagnosticText: Record<DiagnosticStateTone, string> = {
  neutral: 'text-base-content/70',
  healthy: 'text-success',
  progress: 'text-info',
  warning: 'text-warning',
  failure: 'text-error',
};

export const diagnosticTextClass = (tone: DiagnosticStateTone) => diagnosticText[tone];

const driverTones: Record<DriverState, DiagnosticStateTone> = {
  detected: 'progress', initializing: 'progress', operational: 'healthy',
  degraded: 'warning', failed: 'failure', unavailable: 'warning',
};

export const driverTextClass = (state: DriverState) => diagnosticText[driverTones[state]];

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

const eventMarkerClasses: Record<DiagnosticEventSeverity, string> = {
  info: 'd-status d-status-info mt-2',
  warning: 'd-status d-status-warning mt-2',
  error: 'd-status d-status-error mt-2',
};

export const eventMarkerClass = (severity: DiagnosticEventSeverity) => eventMarkerClasses[severity];
