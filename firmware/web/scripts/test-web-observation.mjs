import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const directory = mkdtempSync(join(tmpdir(), 'enenra-web-observation-'));
try {
  execFileSync(process.execPath, [fileURLToPath(new URL('../node_modules/typescript/bin/tsc', import.meta.url)),
    '--ignoreConfig', '--target', 'es2022', '--module', 'es2022', '--moduleResolution', 'bundler', '--skipLibCheck',
    '--outDir', directory, 'src/observeOperation.ts', 'src/visiblePoll.ts', 'src/orderedPublication.ts',
    'src/api.ts'], {
    cwd: fileURLToPath(new URL('..', import.meta.url)), stdio: 'inherit',
  });
  writeFileSync(join(directory, 'package.json'), '{"type":"module"}');
  const observerPath = join(directory, 'observeOperation.js');
  writeFileSync(observerPath, readFileSync(observerPath, 'utf8')
    .replace("'./operationReceipt'", "'./operationReceipt.js'"));
  const { observeOperation } = await import(pathToFileURL(observerPath));
  const { startVisiblePoll } = await import(pathToFileURL(join(directory, 'visiblePoll.js')));
  const { createOrderedPublication } = await import(pathToFileURL(join(directory, 'orderedPublication.js')));
  const { mutateInventoryControl, MutationHttpError } = await import(pathToFileURL(join(directory, 'api.js')));

  const { configurationFeedbackForRevision } = await import(pathToFileURL(join(directory, 'operationReceipt.js')));
  const saved = { submittedRevision: 7, resultingRevision: 8, message: 'Saved' };
  assert.equal(configurationFeedbackForRevision(saved, 7), saved);
  assert.equal(configurationFeedbackForRevision(saved, 8), saved);
  assert.equal(configurationFeedbackForRevision(saved, 9), undefined);
  assert.equal(configurationFeedbackForRevision(undefined, 8), undefined);

  const originalFetch = globalThis.fetch;
  const inventoryPayload = { expected_generation: 1, client_request_id: 2 };
  try {
    globalThis.fetch = async () => new Response(null, { status: 429, headers: { 'Retry-After': '4' } });
    await assert.rejects(mutateInventoryControl('rescan', inventoryPayload), (error) =>
      error instanceof MutationHttpError && error.statusCode === 429 && error.retryAfterSeconds === 4);
    globalThis.fetch = async () => { throw new TypeError('connection lost'); };
    await assert.rejects(mutateInventoryControl('rescan', inventoryPayload), (error) =>
      error instanceof TypeError && !(error instanceof MutationHttpError));
  } finally {
    globalThis.fetch = originalFetch;
  }

  const inventory = [];
  const beginInventoryRead = createOrderedPublication((snapshot) => inventory.push(snapshot));
  const publishOldBulkRead = beginInventoryRead();
  const publishProposal = beginInventoryRead();
  assert.equal(publishProposal('awaiting_rescan_decision'), true);
  assert.equal(publishOldBulkRead('idle'), false);
  const publishIdleAfterRestart = beginInventoryRead();
  beginInventoryRead(); // A newer failed or aborted read cannot suppress a completed read.
  assert.equal(publishIdleAfterRestart('idle'), true);
  assert.deepEqual(inventory, ['awaiting_rescan_decision', 'idle']);

  let now = 0;
  let timerId = 0;
  const timers = new Map();
  const settle = () => new Promise((resolve) => setImmediate(resolve));
  globalThis.performance = { now: () => now };
  globalThis.window = {
    setTimeout(callback, delay) {
      timers.set(++timerId, { callback, due: now + delay });
      return timerId;
    },
    clearTimeout(id) { timers.delete(id); },
  };
  globalThis.document = Object.assign(new EventTarget(), { hidden: false });
  const advance = async (target) => {
    await settle();
    while (timers.size) {
      const [id, timer] = [...timers.entries()].sort((a, b) => a[1].due - b[1].due)[0];
      if (timer.due > target) break;
      timers.delete(id);
      now = timer.due;
      timer.callback();
      await settle();
    }
    now = target;
  };

  const ids = { client_request_id: 15, request_id: 40 };
  const events = [];
  let reads = 0;
  const repeatedActive = observeOperation({
    receipt: () => ({ clientRequestId: ids.client_request_id }),
    signal: new AbortController().signal,
    deadline: () => 215_000,
    intervalMs: 1_000,
    read: async () => ++reads === 2 ? { ...ids, request_id: 41 } : ids,
    observe: (event) => { events.push(event.kind); },
  });
  await advance(215_000);
  assert.equal(await repeatedActive, 'timeout');
  assert.deepEqual(events.slice(0, 3), ['matching', 'replaced', 'matching']);
  assert.equal(reads, 215);
  assert.equal(timers.size, 0);

  const owner = new AbortController();
  let readSignal;
  const interrupted = observeOperation({
    receipt: () => ({ clientRequestId: ids.client_request_id }),
    signal: owner.signal,
    deadline: () => now + 15_000,
    intervalMs: 500,
    read: (signal) => new Promise((_, reject) => {
      readSignal = signal;
      signal.addEventListener('abort', () => reject(signal.reason), { once: true });
    }),
    observe: () => assert.fail('an aborted operation published a result'),
  });
  owner.abort();
  assert.equal(await interrupted, 'aborted');
  assert.ok(readSignal.aborted);
  assert.equal(timers.size, 0);

  const pending = [];
  const poll = startVisiblePoll((signal) => new Promise((resolve) => pending.push({ resolve, signal })));
  poll.refresh();
  poll.refresh();
  assert.equal(pending.length, 1);
  document.hidden = true;
  document.dispatchEvent(new Event('visibilitychange'));
  assert.equal(pending[0].signal.aborted, false);
  pending[0].resolve(1_000);
  await advance(now + 2_000);
  assert.equal(pending.length, 1);
  document.hidden = false;
  document.dispatchEvent(new Event('visibilitychange'));
  assert.equal(pending.length, 2);
  poll.stop();
  assert.ok(pending[1].signal.aborted);
  pending[1].resolve(1_000);
  await advance(now + 2_000);
  assert.equal(timers.size, 0);

  const abortable = [];
  const historyPoll = startVisiblePoll((signal) =>
    new Promise((resolve) => abortable.push({ resolve, signal })), { abortWhenHidden: true });
  document.hidden = true;
  document.dispatchEvent(new Event('visibilitychange'));
  assert.ok(abortable[0].signal.aborted);
  document.hidden = false;
  document.dispatchEvent(new Event('visibilitychange'));
  assert.equal(abortable.length, 1);
  abortable[0].resolve(undefined);
  await settle();
  assert.equal(abortable.length, 2);
  historyPoll.stop();
  abortable[1].resolve(undefined);
  await settle();
  assert.equal(timers.size, 0);

  // An open disclosure repeats after completion and closing it cancels the next cycle.
  const cycles = [];
  const details = startVisiblePoll(() => new Promise(resolve => cycles.push(resolve)), { abortWhenHidden: true });
  await advance(now + 12_000);
  assert.equal(cycles.length, 1);
  cycles[0](10_000);
  await advance(now + 9_999);
  assert.equal(cycles.length, 1);
  await advance(now + 1);
  assert.equal(cycles.length, 2);
  cycles[1](10_000);
  await settle();
  details.stop();
  await advance(now + 12_000);
  assert.equal(cycles.length, 2);
  assert.equal(timers.size, 0);
  console.log('Web observation checks passed (active deadline, correlation, teardown and visibility).');
} finally {
  rmSync(directory, { recursive: true, force: true });
}
