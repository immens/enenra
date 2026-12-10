import { useEffect, useId, useRef, useState } from 'preact/hooks';
import uPlot from 'uplot';
import 'uplot/dist/uPlot.min.css';

import { Icon } from './Icon';
import { metricLabel, metricStatusLabel, qualityIconName, unitLabel } from './presentation';
import type { HistoryAggregate, HistoryResponse } from './types';
import { historyTrendRuns, summaryTrendBuckets, summaryTrendData, summaryTrendHasSamples } from './summaryTrends';
import { fullHistoryBuckets, historyBucketMs, historyTimeRange, historyValueRange } from './historyTimeRange';

interface FrameProps {
  history: HistoryResponse | undefined;
  loading: boolean;
  selectedMetricId: string;
  unit: string;
  readFailed: boolean;
  onRetry: () => void;
}

interface HistoryPoint {
  interval: string;
  x: number;
  y: number;
  right: number;
  value: HistoryAggregate;
}

const historyNumber = new Intl.NumberFormat(undefined, { maximumSignificantDigits: 5 });
const historyChartHeight = 220;
const trendSpline = uPlot.paths.spline?.() ?? uPlot.paths.linear?.();

type HistoryBucket = NonNullable<HistoryResponse['series']>['buckets'][number];

function historyTrendSeries(buckets: readonly HistoryBucket[], means: readonly (number | null)[],
  toX: (ms: number) => number, palette: CSSStyleDeclaration): uPlot.Series[] {
  const runs = historyTrendRuns(means);
  const paths = (limited: boolean): uPlot.Series.PathBuilder => (plot, series) => {
    const clip = new Path2D();
    for (const { start_ms, end_ms, value } of buckets) {
      if (!value || (value.quality !== 'valid') !== limited) continue;
      const left = plot.valToPos(toX(start_ms), 'x', true);
      const right = plot.valToPos(toX(end_ms), 'x', true);
      clip.rect(left, plot.bbox.top, right - left, plot.bbox.height);
    }
    // Both styles share the same curve. A gap starts a separate run.
    const stroke = new Path2D();
    for (const [first, last] of runs) {
      const segment = trendSpline?.(plot, series, first, last)?.stroke;
      if (segment instanceof Path2D) stroke.addPath(segment);
    }
    return { stroke, clip };
  };
  return [{}, {
    paths: paths(false), stroke: palette.getPropertyValue('--en-color-accent').trim(),
    width: 2, pxAlign: false, points: { show: false },
  }, {
    paths: paths(true), stroke: palette.getPropertyValue('--en-color-warning').trim(),
    width: 2, pxAlign: false, dash: [4, 3], points: { show: false },
  }];
}

