import { useEffect, useId, useMemo, useRef, useState } from 'preact/hooks';
import type { IconName } from 'enenra-icons';
import { fetchHistory } from './api';
import { startVisiblePoll } from './visiblePoll';
import { Icon } from './Icon';
import { SummarySparkline } from './HistoryChart';
import { conditionLevelLabel, driverStateLabel, metricLabel, metricStatusLabel,
  qualityIconName, unitLabel, metricGroupLabels } from './presentation';
import { summaryFirstPointIds, summaryTrendBuckets, summaryTrendHasSamples,
  summaryTrendMetrics, summaryTrendRefreshMs } from './summaryTrends';
import { hasCurrentReading } from './historyMetricChoices';
import type { ConditionLevel, HistoryResponse, MetricGroup, StationMetric, StationResponse } from './types';

const groupIcons: Partial<Record<MetricGroup, IconName>> = {
  gases: 'metric.voc',
  particles: 'metric.particulate',
  microclimate: 'metric.temperature',
};

const conditionClasses: Record<ConditionLevel, string> = {
  good: 'd-badge d-badge-soft d-badge-success',
  fair: 'd-badge d-badge-soft d-badge-warning',
  poor: 'd-badge d-badge-soft d-badge-warning',
  very_poor: 'd-badge d-badge-soft d-badge-error',
};

function ReadingQualityHint({ icon, label, text }: {
  icon: NonNullable<ReturnType<typeof qualityIconName>>; label: string; text: string;
}) {
  const [alignment, setAlignment] = useState<'d-tooltip-start' | 'd-tooltip-center' | 'd-tooltip-end'>();
  const anchor = useRef<HTMLSpanElement>(null);
  const hintId = useId();
  useEffect(() => {
    if (!alignment) return;
    const dismissOutside = (event: PointerEvent) => {
      if (event.target instanceof Node && !anchor.current?.contains(event.target)) {
        setAlignment(undefined);
      }
    };
    document.addEventListener('pointerdown', dismissOutside, true);
    return () => document.removeEventListener('pointerdown', dismissOutside, true);
  }, [alignment]);

  const show = (anchor: HTMLElement) => {
    const { left, width } = anchor.getBoundingClientRect();
    const center = left + width / 2;
    setAlignment(center < 96 ? 'd-tooltip-start'
      : center > document.documentElement.clientWidth - 96 ? 'd-tooltip-end' : 'd-tooltip-center');
  };
  const hide = () => setAlignment(undefined);
  return <span ref={anchor} class={`d-tooltip d-tooltip-top inline-flex shrink-0 [--tt-bg:var(--color-base-100)]
    ${alignment ? `d-tooltip-open z-20 ${alignment}` : ''}`}
    onPointerEnter={(event) => { if (event.pointerType === 'mouse') show(event.currentTarget); }}
    onPointerLeave={(event) => { if (event.pointerType === 'mouse') hide(); }}>
    <button class="relative inline-flex size-5 items-center justify-center rounded-sm text-warning
      after:absolute after:-inset-1.5 focus-visible:outline-2 focus-visible:outline-primary max-sm:size-4 max-[360px]:size-3.5"
      type="button" aria-label={`${label} reading status`} aria-describedby={hintId}
      onFocus={(event) => show(event.currentTarget)} onBlur={hide} onClick={(event) => show(event.currentTarget)}
      onKeyDown={(event) => { if (event.key === 'Escape') hide(); }}>
      <Icon name={icon} class="size-4 max-sm:size-3.5" />
    </button>
    <span id={hintId} role="tooltip" class={alignment
      ? 'd-tooltip-content max-w-44 border border-base-content/30 text-base-content shadow-lg shadow-black/40'
      : 'sr-only'}>{text}</span>
  </span>;
}

function readingValue(metric?: StationMetric): string {
  if (!metric || (metric.quality !== 'valid' && metric.quality !== 'degraded') || metric.value === null) return '—';
  if (typeof metric.value !== 'number') return metric.value;
  return metric.value.toFixed(metric.id === 'temperature' || metric.id === 'relative_humidity' || metric.value < 100 ? 1 : 0);
}

