/** Bound a bucket plot in its existing x units, without uPlot's epoch-relative single-point padding. */
export function historyTimeRange(times: readonly number[], bucketWidth: number): [number | null, number | null] {
  if (times.length === 0) return [null, null];
  const padding = bucketWidth / 2;
  return [times[0] - padding, times[times.length - 1] + padding];
}
