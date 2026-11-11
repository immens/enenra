import { useEffect, useRef } from 'preact/hooks';
import uPlot from 'uplot';
import 'uplot/dist/uPlot.min.css';

import { metricLabel, unitLabel } from './presentation';
import type { HistoryResponse } from './types';
import { summaryTrendData } from './summaryTrends';
import { historyTimeRange } from './historyTimeRange';

interface Props {
  history: HistoryResponse;
}

interface FrameProps {
  history: HistoryResponse | undefined;
  loading: boolean;
  selectedMetricId: string;
  selectedHasHistory: boolean;
}

export function HistoryChart({ history }: Props) {
  const host = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (!host.current || !history.series || history.series.buckets.length === 0) return;
    // Canvas cannot consume CSS var() strings; resolve the same generated palette once per chart.
    const palette = getComputedStyle(host.current);
    const axisColor = palette.getPropertyValue('--en-color-chart-axis').trim();
    const gridColor = palette.getPropertyValue('--en-color-chart-grid').trim();
    const seriesColor = palette.getPropertyValue('--en-color-accent').trim();
    const newest = history.series.buckets.at(-1)?.end_ms ?? 0;
    const spanMs = newest - history.series.buckets[0].start_ms;
    const wallTime = history.wall_time;
    let wallTimeFormatter: Intl.DateTimeFormat | undefined;
    if (wallTime) {
      try {
        wallTimeFormatter = new Intl.DateTimeFormat(undefined, {
          hour: '2-digit', minute: '2-digit', timeZone: wallTime.time_zone,
          ...(spanMs < 3_600_000 ? { second: '2-digit' } as const : {}),
        });
      } catch {
        wallTimeFormatter = undefined;
      }
    }
    const showWallTime = wallTime !== null && wallTimeFormatter !== undefined;
    const x = history.series.buckets.map((bucket) => showWallTime
      ? wallTime.utc_unix_seconds + ((bucket.start_ms - wallTime.captured_ms) / 1_000)
      : (bucket.start_ms - newest) / 3_600_000);
    const y = history.series.buckets.map((bucket) => bucket.value?.mean ?? null);
    const chart = new uPlot({
      width: Math.max(280, host.current.clientWidth),
      height: 220,
      legend: { show: false },
      cursor: { drag: { x: false, y: false } },
      scales: { x: { time: showWallTime, range: historyTimeRange(x,
        history.bucket_duration_ms / (showWallTime ? 1_000 : 3_600_000)) } },
      axes: [
        {
          label: showWallTime ? wallTime.time_zone : 'hours',
          space: 80,
          stroke: axisColor, grid: { stroke: gridColor },
          ...(wallTimeFormatter ? {
            values: (_plot: uPlot, ticks: number[]) => ticks.map((value) =>
              wallTimeFormatter.format(new Date(value * 1_000))),
          } : {}),
        },
        {
          label: unitLabel(history.series.metric.unit),
          stroke: axisColor,
          grid: { stroke: gridColor },
        },
      ],
      series: [{}, { stroke: seriesColor, width: 2, spanGaps: false }],
    }, [x, y], host.current);
    const resize = new ResizeObserver(([entry]) => chart.setSize({
      width: Math.max(280, Math.floor(entry.contentRect.width)),
      height: 220,
    }));
    resize.observe(host.current);
    return () => {
      resize.disconnect();
      chart.destroy();
    };
  }, [history]);

  return <div class="chart" ref={host} aria-label="24-hour trend chart" />;
}

export function HistoryChartFrame({
  history, loading, selectedMetricId, selectedHasHistory,
}: FrameProps) {
  const matchesSelection = history?.series?.metric.id === selectedMetricId;
  const showChart = matchesSelection || (loading && history?.series !== null);
  const reserveChartHeight = loading || selectedHasHistory || showChart;

  return <div class={reserveChartHeight ? 'relative min-h-[238px]' : ''}
    aria-busy={loading ? 'true' : undefined}>
    {showChart && history && <div class={loading ? 'opacity-40' : ''}
      aria-hidden={loading ? 'true' : undefined}>
      <HistoryChart history={history} />
    </div>}
    {loading
      ? <p class="absolute inset-x-0 bottom-0 flex h-[220px] items-center justify-center bg-base-200/80 text-sm text-base-content/70"
        role="status" aria-live="polite">Loading {metricLabel(selectedMetricId)} trend…</p>
      : !matchesSelection &&
        <p class="mt-3 text-sm text-base-content/60">Waiting for the first history sample.</p>}
  </div>;
}

/** A stock uPlot sparkline over existing means; absent buckets stay absent. */
export function SummarySparkline({ history, metricId }: { history: HistoryResponse; metricId: string }) {
  const host = useRef<HTMLDivElement>(null);
  useEffect(() => {
    if (!host.current) return;
    const palette = getComputedStyle(host.current);
    const normal = palette.getPropertyValue('--en-color-accent').trim();
    const limited = palette.getPropertyValue('--en-color-warning').trim();
    const data = summaryTrendData(history);
    const chart = new uPlot({
      width: Math.max(1, host.current.clientWidth), height: 72,
      legend: { show: false }, cursor: { show: false },
      select: { show: false, left: 0, top: 0, width: 0, height: 0 },
      scales: { x: { time: false, range: historyTimeRange(data[0], history.bucket_duration_ms / 1_000) } },
      axes: [{ show: false }, { show: false }],
      padding: [8, 4, 8, 4],
      series: [{}, ...[normal, limited].map((stroke) => ({
        stroke, width: 2, spanGaps: false, points: { show: true, size: 3 },
      }))],
    }, data, host.current);
    const resize = new ResizeObserver(([entry]) => chart.setSize({
      width: Math.max(1, Math.floor(entry.contentRect.width)), height: 72,
    }));
    resize.observe(host.current);
    return () => { resize.disconnect(); chart.destroy(); };
  }, [history]);
  return <div ref={host} role="img" aria-label={`3-hour ${metricLabel(metricId)} trend; gaps are missing samples`} />;
}
