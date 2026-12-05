import type { HistoryResponse, StationMetric } from './types';

export interface HistoryMetricChoice {
  id: string;
  unit: string;
  hasCurrentReading: boolean;
}

export function hasCurrentReading(metric: StationMetric): boolean {
  return typeof metric.value === 'number' && Number.isFinite(metric.value) &&
    (metric.quality === 'valid' || metric.quality === 'degraded');
}

export function historyMetricChoices(history: HistoryResponse, currentMetrics: readonly StationMetric[] | undefined): HistoryMetricChoice[] {
  const choices: HistoryMetricChoice[] = [];
  history.metrics.forEach((metric) => {
    const current = currentMetrics?.some((value) => value.id === metric.id && hasCurrentReading(value)) ?? false;
    if (current || metric.has_samples) {
      choices.push({ id: metric.id, unit: metric.unit, hasCurrentReading: current });
    }
  });
  return choices;
}