function HistoryChart({ history, unit }: { history?: HistoryResponse; unit: string }) {
  const host = useRef<HTMLDivElement>(null);
  const inspected = useRef<{ startMs: number; revision: number; hovering: boolean }>(undefined);
  const hintId = useId();
  const [point, setPoint] = useState<HistoryPoint>();
  const hasSamples = summaryTrendHasSamples(history);
  const pointIcon = point && point.value.quality !== 'valid'
    ? qualityIconName(point.value.quality, point.value.reason) : undefined;

  useEffect(() => {
    const target = host.current;
    if (!target) return;
    // Canvas cannot consume CSS var() strings; resolve the same generated palette once per chart.
    const palette = getComputedStyle(target);
    const axisColor = palette.getPropertyValue('--en-color-chart-axis').trim();
    const gridColor = palette.getPropertyValue('--en-color-chart-grid').trim();
    const series = history?.series;
    const buckets = series?.buckets ?? [];
    const newest = buckets.at(-1)?.end_ms ?? 0;
    const wallTime = buckets.length > 0 ? history?.wall_time : undefined;
    let formatter: Intl.DateTimeFormat | undefined;
    if (wallTime) {
      try {
        formatter = new Intl.DateTimeFormat(undefined, {
          hour: '2-digit', minute: '2-digit', timeZone: wallTime.time_zone,
        });
      } catch { /* Fall back to the relative range. */ }
    }
    const clock = formatter ? wallTime : undefined;
    const xUnitsMs = clock ? 1_000 : 3_600_000;
    const toX = (ms: number) => clock ? clock.utc_unix_seconds + (ms - clock.captured_ms) / xUnitsMs
      : (ms - newest) / xUnitsMs;
    const chartTime = formatter;
    const bucketWidth = (history?.bucket_duration_ms ?? historyBucketMs) / xUnitsMs;
    const x = buckets.map(({ start_ms, end_ms }) => toX((start_ms + end_ms) / 2));
    const y = buckets.map((bucket) => bucket.value?.mean ?? null);
    const observed = y.flatMap((value, index) => value === null ? [] : [index]);
    const chart = new uPlot({
      width: Math.max(1, target.clientWidth),
      height: historyChartHeight,
      legend: { show: false },
      cursor: {
        show: hasSamples, x: false, y: false, drag: { x: false, y: false },
        bind: { mousemove: () => null, mouseleave: () => null },
        points: { size: 7 },
        dataIdx: (_plot, seriesIndex, index) => {
          if (seriesIndex === 0) return index;
          const value = buckets[index]?.value;
          return value && (value.quality !== 'valid') === (seriesIndex === 2) ? index : null;
        },
      },
      scales: {
        x: { time: Boolean(clock), range: historyTimeRange(toX(newest), bucketWidth, fullHistoryBuckets) },
        y: { range: hasSamples ? (_plot, min, max) => historyValueRange(min, max) : [0, 1] },
      },
      axes: [
        {
          label: clock ? undefined : 'Hours from newest bucket',
          space: 64,
          stroke: axisColor, grid: { stroke: gridColor },
          ...(chartTime ? {
            values: (_plot: uPlot, ticks: number[]) => ticks.map((value) =>
              chartTime.format(new Date(value * 1_000))),
          } : { incrs: [1, 2, 3, 4, 6, 8, 12, 24] }),
        },
        {
          label: unitLabel(unit),
          size: 60,
          stroke: axisColor,
          grid: { stroke: gridColor },
          ...(hasSamples ? {} : { splits: () => [] }),
        },
      ],
      series: historyTrendSeries(buckets, y, toX, palette),
    }, [x, y, y], target);
    const listeners = new AbortController();
    let activeIndex = -1;
    let hovering = inspected.current?.hovering ?? false;
    const hidePoint = () => {
      inspected.current = undefined;
      if (activeIndex >= 0) chart.setCursor({ left: -10, top: -10 });
      activeIndex = -1;
      setPoint(undefined);
    };
    const inspect = (index: number, reposition = false) => {
      if (index === activeIndex && !reposition) return;
      const bucket = buckets[index];
      if (!bucket?.value) {
        hidePoint();
        return;
      }
      activeIndex = index;
      inspected.current = { startMs: bucket.start_ms, revision: history?.revision ?? 0, hovering };
      const left = chart.valToPos(x[index], 'x');
      const markerX = chart.over.offsetLeft + left;
      chart.setCursor({ left, top: 0 });
      const interval = chartTime
        ? `${chartTime.format(new Date(toX(bucket.start_ms) * 1_000))}–${chartTime.format(new Date(toX(bucket.end_ms) * 1_000))}`
        : `${Math.round((newest - bucket.end_ms) / 60_000)}–${Math.round((newest - bucket.start_ms) / 60_000)} min before range end`;
      setPoint({
        interval, value: bucket.value, x: markerX, right: chart.width - markerX,
        y: chart.over.offsetTop + chart.valToPos(bucket.value.mean, 'y'),
      });
    };
    const previous = inspected.current;
    const retained = previous && history && history.revision >= previous.revision
      ? buckets.findIndex((bucket) => bucket.start_ms === previous.startMs) : -1;
    if (retained >= 0) inspect(retained);
    else hidePoint();
    target.addEventListener('keydown', (event) => {
      if (event.key === 'Escape' && activeIndex >= 0) {
        hidePoint();
        return;
      }
      if (!hasSamples || (event.key !== 'ArrowLeft' && event.key !== 'ArrowRight')) return;
      event.preventDefault();
      hovering = false;
      const step = event.key === 'ArrowLeft' ? -1 : 1;
      const position = activeIndex < 0 ? observed.length - 1 : observed.indexOf(activeIndex) + step;
      const index = observed[position];
      if (index !== undefined) inspect(index);
    }, { signal: listeners.signal });
    target.addEventListener('blur', hidePoint, { signal: listeners.signal });
    const readPointer = (event: PointerEvent) => {
      const left = event.clientX - chart.over.getBoundingClientRect().left;
      const time = chart.posToVal(left, 'x');
      const start = toX(buckets[0]?.start_ms ?? 0);
      inspect(Math.floor((time - start) / bucketWidth));
    };
    chart.over.addEventListener('pointermove', (event) => {
      if (event.pointerType !== 'mouse') return;
      hovering = true;
      readPointer(event);
    }, { signal: listeners.signal });
    chart.over.addEventListener('pointerleave', () => {
      if (hovering) hidePoint();
    }, { signal: listeners.signal });
    chart.over.addEventListener('pointerup', (event) => {
      if (event.pointerType === 'mouse') return;
      hovering = false;
      readPointer(event);
    }, { signal: listeners.signal });
    const resize = new ResizeObserver(([entry]) => {
      chart.setSize({ width: Math.max(1, Math.floor(entry.contentRect.width)), height: historyChartHeight });
      if (activeIndex >= 0) queueMicrotask(() => {
        if (!listeners.signal.aborted && activeIndex >= 0) inspect(activeIndex, true);
      });
    });
    resize.observe(target);
    return () => {
      listeners.abort();
      resize.disconnect();
      chart.destroy();
    };
  }, [history, unit, hasSamples]);

  return <div class="relative">
    <div class="w-full [contain:inline-size] rounded-sm focus-visible:outline-2 focus-visible:outline-primary" ref={host}
      style={{ height: `${historyChartHeight}px` }}
      role={hasSamples ? 'group' : 'img'} aria-label="24-hour trend chart"
      tabIndex={hasSamples ? 0 : undefined} aria-describedby={hasSamples ? hintId : undefined} />
    {hasSamples && <span id={hintId} class="sr-only">Use the left and right arrow keys to inspect intervals.</span>}
    <div aria-live="polite">
      {point && <div class={`d-tooltip d-tooltip-open pointer-events-none absolute z-10 [--tt-bg:var(--color-base-100)]
        ${point.y < historyChartHeight / 2 ? 'd-tooltip-bottom' : 'd-tooltip-top'}`}
        style={{ left: `${point.x}px`, top: `${point.y}px` }}>
        <div role="tooltip" class="d-tooltip-content max-w-48 border border-base-content/30 px-3 py-2
          text-left text-xs text-base-content tabular-nums shadow-lg shadow-black/40"
          style={{ transform: `translateX(clamp(${8 - point.x}px, -50%, calc(${point.right - 8}px - 100%)))` }}>
          <p class="text-base-content/70">{point.interval}</p>
          <p class="mt-1 text-sm font-medium">Mean {historyNumber.format(point.value.mean)} {unitLabel(unit)}</p>
          <p class="text-base-content/70">{historyNumber.format(point.value.min)}–{historyNumber.format(point.value.max)} {unitLabel(unit)} · {point.value.count} {point.value.count === 1 ? 'sample' : 'samples'}</p>
          {pointIcon && <p class="flex items-center gap-1 text-warning">
            <Icon name={pointIcon} class="size-4" />{metricStatusLabel(point.value.quality, point.value.reason)}
          </p>}
          {point.value.source_changed && <p class="text-base-content/70">Source changed</p>}
        </div>
      </div>}
    </div>
  </div>;
}

