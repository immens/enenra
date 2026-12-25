import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { historyFixtureSourceChange, historyResponseFixture, stationResponseFixture } from './fixtures/station-history.mjs';

const directory = mkdtempSync(join(tmpdir(), 'enenra-history-choices-'));
let choices;
let summary;
let timeRange;
try {
  execFileSync(process.execPath, [fileURLToPath(new URL('../node_modules/typescript/bin/tsc', import.meta.url)),
    '--ignoreConfig', '--target', 'es2022', '--module', 'es2022', '--moduleResolution', 'bundler', '--skipLibCheck',
    '--outDir', directory, 'src/historyMetricChoices.ts', 'src/summaryTrends.ts', 'src/historyTimeRange.ts'], {
    cwd: fileURLToPath(new URL('..', import.meta.url)), stdio: 'inherit',
  });
  choices = await import(`data:text/javascript;base64,${readFileSync(join(directory, 'historyMetricChoices.js')).toString('base64')}`);
  summary = await import(`data:text/javascript;base64,${readFileSync(join(directory, 'summaryTrends.js')).toString('base64')}`);
  timeRange = await import(`data:text/javascript;base64,${readFileSync(join(directory, 'historyTimeRange.js')).toString('base64')}`);
} finally {
  rmSync(directory, { recursive: true, force: true });
}

{
  const { HistoryCursor, historySlot, historyBucketMs: step } = timeRange;
  const cursor = new HistoryCursor();
  const positions = [];
  const first = (ms, peer) => positions.push([ms === undefined ? -1 : historySlot(ms, 0, step), peer]);
  const second = (ms, peer) => positions.push([ms === undefined ? -1 : historySlot(ms, step, step), peer]);
  const detach = cursor.attach(first);
  cursor.select(first, 3 * step);
  cursor.attach(second);
  assert.deepEqual(positions.slice(-2), [[3, false], [2, true]]);
  cursor.select(second, 3 * step);
  cursor.clear(first);
  assert.deepEqual(positions.slice(-2), [[3, true], [2, false]]);
  cursor.select(first, 0);
  assert.deepEqual(positions.slice(-2), [[0, false], [-1, true]]);
  detach();
  assert.deepEqual(positions.at(-1), [-1, false]);
  assert.equal(historySlot(step / 2, 0, step), -1);
  assert.equal(historySlot(288 * step, 0, step), -1);
}

const metrics = [
  { id: 'carbon_dioxide', unit: 'ppm', has_samples: false },
  { id: 'total_volatile_organic_compounds', unit: 'ppb', has_samples: false },
  { id: 'voc_index', unit: 'index_points', has_samples: false },
];
const history = (retained = []) => ({
  metrics: metrics.map((metric) => ({ ...metric, has_samples: retained.includes(metric.id) })),
});
const current = (id, quality = 'valid', value = 1) => ({ id, quality, value });

assert.deepEqual(choices.historyMetricChoices(history(), []), []);

const currentOnly = choices.historyMetricChoices(history(), [current('voc_index')]);
assert.deepEqual(currentOnly, [{ id: 'voc_index', unit: 'index_points', hasCurrentReading: true }]);

const historicalOnly = choices.historyMetricChoices(
  history(['total_volatile_organic_compounds']), []);
assert.deepEqual(historicalOnly, [{
  id: 'total_volatile_organic_compounds', unit: 'ppb', hasCurrentReading: false,
}]);

const mixed = choices.historyMetricChoices(history(['carbon_dioxide']), [
  current('voc_index', 'degraded'), current('total_volatile_organic_compounds', 'stale'),
]);
assert.deepEqual(mixed, [
  { id: 'carbon_dioxide', unit: 'ppm', hasCurrentReading: false },
  { id: 'voc_index', unit: 'index_points', hasCurrentReading: true },
]);

assert.deepEqual(choices.historyMetricChoices(history(), [
  current('total_volatile_organic_compounds', 'invalid'), current('voc_index', 'valid', null),
]), []);

console.log('Web history metric choices passed (empty, current, retained, quality).');

const selection = [
  { metric: 'equivalent_carbon_dioxide', group: 'gases', proxy: true },
  { metric: 'voc_index', group: 'gases', proxy: false },
  { metric: 'nox_index', group: 'gases', proxy: false },
  { metric: 'formaldehyde', group: 'gases', proxy: false },
];
assert.deepEqual(summary.summaryTrendMetrics(selection, history()), ['voc_index']);
assert.deepEqual(summary.summaryTrendMetrics(null, history()), []);
assert.deepEqual(summary.summaryTrendMetrics([
  { metric: 'future_gas', group: 'gases', proxy: false },
  { metric: 'temperature', group: 'microclimate', proxy: false },
  { metric: 'relative_humidity', group: 'microclimate', proxy: false },
  { metric: 'atmospheric_pressure', group: 'microclimate', proxy: false },
  { metric: 'auxiliary', group: 'auxiliary', proxy: false },
], { metrics: [{ id: 'future_gas' }, { id: 'temperature' }, { id: 'atmospheric_pressure' }, { id: 'auxiliary' }] }),
['future_gas', 'temperature', 'atmospheric_pressure']);
const limited = { mean: 42, quality: 'degraded' };
const valid = { mean: 12, quality: 'valid' };
const sampleTrend = summary.summaryTrendData({ series: { buckets: [
  { start_ms: 0, end_ms: 300_000, value: valid },
  { start_ms: 300_000, end_ms: 600_000, value: null },
  { start_ms: 600_000, end_ms: 900_000, value: limited },
] } });
assert.deepEqual(sampleTrend.points, [[150, 450, 750], [12, null, 42]]);
assert.deepEqual(sampleTrend.buckets.map(bucket => bucket.value?.quality), ['valid', undefined, 'degraded']);
assert.deepEqual(summary.summaryTrendData().points, [[], []]);
assert.equal(summary.summaryTrendData({ series: { buckets: Array.from({ length: 50 }, (_, index) => ({
  start_ms: index * 300_000, end_ms: (index + 1) * 300_000, value: valid,
})) } }).points[0][0], 4_350);
assert.deepEqual(summary.historyTrendRuns(sampleTrend.points[1]), []);
assert.deepEqual(summary.historyTrendRuns([null, 8, 12, 14, null, 20, 34, null, 36]), [[1, 3], [5, 6]]);
console.log('Web summary trends passed (selected supported series, gaps, quality and bounded suffix).');