export function StatusSummary({ station, catalog, lastReceived, onOpenSensorDiagnostics }: {
  station: StationResponse; catalog?: HistoryResponse; lastReceived: boolean;
  onOpenSensorDiagnostics: () => void;
}) {
  const [trends, setTrends] = useState<Record<string, HistoryResponse>>({});
  const [failed, setFailed] = useState<string[]>([]);
  const cache = useRef(new Map<string, { etag?: string; refreshAt: number }>());
  const choices = station.summary ?? [];
  const trendKey = summaryTrendMetrics(choices, catalog).join(',');
  const trendIds = useMemo(() => trendKey ? trendKey.split(',') : [], [trendKey]);
  const readyKey = trendIds.filter((id) => station.metrics.some((metric) =>
    metric.id === id && hasCurrentReading(metric))).join(',');

  useEffect(() => {
    const firstPoints = new Set(summaryFirstPointIds(trends, readyKey ? readyKey.split(',') : []));
    for (const id of cache.current.keys()) if (!trendIds.includes(id)) cache.current.delete(id);
    setTrends((previous) => Object.fromEntries(Object.entries(previous).filter(([id]) => trendIds.includes(id))));
    setFailed((previous) => previous.filter((id) => trendIds.includes(id)));
    return startVisiblePoll(async (signal) => {
      for (const id of trendIds) {
        if (signal.aborted) return;
        const previous = cache.current.get(id);
        if (previous && previous.refreshAt > performance.now() && !firstPoints.has(id)) continue;
        try {
          const update = await fetchHistory(id, summaryTrendBuckets, previous?.etag, signal);
          if (signal.aborted) return;
          if (update.value) setTrends((previous) => ({ ...previous, [id]: update.value! }));
          cache.current.set(id, { etag: update.etag, refreshAt: performance.now() + summaryTrendRefreshMs });
          setFailed((previous) => previous.filter((value) => value !== id));
        } catch {
          if (signal.aborted) return;
          cache.current.set(id, { etag: previous?.etag, refreshAt: performance.now() + summaryTrendRefreshMs });
          setFailed((previous) => [...new Set([...previous, id])]);
        }
        firstPoints.delete(id);
      }
      if (trendIds.length > 0) {
        const next = Math.min(...trendIds.map((id) => cache.current.get(id)!.refreshAt));
        return Math.max(1, next - performance.now());
      }
    }, {
      abortWhenHidden: true,
      onVisible: () => { for (const entry of cache.current.values()) entry.refreshAt = 0; },
    }).stop;
  }, [trendIds, readyKey]);

  const faults = station.faults;
  const dominantFactor = !lastReceived && station.attention?.overall.available ? station.attention.factor : 'none';
  const visibleGroups = (Object.keys(metricGroupLabels) as MetricGroup[]).flatMap((group) => {
    const readings = choices.filter((choice) => choice.group === group);
    return readings.length ? [{ group, readings }] : [];
  });
  const measurementsHeading = lastReceived ? 'Last received measurements' : 'Indoors';

  return <>
    {faults.length > 0 && <div class="d-alert d-alert-soft d-alert-error mb-4" role="alert">
      <Icon name="device.fault" />
      <span>{lastReceived ? 'Hardware faults in the last update: ' : 'Hardware needs attention: '}{faults.map((device) => `${device.model} — ${
        device.hardware_fault ? 'Hardware fault' : driverStateLabel(device.state)}`).join('; ')}.</span>
      <button class="d-btn d-btn-soft" type="button" onClick={onOpenSensorDiagnostics}>Sensor diagnostics</button>
    </div>}
    <section aria-labelledby="status-measurements-title">
      <div class="mb-3 flex flex-wrap items-baseline justify-between gap-2">
        <h2 id="status-measurements-title">{measurementsHeading}</h2><span class="text-xs text-base-content/60">Trends · last 3 hours · 5-minute means</span>
      </div>
      <div class="grid grid-cols-1 items-start gap-4 md:grid-cols-2">
        {visibleGroups.map(({ group, readings }) => {
          const icon = groupIcons[group];
          const adaptiveGases = group === 'gases' && readings.length > 2;
          const columns = readings.length === 1 ? 'grid-cols-1'
            : readings.length === 2 ? 'grid-cols-2'
            : readings.length === 3 ? 'grid-cols-2 @min-[27rem]:grid-cols-3'
            : adaptiveGases ? 'grid-cols-2 @min-[40rem]:grid-cols-4' : 'grid-cols-2 lg:grid-cols-4';
          return <article class={adaptiveGases
            ? 'd-card d-card-border min-w-0 bg-base-200 md:col-span-2'
            : 'd-card d-card-border min-w-0 bg-base-200'} key={group}>
          <div class="d-card-body @container gap-4 px-3 py-5 max-sm:py-4 min-[361px]:max-sm:px-4 sm:px-5">
            <h3 class="d-card-title text-base text-base-content/70">
              {icon && <Icon name={icon} class="size-4" />}
              {metricGroupLabels[group]}
            </h3>
            <div class={`grid gap-x-2 gap-y-2 min-[361px]:gap-x-3 sm:gap-x-5 ${columns}
              ${adaptiveGases ? '@max-[27rem]:grid-cols-1 @max-[27rem]:gap-y-0' : ''}`}>
              {readings.map((choice) => {
                const metric = station.metrics.find((value) => value.id === choice.metric);
                const assessment = metric?.assessment;
                const assessed = assessment?.available && metric && (metric.quality === 'valid' || metric.quality === 'degraded');
                const emphasis = assessed && dominantFactor !== 'none' && assessment.factor === dominantFactor
                  ? 'text-warning' : '';
                const quality = metric?.quality ?? 'unavailable';
                const reason = metric?.reason ?? 'input_unavailable';
                const assessmentWarming = assessment?.reason === 'warming_window' && reason !== 'warming_window';
                const qualityIcon = qualityIconName(quality, reason) ?? (assessmentWarming ? 'quality.warming' : undefined);
                const hint = [
                  quality === 'valid' ? undefined : metricStatusLabel(quality, reason),
                  assessmentWarming ? 'Assessment warming up' : undefined,
                ].filter(Boolean).join(' · ');
                const label = metricLabel(choice.metric);
                const unit = metric?.unit ?? catalog?.metrics.find((entry) => entry.id === choice.metric)?.unit;
                const trend = trends[choice.metric];
                const hasPoints = summaryTrendHasSamples(trend);
                const trendFailed = failed.includes(choice.metric);
                return <section key={choice.metric} aria-label={label} class={`row-span-3 grid min-w-0 grid-rows-subgrid
                  ${adaptiveGases ? `@max-[27rem]:row-auto @max-[27rem]:grid-cols-[minmax(0,1.18fr)_minmax(0,1fr)] @max-[27rem]:grid-rows-[auto_auto]
                    @max-[27rem]:gap-x-3.5 @max-[27rem]:gap-y-1 @max-[27rem]:border-t @max-[27rem]:border-base-content/10
                    @max-[27rem]:py-3 @max-[27rem]:first:border-t-0 @max-[27rem]:first:pt-0 @max-[27rem]:last:pb-0` : ''}`}>
                  <div class={`flex min-h-6 flex-wrap items-center gap-1 self-start text-sm max-sm:text-xs max-[360px]:gap-x-0.5
                    ${adaptiveGases ? '@max-[27rem]:col-start-1 @max-[27rem]:min-h-0' : ''}`}>
                    <h4 class={`max-[360px]:text-[0.6875rem] ${emphasis}`}>{label}</h4>
                    {qualityIcon && hint && <ReadingQualityHint icon={qualityIcon} label={label} text={hint} />}
                    {assessed && assessment.level && <span class={`${conditionClasses[assessment.level]} d-badge-sm
                      ms-auto max-sm:h-4 max-sm:px-1 max-[360px]:border-0 max-[360px]:px-0.5`}
                      title="Room-condition profile assessment, including its window and transition delay">{conditionLevelLabel(assessment.level)}</span>}
                    {choice.proxy && <span class="d-badge d-badge-soft d-badge-info d-badge-sm max-sm:h-4 max-sm:px-1">Proxy</span>}
                  </div>
                  <div class={`flex flex-wrap items-baseline gap-x-2 gap-y-0.5 self-start tabular-nums
                    max-sm:grid max-sm:grid-cols-[minmax(0,1fr)_auto] max-sm:gap-x-1
                    ${adaptiveGases ? '@max-[27rem]:col-start-1' : ''}`}>
                    <strong class={`text-4xl font-semibold tracking-tight leading-tight max-sm:col-span-2 ${emphasis}
                      ${adaptiveGases ? '@max-[27rem]:text-3xl' : ''}`}>{readingValue(metric)}</strong>
                    <span class="text-sm text-base-content/70 max-sm:text-xs">{unit ? unitLabel(unit) : ''}</span>
                    {metric?.age_ms != null && <span class="ms-auto text-right text-xs text-base-content/70 max-sm:max-w-[9ch]">
                      {`${Math.round(metric.age_ms / 1000)} s ${lastReceived ? 'old at receipt' : 'ago'}`}
                    </span>}
                  </div>
                  {trendIds.includes(choice.metric) && <div class={`relative h-[72px]
                    ${adaptiveGases ? '@max-[27rem]:col-start-2 @max-[27rem]:row-[1/span_2] @max-[27rem]:self-center' : ''}`}>
                    <SummarySparkline history={trend} metricId={choice.metric} />
                    {!hasPoints && <p class="pointer-events-none absolute inset-0 grid place-items-center text-center text-xs text-base-content/70">{trendFailed
                      ? 'Trend temporarily unavailable' : trend ? 'Waiting for history samples' : 'Loading trend…'}</p>}
                    {trendFailed && hasPoints &&
                      <p class="pointer-events-none absolute top-0 right-0 bg-base-200 px-1 text-xs text-warning"
                        aria-label="Trend refresh failed · showing previous data">Previous trend</p>}
                  </div>}
                </section>;
              })}
            </div>
          </div>
        </article>; })}
      </div>
      {visibleGroups.length === 0 && <p class="d-card d-card-border bg-base-200 p-5 text-base-content/60">
        No summary readings available.
      </p>}
    </section>
  </>;
}
