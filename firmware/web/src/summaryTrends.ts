import type { HistoryResponse, StationSummary } from './types';

export const summaryTrendBuckets = 36;
export const summaryTrendRefreshMs = 300_000;

export function summaryTrendHasSamples(history: HistoryResponse | undefined): boolean {
  return history?.series?.buckets.some((bucket) => bucket.value !== null) ?? false;
}

/** An empty initial response is not a loaded trend when its source has just become usable. */
export function summaryFirstPointIds(trends: Readonly<Record<string, HistoryResponse>>, readyIds: readonly string[]): string[] {
  return readyIds.filter((id) => trends[id] !== undefined && !summaryTrendHasSamples(trends[id]));
}

// The server's shared selector owns alternatives; only actually selected history series are requested.
export function summaryTrendMetrics(summary: StationSummary | null, catalog?: HistoryResponse): string[] {
  const keys = ['co2', 'pm2_5', 'pm10', 'voc', 'nox', 'formaldehyde'] as const;
  return [...new Set(keys.flatMap((key) => {
    const id = summary?.[key]?.metric;
    return id && catalog?.metrics.some((metric) => metric.id === id) ? [id] : [];
  }))];
}

export function summaryTrendData(history: HistoryResponse): [number[], (number | null)[], (number | null)[]] {
  const buckets = history.series?.buckets.slice(-summaryTrendBuckets) ?? [];
  return [
    buckets.map((bucket) => bucket.start_ms / 1_000),
    buckets.map((bucket) => bucket.value?.quality === 'valid' ? bucket.value.mean : null),
    buckets.map((bucket) => bucket.value && bucket.value.quality !== 'valid' ? bucket.value.mean : null),
  ];
}
