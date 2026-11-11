import { useEffect, useMemo, useRef, useState } from 'preact/hooks';
import { fetchHistory } from './api';
import { Icon } from './Icon';
import { SummarySparkline } from './HistoryChart';
import { conditionLevelLabel, driverStateLabel, metricIconName, metricLabel, metricStatusLabel,
  qualityIconName, unitLabel } from './presentation';
import { summaryFirstPointIds, summaryTrendBuckets, summaryTrendHasSamples,
  summaryTrendMetrics, summaryTrendRefreshMs } from './summaryTrends';
import { hasCurrentReading } from './historyMetricChoices';
import type { ConditionLevel, HistoryResponse, StationMetric, StationResponse, SummaryKey } from './types';

const conditionClasses: Record<ConditionLevel, string> = {
  good: 'd-badge d-badge-soft d-badge-success',
  fair: 'd-badge d-badge-soft d-badge-warning',
  poor: 'd-badge d-badge-soft d-badge-warning',
  very_poor: 'd-badge d-badge-soft d-badge-error',
};

const groups: { title: string; keys: SummaryKey[] }[] = [
  { title: 'Carbon dioxide', keys: ['co2'] },
  { title: 'Particles', keys: ['pm2_5', 'pm10'] },
  { title: 'Gases', keys: ['voc', 'nox', 'formaldehyde'] },
  { title: 'Comfort', keys: ['temperature', 'relative_humidity'] },
];

function readingValue(metric?: StationMetric): string {
  if (!metric || (metric.quality !== 'valid' && metric.quality !== 'degraded') || metric.value === null) return '—';
  if (typeof metric.value !== 'number') return metric.value;
  return metric.value.toFixed(metric.id === 'temperature' || metric.id === 'relative_humidity' || metric.value < 100 ? 1 : 0);
}

