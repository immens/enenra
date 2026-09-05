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
  console.log('Web API read deadline checks passed (headers, body, recovery, 304, cancellation).');
} finally {
  Object.assign(globalThis, original);
}
