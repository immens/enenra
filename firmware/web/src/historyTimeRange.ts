export const historyBucketMs = 300_000;
export const fullHistoryBuckets = 288;

// Each plot can have a different last bucket while the station streams the open rows.
export function historySlot(startMs: number, windowStart: number, bucketMs: number) {
  const index = (startMs - windowStart) / bucketMs;
  return Number.isInteger(index) && index >= 0 && index < fullHistoryBuckets ? index : -1;
}

type Inspect = (startMs: number | undefined, peer: boolean) => void;

export class HistoryCursor {
  private readonly plots = new Set<Inspect>();
  private owner?: Inspect;
  private startMs?: number;

  attach(plot: Inspect) {
    this.plots.add(plot);
    plot(this.startMs, this.owner !== plot);
    return () => {
      this.plots.delete(plot);
      this.clear(plot);
    };
  }

  select(plot: Inspect, startMs: number) {
    if (this.owner === plot && this.startMs === startMs) return;
    this.owner = plot;
    this.startMs = startMs;
    for (const inspect of this.plots) inspect(startMs, inspect !== plot);
  }

  clear(plot: Inspect) {
    if (this.owner !== plot) return;
    this.owner = undefined;
    this.startMs = undefined;
    for (const inspect of this.plots) inspect(undefined, false);
  }
}

/** Use the complete window in the plot's x units regardless of retained sample count. */
export function historyTimeRange(end: number, bucketWidth: number, bucketCount: number): [number, number] {
  return [end - bucketWidth * bucketCount, end];
}

export function historyValueRange(min: number, max: number): [number, number] {
  const padding = (max - min) * 0.1 || Math.max(Math.abs(min) * 0.0005, 0.1);
  return [min - padding, max + padding];
}
