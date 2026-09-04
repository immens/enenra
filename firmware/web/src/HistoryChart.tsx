import { useEffect, useRef } from 'preact/hooks';
import uPlot from 'uplot';
import 'uplot/dist/uPlot.min.css';

import { unitLabel } from './presentation';
import type { HistoryResponse } from './types';

interface Props {
  history: HistoryResponse;
  metricIndex: number;
}

export function HistoryChart({ history, metricIndex }: Props) {
  const host = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (!host.current || history.buckets.length === 0) return;
    // Canvas cannot consume CSS var() strings; resolve the same generated palette once per chart.
    const palette = getComputedStyle(host.current);
    const axisColor = palette.getPropertyValue('--en-color-chart-axis').trim();
    const gridColor = palette.getPropertyValue('--en-color-chart-grid').trim();
    const seriesColor = palette.getPropertyValue('--en-color-accent').trim();
    const newest = history.buckets.at(-1)?.end_ms ?? 0;
    const wallTime = history.wall_time;
    let wallTimeFormatter: Intl.DateTimeFormat | undefined;
    if (wallTime) {
      try {
        wallTimeFormatter = new Intl.DateTimeFormat(undefined, {
          hour: '2-digit', minute: '2-digit', timeZone: wallTime.time_zone,
        });
      } catch {
        wallTimeFormatter = undefined;
      }
    }
    const showWallTime = wallTime !== null && wallTimeFormatter !== undefined;
    const x = history.buckets.map((bucket) => showWallTime
      ? wallTime.utc_unix_seconds + ((bucket.start_ms - wallTime.captured_ms) / 1_000)
      : (bucket.start_ms - newest) / 3_600_000);
    const y = history.buckets.map((bucket) => bucket.values[metricIndex]?.mean ?? null);
    const chart = new uPlot({
      width: Math.max(280, host.current.clientWidth),
      height: 220,
      legend: { show: false },
      cursor: { drag: { x: false, y: false } },
      scales: { x: { time: false } },
      axes: [
        {
          label: showWallTime ? wallTime.time_zone : 'hours',
          stroke: axisColor, grid: { stroke: gridColor },
          ...(wallTimeFormatter ? {
            values: (_plot: uPlot, ticks: number[]) => ticks.map((value) =>
              wallTimeFormatter.format(new Date(value * 1_000))),
          } : {}),
        },
        {
          label: unitLabel(history.metrics[metricIndex]?.unit ?? 'none'),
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
  }, [history, metricIndex]);

  return <div class="chart" ref={host} aria-label="24-hour trend chart" />;
}
