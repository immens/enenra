import { useEffect, useRef, useState } from 'preact/hooks';

import {
  fetchManualTimeOperation, ManualTimeMutationError, synchronizeManualTime,
} from './api';
import { createClientRequestId } from './clientRequestId';
import { PasswordInput } from './PasswordInput';
import { manualTimeStatusLabel, timeSourceLabel } from './presentation';
import type {
  ManualTimeOperationResponse, SystemHealthResponse, SystemTimeResponse,
} from './types';

interface ManualTimeSyncFormProps {
  time?: SystemTimeResponse;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onTimeChanged: () => Promise<void>;
}

interface PendingOperation {
  clientRequestId: number;
  requestId?: number;
  startedAtMs: number;
}

const operationRegistrationTimeoutMs = 15_000;

const activeState = (state: ManualTimeOperationResponse['state']) =>
  state === 'queued' || state === 'running';

const requestFailureText = (reason: unknown) => {
  if (!(reason instanceof ManualTimeMutationError)) {
    return 'The synchronization response was interrupted. Review the current system time.';
  }
  switch (reason.statusCode) {
    case 400: return 'The browser supplied an invalid time. Check its clock and try again.';
    case 401: return 'The system password is incorrect.';
    case 409: return 'Another time synchronization is already in progress.';
    case 429: return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503: return 'System-time control is temporarily unavailable. Review diagnostics.';
    default: return `Time synchronization failed (HTTP ${reason.statusCode}).`;
  }
};

const terminalText = (operation: ManualTimeOperationResponse) => {
  switch (operation.state) {
    case 'succeeded': return { message: 'System time synchronized from this browser.' };
    case 'warning': return {
      message: 'System time was updated, but the external clock could not be updated. Review diagnostics.',
    };
    case 'failed':
      return { failure: operation.status === 'invalid_time'
        ? 'The browser time is outside the supported years 2000–2199.'
        : `System time could not be updated (${manualTimeStatusLabel(operation.status)}).` };
    default: return undefined;
  }
};

const formattedTime = (time: SystemTimeResponse | undefined, elapsedSeconds: number) => {
  if (time?.validity !== 'valid' || time.utc_unix_seconds === null) return 'Unavailable';
  try {
    return new Intl.DateTimeFormat(undefined, {
      dateStyle: 'medium', timeStyle: 'medium', timeZone: time.time_zone,
    }).format(new Date((time.utc_unix_seconds + elapsedSeconds) * 1_000));
  } catch {
    return 'Invalid time-zone projection';
  }
};

