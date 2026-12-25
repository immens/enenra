import type { TargetedMouseEvent, TargetedPointerEvent } from 'preact';
import { useEffect, useId, useRef, useState } from 'preact/hooks';
import uPlot from 'uplot';
import 'uplot/dist/uPlot.min.css';

import { fetchHistory } from './api';
import { startVisiblePoll } from './visiblePoll';
import { useInlineDetails } from './ui';
import { Icon } from './Icon';
import { conditionLevelLabel, metricLabel, metricStatusLabel, qualityIconName, unitLabel } from './presentation';
import type { ConditionLevel, HistoryAggregate, HistoryProfileBands, HistoryResponse } from './types';
import { historyProfileBand, historyTrendRuns, summaryTrendBuckets, summaryTrendData, summaryTrendHasSamples } from './summaryTrends';
import { fullHistoryBuckets, historyBucketMs, HistoryCursor, historySlot, historyTimeRange, historyValueRange } from './historyTimeRange';

interface FrameProps {
  metricId: string;
  unit: string;
  cursor: HistoryCursor;
  onCatalog: (response: HistoryResponse) => void;
}

interface HistoryPoint {
  peer: boolean;
  interval: string;
  x: number;
  y: number;
  right: number;
  value: HistoryAggregate | null;
  previous: number | undefined;
  next: number | undefined;
}

const historyNumber = new Intl.NumberFormat(undefined, { maximumSignificantDigits: 5 });
const historyChartHeight = 220;
const intervalHoldDelayMs = 500;
const intervalRepeatMs = 120;
const trendSpline = uPlot.paths.spline?.() ?? uPlot.paths.linear?.();

type HistoryBucket = NonNullable<HistoryResponse['series']>['buckets'][number];
type IntervalDirection = -1 | 1;

function historyColors(palette: CSSStyleDeclaration): Record<ConditionLevel | 'neutral', string> {
  return {
    good: palette.getPropertyValue('--en-color-condition-good').trim(),
    fair: palette.getPropertyValue('--en-color-warning').trim(),
    poor: palette.getPropertyValue('--en-color-condition-poor').trim(),
    very_poor: palette.getPropertyValue('--en-color-failure').trim(),
    neutral: palette.getPropertyValue('--en-color-chart-axis').trim(),
  };
}

function historyTrendSeries(buckets: readonly HistoryBucket[], means: readonly (number | null)[],
  toX: (ms: number) => number, bands: HistoryProfileBands | null | undefined,
  colors: ReturnType<typeof historyColors>): uPlot.Series[] {
  const runs = historyTrendRuns(means);
  const stops: { start: number; color: string }[] = [];
  for (const { start_ms, value } of buckets) {
    const level = value ? historyProfileBand(value.mean, bands) : null;
    const color = colors[level ?? 'neutral'];
    if (stops.at(-1)?.color !== color) stops.push({ start: toX(start_ms), color });
  }
  let gradient: { left: number; width: number; value: CanvasGradient } | undefined;
  const stroke = (plot: uPlot) => {
    const { left, width } = plot.bbox;
    if (stops.length < 2 || width <= 0) return stops[0]?.color ?? colors.neutral;
    if (gradient?.left === left && gradient.width === width) return gradient.value;
    const value = plot.ctx.createLinearGradient(left, 0, left + width, 0);
    let previous = stops[0].color;
    value.addColorStop(0, previous);
    for (const { start, color } of stops.slice(1)) {
      const offset = Math.max(0, Math.min(1, (plot.valToPos(start, 'x', true) - left) / width));
      value.addColorStop(offset, previous);
      value.addColorStop(offset, color);
      previous = color;
    }
    value.addColorStop(1, previous);
    gradient = { left, width, value };
    return value;
  };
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
    paths: paths(false), stroke,
    width: 2, pxAlign: false, points: { show: false },
  }, {
    paths: paths(true), stroke,
    width: 2, pxAlign: false, dash: [4, 3], points: { show: false },
  }];
}

