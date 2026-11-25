import { useEffect, useRef, useState } from 'preact/hooks';

import { createClientRequestId } from './clientRequestId';
import { matchesOperation, receiveOperationReceipt, type OperationIdentity } from './operationReceipt';

export type OperationProgress<T> =
  | { kind: 'idle' | 'submitting' | 'waiting' | 'checking' | 'retrying' | 'unconfirmed' }
  | { kind: 'active' | 'complete'; observation: T }
  | { kind: 'rejected'; reason: unknown };

interface PendingOperation {
  clientRequestId: number;
  requestId?: number;
}

const observationTimeoutMs = 15_000;

export function operationObservationMessage(kind: 'idle' | 'waiting' | 'checking' | 'retrying') {
  switch (kind) {
    case 'waiting': return 'Waiting for the station to register this operation…';
    case 'checking': return 'The submission response was interrupted. Checking the station…';
    case 'retrying': return 'The operation observer was interrupted. Retrying…';
    case 'idle': return undefined;
  }
}

export function useObservedOperation<T extends OperationIdentity>(
  read: (signal: AbortSignal) => Promise<T | undefined>,
  isActive: (observation: T) => boolean,
  pollIntervalMs: number,
) {
  const [progress, setProgress] = useState<OperationProgress<T>>({ kind: 'idle' });
  const [pending, setPending] = useState<PendingOperation>();
  const inFlight = useRef(false);
  const submitController = useRef<AbortController>();
  const observer = useRef({ read, isActive });
  observer.current = { read, isActive };

  useEffect(() => () => {
    submitController.current?.abort();
    submitController.current = undefined;
  }, []);

  useEffect(() => {
    if (!pending) return;
    const controller = new AbortController();
    const { signal } = controller;
    let timer = 0;
    let lastMatch = performance.now();
    let requestId = pending.requestId;
    const poll = async () => {
      const current = await observer.current.read(signal).catch(() => undefined);
      if (signal.aborted) return;
      if (current && matchesOperation(current, pending.clientRequestId, requestId)) {
        requestId = current.request_id;
        if (!observer.current.isActive(current)) {
          setProgress({ kind: 'complete', observation: current });
          setPending(undefined);
          inFlight.current = false;
          return;
        }
        lastMatch = performance.now();
        setProgress({ kind: 'active', observation: current });
      } else {
        if (performance.now() - lastMatch >= observationTimeoutMs) {
          setProgress({ kind: 'unconfirmed' });
          setPending(undefined);
          inFlight.current = false;
          return;
        }
        setProgress({ kind: current ? 'waiting' : 'retrying' });
      }
      timer = window.setTimeout(poll, current ? pollIntervalMs : Math.max(1_000, pollIntervalMs));
    };
    void poll();
    return () => {
      controller.abort();
      window.clearTimeout(timer);
    };
  }, [pending, pollIntervalMs]);

  const start = async (
    send: (clientRequestId: number, signal: AbortSignal) => Promise<OperationIdentity>,
    wasRejected: (reason: unknown) => boolean,
  ) => {
    if (inFlight.current) return;
    inFlight.current = true;
    const clientRequestId = createClientRequestId();
    const controller = new AbortController();
    submitController.current = controller;
    setProgress({ kind: 'submitting' });
    try {
      const requestId = await receiveOperationReceipt(clientRequestId,
        (signal) => send(clientRequestId, signal), controller);
      if (submitController.current !== controller) return;
      setPending({ clientRequestId, requestId });
      setProgress({ kind: 'waiting' });
    } catch (reason) {
      if (submitController.current !== controller) return;
      if (wasRejected(reason)) {
        setProgress({ kind: 'rejected', reason });
        inFlight.current = false;
      } else {
        setPending({ clientRequestId });
        setProgress({ kind: 'checking' });
      }
    } finally {
      if (submitController.current === controller) submitController.current = undefined;
    }
  };

  return {
    progress,
    busy: pending !== undefined || progress.kind === 'submitting',
    start,
    reset: () => { if (!inFlight.current) setProgress({ kind: 'idle' }); },
  };
}
