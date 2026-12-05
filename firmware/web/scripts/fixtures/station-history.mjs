// Deterministic station and history responses for Web tests. No captured station data.
const bucketCount = 288;
const bucketMs = 300_000;
const lastBucketEnd = bucketCount * bucketMs;
export const historyFixtureSourceChange = 280;

const metrics = [
  { id: 'carbon_dioxide', unit: 'ppm', group: 'gases' },
  { id: 'voc_index', unit: 'index_points', group: 'gases' },
  { id: 'atmospheric_pressure', unit: 'hPa', group: 'microclimate' },
];

function aggregate(metric, index) {
  if ((index >= 58 && index <= 63) || (index >= 267 && index <= 271)) return null;
  const limited = metric.id !== 'atmospheric_pressure' &&
    ((index >= 106 && index <= 121) || (index >= 246 && index <= 260));
  const wave = Math.abs(index % 18 - 9);
  const mean = metric.id === 'carbon_dioxide' ? (limited ? 350 : 609) + 3 * wave
    : metric.id === 'voc_index' ? 87 + 2 * wave : 1001.8;
  const spread = metric.id === 'atmospheric_pressure' ? 0.02 : 2;
  return {
    mean, min: mean - spread, max: mean + spread, count: 15,
    quality: limited ? 'degraded' : 'valid',
    reason: limited ? 'accuracy_not_guaranteed' : 'none',
    source_changed: metric.id === 'carbon_dioxide' && index === historyFixtureSourceChange,
  };
}

export function historyResponseFixture(metricId, count = bucketCount) {
  const metric = metrics.find(({ id }) => id === metricId);
  const first = bucketCount - count;
  return {
    revision: 1,
    bucket_duration_ms: bucketMs,
    oldest_start_ms: first * bucketMs,
    bucket_count: count,
    wall_time: { captured_ms: lastBucketEnd, utc_unix_seconds: 1796395200, time_zone: 'Europe/Moscow', source: 'sntp' },
    series: metric ? {
      metric: { id: metric.id, unit: metric.unit },
      buckets: Array.from({ length: count }, (_, offset) => {
        const index = first + offset;
        return { start_ms: index * bucketMs, end_ms: (index + 1) * bucketMs, value: aggregate(metric, index) };
      }),
    } : null,
    metrics: metrics.map(({ id, unit }) => ({ id, unit, has_samples: true })),
  };
}

const noError = { status: 'ok', context: 'none', io_operation: 'none', detail: 0 };
const good = { available: true, level: 'good', quality: 'valid', reason: 'none' };

function device(model, instance, address, state = 'operational') {
  return {
    instance, model, family: model.toLowerCase(), manufacturer: model === 'BMP580' ? 'Bosch' : 'Sensirion',
    bus: 0, address, state, last_success_ms: lastBucketEnd, last_success_age_ms: 100,
    last_error: noError, consecutive_errors: 0, acquisition_error_count: 0, last_acquisition_error: null,
    device_status: { supported: false, available: false, checked_ms: null, age_ms: null,
      last_error: noError, raw_status: 0, fault_mask: 0 },
  };
}

export function stationResponseFixture({ fallback = false } = {}) {
  const scd30 = device('SCD30', '0000000000000001', 0x61, fallback ? 'initializing' : 'operational');
  const scd41 = device('SCD41', '0000000000000002', 0x62);
  const sgp41 = device('SGP41', '0000000000000003', 0x59);
  const bmp580 = device('BMP580', '0000000000000004', 0x47);
  return {
    state: 'ready', generation: fallback ? 1 : 2, created_ms: lastBucketEnd, age_ms: 100,
    attention: { overall: good, factor: 'none', action: 'none', action_text: '',
      profile: { id: 'factory', base_factory_version: 1, configuration_generation: 1, modified: false, excluded_factors: [] } },
    devices: [scd30, scd41, sgp41, bmp580],
    summary: metrics.slice(0, 2).map(({ id, group }) => ({ metric: id, group, proxy: false })),
    metrics: metrics.map(({ id, unit, group }, index) => {
      const source = [fallback ? scd41 : scd30, sgp41, bmp580][index].instance;
      const quality = index === 1 ? 'degraded' : 'valid';
      return {
        id, unit, group, source, quality,
        show_in_summary: index !== 2,
        value: [fallback ? 625 : 648, 108, 1001.8][index],
        reason: quality === 'degraded' ? 'accuracy_not_guaranteed' : 'none',
        acquired_ms: lastBucketEnd, age_ms: 100,
        assessment: index === 2 ? null : { ...good, factor: id },
      };
    }),
  };
}