function HistoryChart({ history, unit, cursor }: { history?: HistoryResponse; unit: string; cursor: HistoryCursor }) {
  const host = useRef<HTMLDivElement>(null);
  const inspected = useRef<{ startMs: number; revision: number }>(undefined);
  const stepInterval = useRef<(direction: IntervalDirection) => boolean>(undefined);
  const held = useRef<{ pointerId: number; timer: number; repeated: boolean }>(undefined);
  const hintId = useId();
  const compact = useInlineDetails();
  const [point, setPoint] = useState<HistoryPoint>();
  const hasSamples = summaryTrendHasSamples(history);
  const value = point?.value;
  const pointIcon = value && value.quality !== 'valid' ? qualityIconName(value.quality, value.reason) : undefined;
  const pointBand = value ? historyProfileBand(value.mean, history?.series?.bands) : null;

  const stopHold = () => window.clearTimeout(held.current?.timer);
  const stopPointerHold = (event: PointerEvent) => {
    if (event.pointerId === held.current?.pointerId) stopHold();
  };
  const startHold = (event: TargetedPointerEvent<HTMLButtonElement>, direction: IntervalDirection) => {
    if (!event.isPrimary || event.button !== 0) return;
    stopHold();
    event.currentTarget.setPointerCapture(event.pointerId);
    const press = { pointerId: event.pointerId, timer: 0, repeated: false };
    held.current = press;
    const repeat = () => {
      press.repeated = true;
      if (stepInterval.current?.(direction)) press.timer = window.setTimeout(repeat, intervalRepeatMs);
    };
    press.timer = window.setTimeout(repeat, intervalHoldDelayMs);
  };
  const clickInterval = (event: TargetedMouseEvent<HTMLButtonElement>, direction: IntervalDirection) => {
    // A held pointer can still emit a click on release. Keyboard clicks have no pointer count.
    if (event.detail === 0 || !held.current?.repeated) stepInterval.current?.(direction);
  };

  useEffect(() => {
    window.addEventListener('blur', stopHold);
    document.addEventListener('visibilitychange', stopHold);
    return () => {
      window.removeEventListener('blur', stopHold);
      document.removeEventListener('visibilitychange', stopHold);
      stopHold();
    };
  }, [compact]);

  useEffect(() => {
    const target = host.current;
    if (!target) return;
    // Canvas cannot consume CSS var() strings; resolve the same generated palette once per chart.
    const palette = getComputedStyle(target);
    const colors = historyColors(palette);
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
    const bucketMs = history?.bucket_duration_ms ?? historyBucketMs;
    const bucketWidth = bucketMs / xUnitsMs;
    const windowStart = newest - bucketMs * fullHistoryBuckets;
    const bucketOffset = fullHistoryBuckets - buckets.length;
    const x = buckets.map(({ start_ms, end_ms }) => toX((start_ms + end_ms) / 2));
    const y = buckets.map((bucket) => bucket.value?.mean ?? null);
    const observed = y.flatMap((value, index) => value === null ? [] : [index + bucketOffset]);
    let activeIndex = -1;
    let peer = false;
    let previousIndex: number | undefined;
    let nextIndex: number | undefined;
    const markerColor = (plot: uPlot) => {
      const bucket = buckets[plot.cursor.idx ?? -1];
      const band = bucket?.value ? historyProfileBand(bucket.value.mean, series?.bands) : null;
      return colors[band ?? 'neutral'];
    };
    const chart = new uPlot({
      width: Math.max(1, target.clientWidth),
      height: historyChartHeight,
      legend: { show: false },
      cursor: {
        show: hasSamples, x: true, y: false, drag: { x: false, y: false },
        bind: { mousemove: () => null, mouseleave: () => null },
        points: { size: 7, stroke: markerColor, fill: markerColor },
        dataIdx: (_plot, seriesIndex, index) => {
          if (seriesIndex === 0) return index;
          if (index !== activeIndex - bucketOffset) return null;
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
      series: historyTrendSeries(buckets, y, toX, series?.bands, colors),
    }, [x, y, y], target);
    const listeners = new AbortController();
    let hovering = false;
    const inspect = (index: number, reposition = false) => {
      const value = buckets[index - bucketOffset]?.value ?? null;
      if (index < 0) {
        activeIndex = -1;
        chart.setCursor({ left: -10, top: -10 });
        setPoint(undefined);
        return;
      }
      if (index === activeIndex && !reposition) return;
      activeIndex = index;
      const startMs = windowStart + index * bucketMs;
      const endMs = startMs + bucketMs;
      const left = chart.valToPos(toX(startMs + bucketMs / 2), 'x');
      const markerX = chart.over.offsetLeft + left;
      chart.setCursor({ left, top: 0 });
      const interval = chartTime
        ? `${chartTime.format(new Date(toX(startMs) * 1_000))}–${chartTime.format(new Date(toX(endMs) * 1_000))}`
        : `${Math.round((newest - endMs) / 60_000)}–${Math.round((newest - startMs) / 60_000)} min before range end`;
      previousIndex = undefined;
      nextIndex = undefined;
      for (const candidate of observed) {
        if (candidate < index) previousIndex = candidate;
        if (candidate > index) {
          nextIndex = candidate;
          break;
        }
      }
      setPoint({
        peer, interval, value, previous: previousIndex, next: nextIndex, x: markerX, right: chart.width - markerX,
        y: value ? chart.over.offsetTop + chart.valToPos(value.mean, 'y') : 0,
      });
    };
    const latest = observed.at(-1) ?? -1;
    const defaultIndex = compact ? latest : -1;
    const follow = (startMs: number | undefined, other: boolean) => {
      peer = other;
      if (other) inspected.current = undefined;
      inspect(startMs === undefined ? -1 : historySlot(startMs, windowStart, bucketMs), true);
    };
    const previous = inspected.current;
    const retained = previous && history && history.revision >= previous.revision
      ? historySlot(previous.startMs, windowStart, bucketMs) : -1;
    const reset = () => {
      inspected.current = undefined;
      if (compact) inspect(defaultIndex);
      else cursor.clear(follow);
    };
    const selectInterval = (index: number) => {
      hovering = false;
      const startMs = windowStart + index * bucketMs;
      inspected.current = { startMs, revision: history?.revision ?? 0 };
      if (compact) inspect(index);
      else cursor.select(follow, startMs);
    };
    const detach = !compact && hasSamples ? cursor.attach(follow) : undefined;
    if (hasSamples && retained >= 0) selectInterval(retained);
    else if (compact || !hasSamples) inspect(defaultIndex);
    stepInterval.current = (direction) => {
      const index = activeIndex < 0 ? latest : direction < 0 ? previousIndex : nextIndex;
      if (index === undefined || index < 0) return false;
      selectInterval(index);
      return (direction < 0 ? previousIndex : nextIndex) !== undefined;
    };
    target.addEventListener('keydown', (event) => {
      if (event.key === 'Escape' && activeIndex >= 0) {
        reset();
        return;
      }
      if (!hasSamples || (event.key !== 'ArrowLeft' && event.key !== 'ArrowRight')) return;
      event.preventDefault();
      stepInterval.current?.(event.key === 'ArrowLeft' ? -1 : 1);
    }, { signal: listeners.signal });
    if (!compact) target.addEventListener('blur', reset, { signal: listeners.signal });
    const pointerIndex = (event: PointerEvent) => {
      const left = event.clientX - chart.over.getBoundingClientRect().left;
      const time = chart.posToVal(left, 'x');
      const index = Math.max(0, Math.min(fullHistoryBuckets - 1,
        Math.floor((time - toX(windowStart)) / bucketWidth)));
      // Make the edges of a partial trace easy to hit while keeping interior gaps inspectable.
      if (compact && index < observed[0] && chart.valToPos(x[observed[0] - bucketOffset], 'x') - left <= 22) return observed[0];
      if (compact && index > latest && left - chart.valToPos(x[latest - bucketOffset], 'x') <= 22) return latest;
      return index;
    };
    chart.over.addEventListener('pointermove', (event) => {
      if (compact || !hasSamples || event.pointerType !== 'mouse') return;
      hovering = true;
      inspected.current = undefined;
      cursor.select(follow, windowStart + pointerIndex(event) * bucketMs);
    }, { signal: listeners.signal });
    chart.over.addEventListener('pointerleave', () => {
      if (hovering) reset();
    }, { signal: listeners.signal });
    chart.over.addEventListener('pointerup', (event) => {
      if (hasSamples && (compact || event.pointerType !== 'mouse')) selectInterval(pointerIndex(event));
    }, { signal: listeners.signal });
    const resize = new ResizeObserver(([entry]) => {
      chart.setSize({ width: Math.max(1, Math.floor(entry.contentRect.width)), height: historyChartHeight });
      if (activeIndex >= 0) queueMicrotask(() => {
        if (!listeners.signal.aborted && activeIndex >= 0) inspect(activeIndex, true);
      });
    });
    resize.observe(target);
    return () => {
      detach?.();
      stepInterval.current = undefined;
      listeners.abort();
      resize.disconnect();
      chart.destroy();
    };
  }, [history, unit, hasSamples, compact, cursor]);

  return <div class="relative">
    <div class="w-full [contain:inline-size] rounded-sm focus-visible:outline-2 focus-visible:outline-primary" ref={host}
      style={{ height: `${historyChartHeight}px` }}
      role={hasSamples ? 'group' : 'img'} aria-label="24-hour trend chart"
      tabIndex={hasSamples ? 0 : undefined} aria-describedby={hasSamples ? hintId : undefined} />
    {hasSamples && <span id={hintId} class="sr-only">Use the left and right arrow keys to inspect intervals.</span>}
    <div class={compact ? 'min-h-40' : undefined}>
      {point?.peer ? <span aria-hidden="true"
        class="pointer-events-none absolute rounded-md bg-base-100 px-2 py-1 text-xs tabular-nums"
        style={{ left: `${point.x}px`, top: `${point.y}px`,
          transform: `translate(${point.right < 132 ? 'calc(-100% - 8px)' : '8px'}, -50%)` }}>
        {value ? `${historyNumber.format(value.mean)} ${unitLabel(unit)}` : '—'}
      </span> : point && <div class={compact ? 'min-h-40 rounded-md bg-base-100 px-3 pb-2'
        : `d-tooltip d-tooltip-open pointer-events-none absolute z-10 [--tt-bg:var(--color-base-100)]
          ${point.y < historyChartHeight / 2 ? 'd-tooltip-bottom' : 'd-tooltip-top'}`}
        style={compact ? undefined : { left: `${point.x}px`, top: `${point.y}px` }}>
        {compact && <div class="-mx-2 grid grid-cols-[44px_minmax(0,1fr)_44px] items-center gap-1 text-center"
          role="group" aria-label="Recorded intervals" onPointerUp={stopPointerHold} onPointerCancel={stopPointerHold}
          onLostPointerCapture={stopPointerHold}>
          <button type="button" class="d-btn d-btn-square d-btn-ghost size-11 touch-manipulation select-none"
            aria-label="Previous recorded interval" disabled={point.previous === undefined}
            onPointerDown={(event) => startHold(event, -1)} onClick={(event) => clickInterval(event, -1)}
            onContextMenu={(event) => event.preventDefault()}>
            <span class="size-2 rotate-45 border-b-2 border-l-2" aria-hidden="true" />
          </button>
          <p aria-live="polite" class="text-xs tabular-nums">{point.interval}</p>
          <button type="button" class="d-btn d-btn-square d-btn-ghost size-11 touch-manipulation select-none"
            aria-label="Next recorded interval" disabled={point.next === undefined}
            onPointerDown={(event) => startHold(event, 1)} onClick={(event) => clickInterval(event, 1)}
            onContextMenu={(event) => event.preventDefault()}>
            <span class="size-2 rotate-45 border-t-2 border-r-2" aria-hidden="true" />
          </button>
        </div>}
        <div role={compact ? 'status' : 'tooltip'} aria-live="polite"
          class={compact ? 'text-xs tabular-nums' : 'd-tooltip-content max-w-48 border border-base-content/30 px-3 py-2 text-left text-xs text-base-content tabular-nums shadow-lg shadow-black/40'}
          style={compact ? undefined : { transform: `translateX(clamp(${8 - point.x}px, -50%, calc(${point.right - 8}px - 100%)))` }}>
          {!compact && <p class="mb-1 text-base-content/70">{point.interval}</p>}
          {value ? <>
            <p class="text-sm font-medium">Mean {historyNumber.format(value.mean)} {unitLabel(unit)}</p>
            <p class="text-base-content/70">{historyNumber.format(value.min)}–{historyNumber.format(value.max)} {unitLabel(unit)} · {value.count} {value.count === 1 ? 'sample' : 'samples'}</p>
            {pointBand && <p>Current profile band · <span data-condition={pointBand}>{conditionLevelLabel(pointBand)}</span></p>}
            {pointIcon && <p class="flex items-center gap-1 text-warning">
              <Icon name={pointIcon} class="size-4" />{metricStatusLabel(value.quality, value.reason)}
            </p>}
            {value.source_changed && <p class="text-base-content/70">Source changed</p>}
          </> : <p class="text-sm text-base-content/70">No usable samples</p>}
        </div>
      </div>}
    </div>
  </div>;
}

export function HistoryChartFrame({ metricId, unit, cursor, onCatalog }: FrameProps) {
  const [history, setHistory] = useState<HistoryResponse>();
  const [readFailed, setReadFailed] = useState(false);
  const poll = useRef<ReturnType<typeof startVisiblePoll>>(undefined);

  useEffect(() => {
    let etag: string | undefined;
    let due = 0;
    poll.current = startVisiblePoll(async (signal) => {
      const remaining = due - performance.now();
      if (remaining > 0) return remaining;
      try {
        const update = await fetchHistory(metricId, undefined, etag, signal);
        if (signal.aborted) return;
        etag = update.etag;
        if (update.value) {
          setHistory(update.value);
          onCatalog(update.value);
        }
        setReadFailed(false);
        due = performance.now() + historyBucketMs;
      } catch {
        if (signal.aborted) return;
        setReadFailed(true);
      }
      return historyBucketMs;
    }, { abortWhenHidden: true });
    return poll.current.stop;
  }, [metricId, onCatalog]);

  const hasSamples = summaryTrendHasSamples(history);
  const message = readFailed ? 'Could not refresh this history series.'
    : hasSamples ? undefined : !history ? `Loading ${metricLabel(metricId)} trend…`
      : 'Waiting for the first history sample.';

  return <div class="relative mt-[18px]">
    <HistoryChart history={history} unit={unit} cursor={cursor} />
    {message && <div class={`pointer-events-none absolute inset-x-0 top-0 flex justify-center px-3 ${hasSamples ? 'items-start pt-3' : 'items-center'}`}
      style={{ height: `${historyChartHeight}px` }}>
      <div class="grid justify-items-center gap-2 rounded-lg bg-base-200 px-3 py-2 text-center">
        <p role="status" class={`text-sm ${readFailed ? 'text-warning' : 'text-base-content/70'}`}>{message}</p>
        {readFailed && <button type="button" class="d-btn d-btn-sm d-btn-soft pointer-events-auto" onClick={() => poll.current?.refresh()}>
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
      series: historyTrendSeries(buckets, means, (ms) => ms / 1_000, history?.series?.bands, historyColors(palette)),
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
