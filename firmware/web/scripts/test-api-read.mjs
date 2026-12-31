import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

// Exercise the public read functions after compiling with the project's exact TypeScript CLI.
const directory = mkdtempSync(join(tmpdir(), 'enenra-api-read-'));
let api;
try {
  execFileSync(process.execPath, [fileURLToPath(new URL('../node_modules/typescript/bin/tsc', import.meta.url)),
    '--ignoreConfig', '--target', 'es2022', '--module', 'es2022', '--moduleResolution', 'bundler', '--skipLibCheck',
    '--outDir', directory, 'src/api.ts'], { cwd: fileURLToPath(new URL('..', import.meta.url)), stdio: 'inherit' });
  api = await import(`data:text/javascript;base64,${readFileSync(join(directory, 'api.js')).toString('base64')}`);
} finally {
  rmSync(directory, { recursive: true, force: true });
}

const original = { fetch, setTimeout, clearTimeout };
const timers = new Map();
let nextTimer = 0;
globalThis.setTimeout = (callback, delay) => {
  assert.equal(delay, 10_000);
  timers.set(++nextTimer, callback);
  return nextTimer;
};
globalThis.clearTimeout = (timer) => timers.delete(timer);
const pending = (signal) => new Promise((resolve, reject) => {
  if (signal.aborted) reject(signal.reason);
  else signal.addEventListener('abort', () => reject(signal.reason), { once: true });
});
const expire = () => {
  assert.equal(timers.size, 1);
  [...timers.values()][0]();
};

try {
  const receipt = { client_request_id: Number.MAX_SAFE_INTEGER, request_id: 1, status: 'applied' };
  globalThis.fetch = async (path) => {
    assert.equal(path, '/api/configuration-operation?client_request_id=9007199254740991');
    return Response.json(receipt);
  };
  assert.deepEqual((await api.fetchConfigurationMutationOperation(receipt.client_request_id)).value, receipt);
  assert.equal(timers.size, 0);

  const location = { id: 1, name: 'Test', latitude: 0, longitude: -180 };
  const lookup = (signal = new AbortController().signal) => api.searchLocations('Test', 'en', signal);
  for (const payload of [null, [], { results: {} }, { results: [null] },
    ...[{ latitude: '0' }, { latitude: 91 }, { longitude: 181 }, { name: '' }, { country: {} }]
      .map((fields) => ({ results: [{ ...location, ...fields }] }))]) {
    globalThis.fetch = async () => Response.json(payload);
    await assert.rejects(lookup(), /Invalid location/);
  }
  globalThis.fetch = async () => Response.json({});
  assert.deepEqual(await lookup(), []);
  globalThis.fetch = async () => Response.json({ results: [location] });
  assert.deepEqual(await lookup(), [location]);
  globalThis.fetch = async (_, { signal }) => ({ ok: true, json: () => pending(signal) });
  const timed = lookup();
  await Promise.resolve();
  expire();
  await assert.rejects(timed, { name: 'TimeoutError' });
  const cancel = new AbortController();
  const cancelledSearch = lookup(cancel.signal);
  cancel.abort();
  await assert.rejects(cancelledSearch, { name: 'AbortError' });
  assert.equal(timers.size, 0);

  let transportSignal;
  globalThis.fetch = async (_path, options) => {
    transportSignal = options.signal;
    return pending(options.signal);
  };
  const headersHung = api.fetchStation();
  expire();
  await assert.rejects(headersHung, { name: 'TimeoutError' });
  assert(transportSignal.aborted);
  assert.equal(timers.size, 0);

  globalThis.fetch = async (_path, options) => ({ ok: true, status: 200,
    headers: new Headers(), json: () => pending(options.signal) });
  const bodyHung = api.fetchWeather();
  await Promise.resolve();
  expire();
  await assert.rejects(bodyHung, { name: 'TimeoutError' });
  assert.equal(timers.size, 0);

  globalThis.fetch = async (_path, options) => ({ ok: true, status: 200,
    headers: new Headers({ ETag: 'generation-7' }), json: async () => ({ generation: 7 }) });
  const recovered = await api.fetchStation();
  assert.equal(recovered.value.generation, 7);
  assert.equal(recovered.etag, 'generation-7');
  assert.equal(timers.size, 0);

  globalThis.fetch = async () => ({ status: 304 });
  assert.deepEqual(await api.fetchStation('generation-7'), { unchanged: true, etag: 'generation-7' });
  assert.equal(timers.size, 0);

  const owner = new AbortController();
  globalThis.fetch = (_path, options) => pending(options.signal);
  const cancelled = api.fetchPlatformDiagnostics(owner.signal);
  owner.abort();
  await assert.rejects(cancelled, { name: 'AbortError' });
  assert.equal(timers.size, 0);
  await assert.rejects(api.fetchPlatformDiagnostics(owner.signal), { name: 'AbortError' });
  assert.equal(timers.size, 0);
  // The station streams one metric at a time. Closing a queued row skips its read.
  const reads = [];
  globalThis.fetch = async (path, { signal, headers }) => {
    reads.push([path, headers.get('If-None-Match')]);
    if (reads.length === 1) return pending(signal);
    if (reads.length === 2) return { status: 503, ok: false };
    return { status: 304 };
  };
  const first = new AbortController();
  const closed = new AbortController();
  const active = api.fetchHistory('temperature', 36, undefined, first.signal);
  const skipped = api.fetchHistory('voc_index', undefined, undefined, closed.signal);
  const failed = api.fetchHistory('relative_humidity');
  const last = api.fetchHistory('temperature', undefined, 'full-day');
  await Promise.resolve();
  assert.equal(reads.length, 1);
  closed.abort();
  first.abort();
  await assert.rejects(active, { name: 'AbortError' });
  await assert.rejects(skipped, { name: 'AbortError' });
  await assert.rejects(failed, /503/);
  assert.deepEqual(await last, { unchanged: true, etag: 'full-day' });
  assert.deepEqual(reads, [
    ['/api/history?metric=temperature&buckets=36', null],
    ['/api/history?metric=relative_humidity', null],
    ['/api/history?metric=temperature', 'full-day'],
  ]);
  assert.equal(timers.size, 0);
  console.log('Web API read deadline checks passed (headers, body, recovery, 304, cancellation).');
} finally {
  Object.assign(globalThis, original);
}
