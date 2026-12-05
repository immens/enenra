export const historyBucketMs = 300_000;
export const fullHistoryBuckets = 288;

/** Use the complete window in the plot's x units regardless of retained sample count. */
export function historyTimeRange(end: number, bucketWidth: number, bucketCount: number): [number, number] {
  return [end - bucketWidth * bucketCount, end];
}

export function historyValueRange(min: number, max: number): [number, number] {
  const padding = (max - min) * 0.1 || Math.max(Math.abs(min) * 0.0005, 0.1);
  return [min - padding, max + padding];
}