export function ManualTimeSyncForm({
  time, authority, onTimeChanged,
}: ManualTimeSyncFormProps) {
  const [ownerPassword, setOwnerPassword] = useState('');
  const [pending, setPending] = useState<PendingOperation>();
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();
  const [nowMs, setNowMs] = useState(performance.now());
  const snapshotReceivedAt = useRef(performance.now());
  const refresh = useRef(onTimeChanged);
  refresh.current = onTimeChanged;

  useEffect(() => {
    snapshotReceivedAt.current = performance.now();
    setNowMs(snapshotReceivedAt.current);
  }, [time]);

  useEffect(() => {
    const timer = window.setInterval(() => setNowMs(performance.now()), 1_000);
    return () => window.clearInterval(timer);
  }, []);

  useEffect(() => {
    if (!pending) return;
    let stopped = false;
    let timer = 0;
    const poll = async () => {
      if (performance.now() - pending.startedAtMs >= operationRegistrationTimeoutMs) {
        setPending(undefined);
        setMessage(undefined);
        setFailure('The station did not confirm the operation in time. Refresh system diagnostics.');
        try {
          await refresh.current();
        } catch {
          // The operation result is already explicit; Settings can be reopened to retry the read.
        }
        return;
      }
      try {
        const update = await fetchManualTimeOperation();
        if (stopped || !update.value) return;
        const operation = update.value;
        if (operation.client_request_id !== pending.clientRequestId ||
            (pending.requestId !== undefined && operation.request_id !== pending.requestId)) {
          setMessage('Waiting for the station to register this operation…');
          timer = window.setTimeout(poll, 500);
          return;
        }
        if (activeState(operation.state)) {
          setMessage(operation.state === 'running'
            ? 'Updating the system clock…' : 'Synchronization accepted. Waiting for the station…');
          timer = window.setTimeout(poll, 500);
          return;
        }
        const terminal = terminalText(operation);
        setMessage(terminal?.message);
        setFailure(terminal?.failure);
        setPending(undefined);
        try {
          await refresh.current();
        } catch {
          setFailure(terminal?.failure ??
            'The operation completed, but the current system-time view could not be refreshed.');
        }
        return;
      } catch {
        if (stopped) return;
        setMessage('The operation observer was interrupted. Retrying…');
        timer = window.setTimeout(poll, 1_000);
      }
    };
    void poll();
    return () => {
      stopped = true;
      window.clearTimeout(timer);
    };
  }, [pending]);

  const submit = async () => {
    if (pending || authority === 'starting' || authority === 'failed_closed' ||
        (authority === 'configured' && ownerPassword === '')) return;
    const utcUnixSeconds = Math.floor(Date.now() / 1_000);
    if (!Number.isSafeInteger(utcUnixSeconds) || utcUnixSeconds < 946_684_800 ||
        utcUnixSeconds > 7_258_118_399) {
      setFailure('This browser clock is outside the supported years 2000–2199.');
      return;
    }
    const operation: PendingOperation = {
      clientRequestId: createClientRequestId(),
      startedAtMs: performance.now(),
    };
    setPending(operation);
    setMessage('Submitting browser time…');
    setFailure(undefined);
    try {
      const accepted = await synchronizeManualTime({
        utc_unix_seconds: utcUnixSeconds,
        client_request_id: operation.clientRequestId,
        ...(ownerPassword === '' ? {} : { owner_password: ownerPassword }),
      });
      if (accepted.client_request_id !== operation.clientRequestId) {
        throw new Error('The device returned a mismatched time-synchronization receipt.');
      }
      setPending({ ...operation, requestId: accepted.request_id });
      setMessage('Accepted by Web. Waiting for the station task…');
    } catch (reason) {
      if (reason instanceof ManualTimeMutationError) {
        setPending(undefined);
        setMessage(undefined);
      }
      setFailure(requestFailureText(reason));
    } finally {
      setOwnerPassword('');
    }
  };

  const elapsedSeconds = Math.max(0, Math.floor((nowMs - snapshotReceivedAt.current) / 1_000));
  const disabled = pending !== undefined || authority === 'starting' || authority === 'failed_closed' ||
    authority === undefined || (authority === 'configured' && ownerPassword === '');

  return <section class="d-card d-card-border grid gap-4 bg-base-200 p-5" aria-labelledby="manual-time-title">
    <div>
      <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">System time</p>
      <h3 id="manual-time-title">Wall clock</h3>
      <p>Current device time in <strong>{time?.time_zone ?? 'the configured time zone'}</strong>.</p>
    </div>
    <div class="d-alert d-alert-soft d-alert-info grid gap-1" aria-live="polite">
      <strong>{formattedTime(time, elapsedSeconds)}</strong>
      <span>{time?.validity === 'valid'
        ? `Source: ${timeSourceLabel(time.source)}` : 'Not synchronized'}</span>
    </div>
    {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">System password
      <PasswordInput value={ownerPassword} onValue={setOwnerPassword} maxLength={64}
        autoComplete="current-password" required disabled={pending !== undefined} />
    </label>}
    <button class="d-btn d-btn-soft" type="button" onClick={() => void submit()} disabled={disabled}>
      {pending ? 'Synchronizing…' : 'Synchronize from this browser'}
    </button>
    {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
    {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
  </section>;
}
