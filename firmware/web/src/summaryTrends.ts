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
  return [...new Set((summary ?? []).flatMap((choice) => {
    const id = choice.metric;
    return choice.group !== 'auxiliary' &&
      catalog?.metrics.some((metric) => metric.id === id) ? [id] : [];
  }))];
}

export function summaryTrendData(history?: HistoryResponse) {
  const buckets = history?.series?.buckets.slice(-summaryTrendBuckets) ?? [];
  const points: [number[], (number | null)[]] = [
    buckets.map((bucket) => (bucket.start_ms + bucket.end_ms) / 2_000),
    buckets.map((bucket) => bucket.value?.mean ?? null),
  ];
  return { buckets, points };
}

export function historyTrendRuns(values: readonly (number | null)[]): [number, number][] {
  const runs: [number, number][] = [];
  let start = 0;
  for (let index = 0; index <= values.length; index++) {
    if (index < values.length && values[index] !== null) continue;
    if (index - start >= 2) runs.push([start, index - 1]);
    start = index + 1;
  }
  return runs;
}