export function HistoryChartFrame({
  history, loading, selectedMetricId, unit, readFailed, onRetry,
}: FrameProps) {
  const selectedHistory = history?.series?.metric.id === selectedMetricId ? history : undefined;
  const hasSamples = summaryTrendHasSamples(selectedHistory);
  const message = readFailed ? 'Could not refresh this history series.'
    : hasSamples ? undefined : loading ? `Loading ${metricLabel(selectedMetricId)} trend…`
      : 'Waiting for the first history sample.';

  return <div class="relative mt-[18px]">
    <HistoryChart history={selectedHistory} unit={unit} />
    {message && <div class={`pointer-events-none absolute inset-0 flex justify-center px-3 ${hasSamples ? 'items-start pt-3' : 'items-center'}`}>
      <div class="grid justify-items-center gap-2 rounded-lg bg-base-200 px-3 py-2 text-center">
        <p role="status" class={`text-sm ${readFailed ? 'text-warning' : 'text-base-content/70'}`}>{message}</p>
        {readFailed && <button type="button" class="d-btn d-btn-sm d-btn-soft pointer-events-auto" onClick={onRetry}>
          Retry history
        </button>}
      </div>
    </div>}
  </div>;
}

export function SummarySparkline({ history, metricId }: { history?: HistoryResponse; metricId: string }) {
  const host = useRef<HTMLDivElement>(null);
  useEffect(() => {
    if (!host.current) return;
    const palette = getComputedStyle(host.current);
    const { buckets, points: [times, means] } = summaryTrendData(history);
    const end = (buckets.at(-1)?.end_ms ?? 0) / 1_000;
    const range = historyTimeRange(end, (history?.bucket_duration_ms ?? historyBucketMs) / 1_000, summaryTrendBuckets);
    const chart = new uPlot({
      width: Math.max(1, host.current.clientWidth), height: 72,
      legend: { show: false }, cursor: { show: false },
      select: { show: false, left: 0, top: 0, width: 0, height: 0 },
      scales: { x: { time: false, range } },
      axes: [{ show: false }, { show: false }],
      padding: [8, 4, 8, 4],
      series: historyTrendSeries(buckets, means, (ms) => ms / 1_000, palette),
    }, [times, means, means], host.current);
    const resize = new ResizeObserver(([entry]) => chart.setSize({
      width: Math.max(1, Math.floor(entry.contentRect.width)), height: 72,
    }));
    resize.observe(host.current);
    return () => { resize.disconnect(); chart.destroy(); };
  }, [history]);
  const limited = history?.series?.buckets.some(({ value }) => value && value.quality !== 'valid');
  return <div ref={host} class="[contain:inline-size]" role="img" aria-label={`3-hour ${metricLabel(metricId)} trend. Gaps have no samples${
    limited ? '. Dashed sections have limited accuracy' : ''}`} />;
}
