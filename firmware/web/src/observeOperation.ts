import { matchesOperation, type OperationIdentity } from './operationReceipt';

export type OperationObservation<T> =
  | { kind: 'matching'; value: T }
  | { kind: 'waiting' | 'missing' | 'replaced' | 'interrupted' };

interface ReceiptIdentity {
  clientRequestId: number;
  requestId?: number;
}

interface OperationObserver<T> {
  receipt: () => ReceiptIdentity;
  read: (signal: AbortSignal) => Promise<T | undefined>;
  observe: (event: OperationObservation<T>, signal: AbortSignal) => boolean | void | Promise<boolean | void>;
  signal: AbortSignal;
  deadline: () => number;
  intervalMs: number;
  retryIntervalMs?: number;
}

const readTimeoutMs = 2_000;

const wait = (ms: number, signal: AbortSignal) => new Promise<void>((resolve) => {
  const done = () => {
    window.clearTimeout(timer);
    signal.removeEventListener('abort', done);
    resolve();
  };
  const timer = window.setTimeout(done, ms);
  signal.addEventListener('abort', done, { once: true });
});

export async function observeOperation<T extends OperationIdentity>({
  receipt, read, observe, signal, deadline, intervalMs, retryIntervalMs = intervalMs,
}: OperationObserver<T>): Promise<'complete' | 'timeout' | 'aborted'> {
  let observedRequestId: number | undefined;
  while (!signal.aborted && performance.now() < deadline()) {
    const request = new AbortController();
    const abort = () => request.abort();
    signal.addEventListener('abort', abort, { once: true });
    const timeout = window.setTimeout(abort, Math.min(readTimeoutMs, deadline() - performance.now()));
    let delay = retryIntervalMs;
    try {
      let current: T | undefined;
      let interrupted = false;
      try {
        current = await read(request.signal);
      } catch {
        interrupted = true;
      }
      if (!request.signal.aborted) {
        const { clientRequestId, requestId } = receipt();
        const expectedId = observedRequestId ?? requestId;
        const sameClient = current?.client_request_id === clientRequestId;
        let event: OperationObservation<T>;
        if (current && matchesOperation(current, clientRequestId, expectedId)) {
          observedRequestId = current.request_id;
          event = { kind: 'matching', value: current };
        } else {
          event = { kind: interrupted ? 'interrupted' : expectedId === undefined
            ? 'waiting' : sameClient ? 'replaced' : 'missing' };
        }
        delay = current ? intervalMs : retryIntervalMs;
        if (await observe(event, request.signal)) return 'complete';
      }
    } finally {
      window.clearTimeout(timeout);
      signal.removeEventListener('abort', abort);
    }
    const remaining = deadline() - performance.now();
    if (!signal.aborted && remaining > 0) await wait(Math.min(delay, remaining), signal);
  }
  return signal.aborted ? 'aborted' : 'timeout';
}