export function StatusSummary({ station, catalog }: { station: StationResponse; catalog?: HistoryResponse }) {
  const [trends, setTrends] = useState<Record<string, HistoryResponse>>({});
  const [failed, setFailed] = useState<string[]>([]);
  const cache = useRef(new Map<string, { etag?: string; refreshAt: number }>());
  const trendKey = summaryTrendMetrics(station.summary, catalog).join(',');
  const trendIds = useMemo(() => trendKey ? trendKey.split(',') : [], [trendKey]);
  const readyKey = trendIds.filter((id) => station.metrics.some((metric) =>
    metric.id === id && hasCurrentReading(metric))).join(',');

  useEffect(() => {
    let stopped = false;
    let timer = 0;
    let controller: AbortController | undefined;
    const firstPoints = new Set(summaryFirstPointIds(trends, readyKey ? readyKey.split(',') : []));
    for (const id of cache.current.keys()) if (!trendIds.includes(id)) cache.current.delete(id);
    setTrends((previous) => Object.fromEntries(Object.entries(previous).filter(([id]) => trendIds.includes(id))));
    setFailed((previous) => previous.filter((id) => trendIds.includes(id)));
    const poll = async () => {
      if (stopped || document.hidden) return;
      controller?.abort();
      const run = new AbortController();
      controller = run;
      for (const id of trendIds) {
        if (run.signal.aborted || stopped) return;
        const previous = cache.current.get(id);
        if (previous && previous.refreshAt > performance.now() && !firstPoints.has(id)) continue;
        try {
          const update = await fetchHistory(id, summaryTrendBuckets, previous?.etag, run.signal);
          if (run.signal.aborted || stopped) return;
          if (update.value) setTrends((previous) => ({ ...previous, [id]: update.value! }));
          cache.current.set(id, { etag: update.etag, refreshAt: performance.now() + summaryTrendRefreshMs });
          setFailed((previous) => previous.filter((value) => value !== id));
        } catch {
          if (run.signal.aborted || stopped) return;
          cache.current.set(id, { etag: previous?.etag, refreshAt: performance.now() + summaryTrendRefreshMs });
          setFailed((previous) => [...new Set([...previous, id])]);
        }
        firstPoints.delete(id);
      }
      if (!stopped && !run.signal.aborted && trendIds.length > 0) {
        const next = Math.min(...trendIds.map((id) => cache.current.get(id)!.refreshAt));
        timer = window.setTimeout(poll, Math.max(1, next - performance.now()));
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      controller?.abort();
      if (!document.hidden) void poll();
    };
    document.addEventListener('visibilitychange', visibility);
    void poll();
    return () => {
      stopped = true;
      controller?.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    };
  }, [trendIds, readyKey]);

  const faults = station.devices.filter((device) => device.state === 'failed' || device.state === 'unavailable' ||
    device.state === 'degraded' || device.device_status.fault_mask !== 0);
  const visibleGroups = groups.filter((group) => group.keys.some((key) => station.summary?.[key]));

  return <>
    {faults.length > 0 && <div class="d-alert d-alert-soft d-alert-error mb-4" role="alert">
      <Icon name="device.fault" />
      <span>Hardware needs attention: {faults.map((device) => `${device.model} — ${
        device.device_status.fault_mask ? 'Hardware fault' : driverStateLabel(device.state)}`).join('; ')}.
        {' '}See Diagnostics.</span>
    </div>}
    <section aria-label="Current measurements">
      <div class="mb-3 flex flex-wrap items-baseline justify-between gap-2">
        <h2>Indoors</h2><span class="text-xs text-base-content/60">Trends · last 3 hours · 5-minute means</span>
      </div>
      <div class="grid grid-cols-1 gap-4 md:grid-cols-2">
        {visibleGroups.map((group) => {
          const keys = group.keys.filter((key) => station.summary?.[key]);
          return <article class="d-card d-card-border min-w-0 bg-base-200" key={group.title}>
          <div class="d-card-body gap-4 p-5 max-sm:p-4">
            <h3 class="d-card-title text-base text-base-content/70">{group.title}</h3>
            <div class={keys.length === 1 ? 'grid grid-cols-1' : keys.length === 3
              ? 'grid grid-cols-2 gap-x-5 max-sm:gap-x-3 lg:grid-cols-3'
              : 'grid grid-cols-2 gap-x-5 max-sm:gap-x-3'}>
              {keys.map((key, index) => {
                const choice = station.summary?.[key];
                if (!choice) return null;
                const metric = station.metrics.find((value) => value.id === choice.metric);
                const assessment = metric?.assessment;
                const assessed = assessment?.available && metric && (metric.quality === 'valid' || metric.quality === 'degraded');
                const quality = metric?.quality ?? 'unavailable';
                const qualityIcon = qualityIconName(quality, metric?.reason ?? 'input_unavailable');
                const icon = metricIconName(choice.metric);
                const trend = trends[choice.metric];
                const hasPoints = summaryTrendHasSamples(trend);
                const limited = trend?.series?.buckets.some((bucket) => bucket.value && bucket.value.quality !== 'valid');
                return <section key={key} class={index === 2
                  ? 'row-span-5 grid min-w-0 grid-cols-1 grid-rows-subgrid mt-6 lg:mt-0'
                  : 'row-span-5 grid min-w-0 grid-cols-1 grid-rows-subgrid'} aria-label={metricLabel(choice.metric)}>
                  <div class="flex flex-wrap items-center gap-x-2 gap-y-1 text-sm">
                    {icon && <Icon name={icon} class="size-4" />}<h4>{metricLabel(choice.metric)}</h4>
                  </div>
                  <div class="mt-2 flex min-h-8 flex-wrap gap-1.5">
                    {assessed && assessment.level && <span class={`${conditionClasses[assessment.level]} d-badge-sm`}
                      title="Room-condition profile assessment, including its window and transition delay">{conditionLevelLabel(assessment.level)}</span>}
                    {choice.proxy && <span class="d-badge d-badge-soft d-badge-info d-badge-sm">Proxy</span>}
                  </div>
                  <div class="mt-1 flex flex-wrap items-baseline gap-x-2 tabular-nums">
                    <strong class="text-4xl font-semibold tracking-tight leading-tight">{readingValue(metric)}</strong>
                    {metric && <span class="text-sm text-base-content/60">{unitLabel(metric.unit)}</span>}
                  </div>
                  <div class="mt-2 min-h-10 text-xs text-base-content/60">
                    {quality !== 'valid' && <p class="inline-flex items-start gap-1 text-warning">
                      {qualityIcon && <Icon name={qualityIcon} class="size-4" />}
                      {metricStatusLabel(quality, metric?.reason ?? 'input_unavailable')}
                    </p>}
                    {assessment?.reason === 'warming_window' && metric?.reason !== 'warming_window' &&
                      <p>Assessment warming up</p>}
                    <p>{metric?.age_ms == null ? 'No current reading' : `${Math.round(metric.age_ms / 1000)} s ago`}</p>
                  </div>
                  {trendIds.includes(choice.metric) && <div class="mt-2 min-h-[92px]">
                    {trend && hasPoints ? <SummarySparkline history={trend} metricId={choice.metric} />
                      : <p class="flex h-[72px] items-center text-xs text-base-content/60">{failed.includes(choice.metric)
                        ? 'Trend temporarily unavailable' : trend ? 'Waiting for history samples' : 'Loading trend…'}</p>}
                    {failed.includes(choice.metric) && hasPoints
                      ? <p class="text-xs text-warning">Trend refresh failed · showing previous data</p>
                      : limited && <p class="text-xs text-warning">Includes limited-quality samples</p>}
                  </div>}
                </section>;
              })}
            </div>
          </div>
        </article>; })}
      </div>
      {visibleGroups.length === 0 && <p class="d-card d-card-border bg-base-200 p-5 text-base-content/60">Waiting for sensor data…</p>}
    </section>
  </>;
}
