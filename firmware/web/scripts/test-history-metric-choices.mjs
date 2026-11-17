import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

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
assert.deepEqual(currentOnly, [{ id: 'voc_index', hasCurrentReading: true, hasHistory: false }]);

const historicalOnly = choices.historyMetricChoices(
  history(['total_volatile_organic_compounds']), []);
assert.deepEqual(historicalOnly, [{
  id: 'total_volatile_organic_compounds', hasCurrentReading: false, hasHistory: true,
}]);

const mixed = choices.historyMetricChoices(history(['carbon_dioxide']), [
  current('voc_index', 'degraded'), current('total_volatile_organic_compounds', 'stale'),
]);
assert.deepEqual(mixed, [
  { id: 'carbon_dioxide', hasCurrentReading: false, hasHistory: true },
  { id: 'voc_index', hasCurrentReading: true, hasHistory: false },
]);

assert.deepEqual(choices.historyMetricChoices(history(), [
  current('total_volatile_organic_compounds', 'invalid'), current('voc_index', 'valid', null),
]), []);

assert.equal(choices.selectedHistoryMetric(mixed, 'voc_index')?.id, 'voc_index');
assert.equal(choices.selectedHistoryMetric(mixed, 'total_volatile_organic_compounds')?.id, 'carbon_dioxide');
assert.equal(choices.selectedHistoryMetric([], 'voc_index'), undefined);
console.log('Web history metric choices passed (empty, current, retained, quality, ID fallback).');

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
], { metrics: [{ id: 'future_gas' }, { id: 'temperature' }] }), ['future_gas']);
const limited = { mean: 42, quality: 'degraded' };
const valid = { mean: 12, quality: 'valid' };
assert.deepEqual(summary.summaryTrendData({ series: { buckets: [
  { start_ms: 1_000, value: valid }, { start_ms: 2_000, value: null }, { start_ms: 3_000, value: limited },
] } }), [[1, 2, 3], [12, null, null], [null, null, 42]]);
assert.equal(summary.summaryTrendData({ series: { buckets: Array.from({ length: 50 }, (_, index) => ({
  start_ms: index * 1_000, value: valid,
})) } })[0][0], 14);
console.log('Web summary trends passed (selected supported series, gaps, quality and bounded suffix).');

const emptyVoc = { series: { buckets: [{ value: null }] } };
const filledCo2 = { series: { buckets: [{ value: valid }] } };
assert.deepEqual(summary.summaryFirstPointIds({ voc_index: emptyVoc, carbon_dioxide: filledCo2 }, []), []);
assert.deepEqual(summary.summaryFirstPointIds({ voc_index: emptyVoc, carbon_dioxide: filledCo2 },
  ['voc_index', 'carbon_dioxide', 'formaldehyde']), ['voc_index']);
assert.equal(choices.hasCurrentReading(current('voc_index', 'unavailable', null)), false);
assert.equal(choices.hasCurrentReading(current('voc_index', 'degraded', 100)), true);
console.log('Web first-point readiness passed (empty warm-up, current value and populated series).');

assert.deepEqual(timeRange.historyTimeRange([], 300), [null, null]);
// Large Unix timestamps must not expand one five-minute bucket into a multi-year interval.
const epoch = 1_800_000_000;
assert.deepEqual(timeRange.historyTimeRange([epoch], 300), [epoch - 150, epoch + 150]);
assert.deepEqual(timeRange.historyTimeRange([epoch, epoch + 300, epoch + 900], 300), [epoch - 150, epoch + 1050]);
assert.deepEqual(timeRange.historyTimeRange([-1 / 12], 1 / 12), [-1 / 8, -1 / 24]);
console.log('Web history time ranges passed (empty, epoch singleton, gaps and relative hours).');
