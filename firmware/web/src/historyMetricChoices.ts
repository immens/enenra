import type { HistoryResponse, StationMetric } from './types';

export interface HistoryMetricChoice {
  id: string;
  hasCurrentReading: boolean;
  hasHistory: boolean;
}

export function historyMetricChoices(history: HistoryResponse, currentMetrics: readonly StationMetric[] | undefined): HistoryMetricChoice[] {
  const choices: HistoryMetricChoice[] = [];
  history.metrics.forEach((metric) => {
    const hasCurrentReading = currentMetrics?.some((current) => current.id === metric.id &&
      typeof current.value === 'number' && Number.isFinite(current.value) &&
      (current.quality === 'valid' || current.quality === 'degraded')) ?? false;
    if (hasCurrentReading || metric.has_samples) {
      choices.push({ id: metric.id, hasCurrentReading, hasHistory: metric.has_samples });
    }
  });
  return choices;
}

export function selectedHistoryMetric(choices: readonly HistoryMetricChoice[], selectedId: string | undefined): HistoryMetricChoice | undefined {
  return choices.find((choice) => choice.id === selectedId) ?? choices[0];
}
