import { useState } from 'preact/hooks';

import type { OperationIdentity } from './operationReceipt';
import { useRetainedOperation } from './useRetainedOperation';

export type OperationProgress<T> =
  | { kind: 'idle' | 'submitting' | 'waiting' | 'checking' | 'retrying' | 'unconfirmed' }
  | { kind: 'active' | 'complete'; observation: T }
  | { kind: 'rejected'; reason: unknown };

export function operationObservationMessage(kind: 'idle' | 'waiting' | 'checking' | 'retrying') {
  switch (kind) {
    case 'waiting': return 'Waiting for the station to register this operation…';
    case 'checking': return 'The submission response was interrupted. Checking the station…';
    case 'retrying': return 'The operation observer was interrupted. Retrying…';
    case 'idle': return undefined;
  }
}

const idleTimeoutMs = 15_000;

export function useObservedOperation<T extends OperationIdentity>(
  read: (signal: AbortSignal) => Promise<T | undefined>,
  isActive: (observation: T) => boolean,
  intervalMs: number,
  timeoutMs = idleTimeoutMs,
) {
  const [progress, setProgress] = useState<OperationProgress<T>>({ kind: 'idle' });
  const operation = useRetainedOperation<undefined, T>({
    read,
    intervalMs,
    retryIntervalMs: Math.max(1_000, intervalMs),
    timeoutMs,
    idleTimeoutMs,
    observe: (event) => {
      switch (event.kind) {
        case 'matching':
          if (isActive(event.value)) {
            setProgress({ kind: 'active', observation: event.value });
            return;
          }
          setProgress({ kind: 'complete', observation: event.value });
          return 'done';
        case 'timeout':
          setProgress({ kind: 'unconfirmed' });
          return 'done';
        case 'interrupted':
          setProgress((current) => current.kind === 'submitting' ? current : { kind: 'retrying' });
          return;
        default:
          setProgress((current) => current.kind === 'submitting' || current.kind === 'checking'
            ? current : { kind: 'waiting' });
      }
    },
    submitted: (event) => {
      if (event.kind === 'rejected') setProgress({ kind: 'rejected', reason: event.reason });
      else setProgress({ kind: event.kind === 'accepted' ? 'waiting' : 'checking' });
    },
  });
  return {
    progress,
    busy: operation.busy,
    start: (
      send: (clientRequestId: number, signal: AbortSignal) => Promise<OperationIdentity>,
      wasRejected: (reason: unknown) => boolean,
    ) => {
      if (operation.busy) return;
      setProgress({ kind: 'submitting' });
      return operation.start(undefined, send, wasRejected);
    },
    reset: () => { if (!operation.busy) setProgress({ kind: 'idle' }); },
  };
}
