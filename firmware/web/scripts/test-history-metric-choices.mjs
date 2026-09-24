import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

const directory = mkdtempSync(join(tmpdir(), 'enenra-history-choices-'));
let choices;
try {
  execFileSync(process.execPath, [fileURLToPath(new URL('../node_modules/typescript/bin/tsc', import.meta.url)),
    '--ignoreConfig', '--target', 'es2022', '--module', 'es2022', '--moduleResolution', 'bundler', '--skipLibCheck',
    '--outDir', directory, 'src/historyMetricChoices.ts'], {
    cwd: fileURLToPath(new URL('..', import.meta.url)), stdio: 'inherit',
  });
  choices = await import(`data:text/javascript;base64,${readFileSync(join(directory, 'historyMetricChoices.js')).toString('base64')}`);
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
