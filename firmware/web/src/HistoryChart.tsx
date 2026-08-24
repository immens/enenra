import { useEffect, useRef } from 'preact/hooks';
import uPlot from 'uplot';
import 'uplot/dist/uPlot.min.css';

import type { HistoryResponse } from './types';

interface Props {
  history: HistoryResponse;
  metricIndex: number;
}

export function HistoryChart({ history, metricIndex }: Props) {
  const host = useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (!host.current || history.buckets.length === 0) return;
    const newest = history.buckets.at(-1)?.end_ms ?? 0;
    const x = history.buckets.map((bucket) => (bucket.start_ms - newest) / 3_600_000);
    const y = history.buckets.map((bucket) => bucket.values[metricIndex]?.mean ?? null);
    const chart = new uPlot({
      width: Math.max(280, host.current.clientWidth),
      height: 220,
      legend: { show: false },
      cursor: { drag: { x: false, y: false } },
      scales: { x: { time: false } },
      axes: [
        { label: 'hours', stroke: '#7f9ca2', grid: { stroke: '#17333a' } },
        { label: history.metrics[metricIndex]?.unit, stroke: '#7f9ca2', grid: { stroke: '#17333a' } },
      ],
      series: [{}, { stroke: '#51dbc8', width: 2, spanGaps: false }],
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
