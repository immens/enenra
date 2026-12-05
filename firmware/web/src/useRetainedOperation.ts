import { useEffect, useRef, useState } from 'preact/hooks';

import { createClientRequestId } from './clientRequestId';
import { observeOperation, type OperationObservation } from './observeOperation';
import { receiveOperationReceipt, type OperationIdentity } from './operationReceipt';

export interface RetainedReceipt<Context> {
  context: Context;
  clientRequestId: number;
  requestId?: number;
}

type Observation<T> = OperationObservation<T> | { kind: 'timeout' };
type Submission =
  | { kind: 'accepted' | 'interrupted' }
  | { kind: 'rejected'; reason: unknown };
type ObservationResult = 'done' | 'retain';

interface RetainedOperationOptions<Context, T> {
  load?: () => RetainedReceipt<Context> | undefined;
  save?: (receipt?: RetainedReceipt<Context>) => void;
  intervalMs: number;
  timeoutMs: number;
  idleTimeoutMs?: number;
  retryIntervalMs?: number;
  read: (signal: AbortSignal) => Promise<T | undefined>;
  observe: (event: Observation<T>, receipt: RetainedReceipt<Context>,
            signal: AbortSignal) => ObservationResult | void | Promise<ObservationResult | void>;
  submitted: (event: Submission, context: Context) => void;
}

interface ActiveOperation<Context> {
  receipt: RetainedReceipt<Context>;
  startedAtMs: number;
  submission?: AbortController;
}

export function useRetainedOperation<Context, T extends OperationIdentity>(
  options: RetainedOperationOptions<Context, T>,
) {
  const [active, setActive] = useState<ActiveOperation<Context> | undefined>(() => {
    const receipt = options.load?.();
    return receipt && { receipt, startedAtMs: performance.now() };
  });
  const [submitting, setSubmitting] = useState(false);
  const activeRef = useRef(active);
  const latest = useRef(options);
  latest.current = options;

  const identify = (operation: ActiveOperation<Context>, requestId: number) => {
    if (operation.receipt.requestId === requestId) return;
    operation.receipt = { ...operation.receipt, requestId };
    latest.current.save?.(operation.receipt);
  };
  const finish = (retain = false) => {
    activeRef.current?.submission?.abort();
    activeRef.current = undefined;
    setActive(undefined);
    setSubmitting(false);
    if (!retain) latest.current.save?.();
  };

  useEffect(() => {
    if (!active) return;
    const controller = new AbortController();
    const { signal } = controller;
    let lastMatch = active.startedAtMs;
    void observeOperation({
      receipt: () => active.receipt,
      read: (readSignal) => latest.current.read(readSignal),
      signal,
      intervalMs: latest.current.intervalMs,
      retryIntervalMs: latest.current.retryIntervalMs,
      deadline: () => Math.min(active.startedAtMs + latest.current.timeoutMs,
        lastMatch + (latest.current.idleTimeoutMs ?? Number.POSITIVE_INFINITY)),
      observe: async (event, readSignal) => {
        if (activeRef.current !== active) return true;
        if (event.kind === 'matching') {
          lastMatch = performance.now();
          active.submission?.abort();
          active.submission = undefined;
          setSubmitting(false);
          identify(active, event.value.request_id);
        }
        const result = await latest.current.observe(event, active.receipt, readSignal);
        if (!signal.aborted && activeRef.current === active && result) {
          finish(result === 'retain');
          return true;
        }
      },
    }).catch(() => 'timeout' as const).then((result) => {
      if (result !== 'timeout' || signal.aborted || activeRef.current !== active) return;
      void latest.current.observe({ kind: 'timeout' }, active.receipt, signal);
      finish();
    });
    return () => {
      controller.abort();
      active.submission?.abort();
      active.submission = undefined;
    };
  }, [active]);

  const start = async (
    context: Context,
    send: (clientRequestId: number, signal: AbortSignal) => Promise<OperationIdentity>,
    wasRejected: (reason: unknown) => boolean,
  ) => {
    if (activeRef.current) return;
    const clientRequestId = createClientRequestId();
    const controller = new AbortController();
    const operation = { receipt: { context, clientRequestId }, startedAtMs: performance.now(), submission: controller };
    latest.current.save?.(operation.receipt);
    activeRef.current = operation;
    setActive(operation);
    setSubmitting(true);
    try {
      const requestId = await receiveOperationReceipt(clientRequestId,
        (signal) => send(clientRequestId, signal), controller);
      if (activeRef.current !== operation || activeRef.current.submission !== controller) return;
      identify(operation, requestId);
      latest.current.submitted({ kind: 'accepted' }, context);
    } catch (reason) {
      if (activeRef.current !== operation || activeRef.current.submission !== controller) return;
      if (wasRejected(reason)) {
        latest.current.submitted({ kind: 'rejected', reason }, context);
        finish();
      } else {
        latest.current.submitted({ kind: 'interrupted' }, context);
      }
    } finally {
      if (activeRef.current === operation && activeRef.current.submission === controller) {
        activeRef.current.submission = undefined;
        setSubmitting(false);
      }
    }
  };

  return { context: active?.receipt.context, busy: active !== undefined, submitting, start };
}
