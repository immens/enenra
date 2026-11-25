import { useEffect, useRef, useState } from 'preact/hooks';

import {
  fetchManualTimeOperation, ManualTimeMutationError, synchronizeManualTime,
} from './api';
import { PasswordInput } from './PasswordInput';
import { operationObservationMessage, useObservedOperation, type OperationProgress } from './useObservedOperation';
import { manualTimeStatusLabel, timeSourceLabel } from './presentation';
import type {
  ManualTimeOperationResponse, SystemHealthResponse, SystemTimeResponse,
} from './types';

interface ManualTimeSyncFormProps {
  time?: SystemTimeResponse;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onTimeChanged: () => Promise<void>;
}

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

const operationFeedback = (
  progress: OperationProgress<ManualTimeOperationResponse>,
): { message?: string; failure?: string } | undefined => {
  switch (progress.kind) {
    case 'submitting': return { message: 'Submitting browser time…' };
    case 'active': return {
      message: progress.observation.state === 'running'
        ? 'Updating the system clock…' : 'Synchronization accepted. Waiting for the station…',
    };
    case 'complete': return terminalText(progress.observation);
    case 'unconfirmed': return { failure: 'The station did not confirm the operation in time. Refresh system diagnostics.' };
    case 'rejected': return { failure: requestFailureText(progress.reason) };
    default: return { message: operationObservationMessage(progress.kind) };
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
  const [failure, setFailure] = useState<string>();
  const command = useObservedOperation(
    async (signal) => (await fetchManualTimeOperation(signal)).value,
    (operation) => activeState(operation.state),
    500,
  );
  const feedback = operationFeedback(command.progress);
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
    const { kind } = command.progress;
    if (kind !== 'complete' && kind !== 'unconfirmed') return;
    let stopped = false;
    void refresh.current().catch(() => {
      if (!stopped && kind === 'complete') {
        setFailure('The operation completed, but the current system-time view could not be refreshed.');
      }
    });
    return () => { stopped = true; };
  }, [command.progress]);

  const authorizationReady = authority === 'open' || (authority === 'configured' && ownerPassword !== '');
  const submit = async () => {
    if (command.busy || !authorizationReady) return;
    setFailure(undefined);
    command.reset();
    const utcUnixSeconds = Math.floor(Date.now() / 1_000);
    if (!Number.isSafeInteger(utcUnixSeconds) || utcUnixSeconds < 946_684_800 ||
        utcUnixSeconds > 7_258_118_399) {
      setFailure('This browser clock is outside the supported years 2000–2199.');
      return;
    }
    await command.start((clientRequestId, signal) => synchronizeManualTime({
      utc_unix_seconds: utcUnixSeconds,
      client_request_id: clientRequestId,
      ...(ownerPassword === '' ? {} : { owner_password: ownerPassword }),
    }, signal), (reason) => reason instanceof ManualTimeMutationError);
    setOwnerPassword('');
  };

  const elapsedSeconds = Math.max(0, Math.floor((nowMs - snapshotReceivedAt.current) / 1_000));
  const disabled = command.busy || !authorizationReady;
  const message = feedback?.message;
  const shownFailure = feedback?.failure ?? failure;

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
        autoComplete="current-password" required disabled={command.busy} />
    </label>}
    <button class="d-btn d-btn-soft" type="button" onClick={() => void submit()} disabled={disabled}>
      {command.busy ? 'Synchronizing…' : 'Synchronize from this browser'}
    </button>
    {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
    {shownFailure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{shownFailure}</div>}
  </section>;
}