const classify = (means, bands) => means.map((mean) => summary.historyProfileBand(mean, bands));
assert.deepEqual(classify([800, 801, 1000, 1001, 1500, 1501], {
  configuration_revision: 1, lower: null, upper: [800, 1000, 1500],
}), ['good', 'fair', 'fair', 'poor', 'poor', 'very_poor']);
assert.deepEqual(classify([11, 12, 16, 18, 30, 31], {
  configuration_revision: 2, lower: [12, 16, 18], upper: [24, 27, 30],
}), ['very_poor', 'poor', 'fair', 'good', 'poor', 'very_poor']);
assert.deepEqual(classify([16, 31], { configuration_revision: 3, lower: [12, 16, 18], upper: null }),
  ['fair', 'good']);
assert.equal(summary.historyProfileBand(1001, null), null);
console.log('Web history profile bands passed (inclusive boundaries, disabled sides and neutral values).');

const fullCo2 = historyResponseFixture('carbon_dioxide').series.buckets;
const shortCo2 = historyResponseFixture('carbon_dioxide', 36).series.buckets;
assert.equal(fullCo2.length, 288);
assert.deepEqual(shortCo2, fullCo2.slice(-36));
assert(fullCo2.some(bucket => bucket.value === null));
assert(fullCo2.some(bucket => bucket.value?.quality === 'degraded'));
assert.equal(fullCo2[historyFixtureSourceChange].value.source_changed, true);
assert.equal(new Set(historyResponseFixture('atmospheric_pressure').series.buckets
  .flatMap(bucket => bucket.value ? [bucket.value.mean] : [])).size, 1);
const fallback = stationResponseFixture({ fallback: true });
const preferred = stationResponseFixture();
assert.equal(fallback.metrics[0].source, '0000000000000002'); // SCD41 fixture identity
assert.equal(preferred.metrics[0].source, '0000000000000001'); // SCD30 fixture identity
assert.equal(fallback.metrics[0].quality, 'valid');
assert.equal(fallback.summary[0].proxy, false);
console.log('Web fixture passed (full ring, suffix, gaps, quality, flat pressure and SCD41 fallback).');

const emptyVoc = { series: { buckets: [{ value: null }] } };
const filledCo2 = { series: { buckets: [{ value: valid }] } };
assert.equal(summary.summaryTrendHasLine(emptyVoc), false);
assert.equal(summary.summaryTrendHasLine(filledCo2), false);
for (const values of [[valid, null, valid], [null, valid, valid], [valid, valid, null]]) {
  const series = { buckets: values.map(value => ({ value })) };
  assert.equal(summary.summaryTrendHasLine({ series }),
    summary.historyTrendRuns(values.map(value => value?.mean ?? null)).length > 0);
}
assert.deepEqual(summary.summaryFirstPointIds({ voc_index: emptyVoc, carbon_dioxide: filledCo2 }, []), []);
assert.deepEqual(summary.summaryFirstPointIds({ voc_index: emptyVoc, carbon_dioxide: filledCo2 },
  ['voc_index', 'carbon_dioxide', 'formaldehyde']), ['voc_index']);
assert.equal(choices.hasCurrentReading(current('voc_index', 'unavailable', null)), false);
assert.equal(choices.hasCurrentReading(current('voc_index', 'degraded', 100)), true);
console.log('Web first-point readiness passed (empty warm-up, current value and populated series).');

const { fullHistoryBuckets, historyTimeRange, historyValueRange } = timeRange;
assert.deepEqual(historyTimeRange(0, 1 / 12, fullHistoryBuckets), [-24, 0]);
assert.deepEqual(historyTimeRange(0, 300, summary.summaryTrendBuckets), [-10_800, 0]);
const end = 1_800_000_300;
assert.deepEqual(historyTimeRange(end, 300, fullHistoryBuckets), [end - 86_400, end]);
const previous = historyTimeRange(end, 300, summary.summaryTrendBuckets);
const next = historyTimeRange(end + 300, 300, summary.summaryTrendBuckets);
assert.deepEqual(next, previous.map((position) => position + 300));
console.log('Web history time ranges passed (fixed empty and epoch windows, one-bucket advance).');

assert.deepEqual(historyValueRange(1002, 1002), [1001.499, 1002.501]);
assert.deepEqual(historyValueRange(1001.75, 1002), [1001.725, 1002.025]);
assert.deepEqual(historyValueRange(-3, -1), [-3.2, -0.8]);
assert.deepEqual(historyValueRange(0, 0), [-0.1, 0.1]);
console.log('Web history value ranges passed (constant, pressure variation, negative and zero).');
