import { useEffect, useRef, useState } from 'preact/hooks';

import {
  fetchInventoryControlOperation, MutationHttpError, mutateInventoryControl,
} from './api';
import { PasswordInput, useDevicePassword } from './PasswordInput';
import { startVisiblePoll } from './visiblePoll';
import { identifierLabel } from './presentation';
import { type RetainedReceipt, useRetainedOperation } from './useRetainedOperation';
import type {
  InventoryControlCommand, InventoryControlOperationResponse, InventoryDiagnosticsResponse,
  SystemHealthResponse,
} from './types';

interface InventoryControlPanelProps {
  inventory: InventoryDiagnosticsResponse;
  uptimeMs?: number;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onInventoryRefresh: (signal?: AbortSignal) => Promise<InventoryDiagnosticsResponse | undefined>;
}

interface InventoryOperation {
  command: InventoryControlCommand;
  expectedGeneration: number;
  previousCaptureMs?: number;
}

const pendingOperationKey = 'enenra.inventory.pending-operation';
const rescanPollTimeoutMs = 2_000;

const safePositiveInteger = (value: number) => Number.isSafeInteger(value) && value > 0;

const readPendingOperation = (): RetainedReceipt<InventoryOperation> | undefined => {
  try {
    const value = window.sessionStorage.getItem(pendingOperationKey);
    if (value === null) return undefined;
    const [command, clientText, requestText, generationText, captureText] = value.split(':');
    const clientRequestId = Number(clientText);
    const requestId = requestText === '' ? undefined : Number(requestText);
    const expectedGeneration = Number(generationText);
    const previousCaptureMs = captureText ? Number(captureText) : undefined;
    if ((command !== 'rescan' && command !== 'accept' && command !== 'reject') ||
        !safePositiveInteger(clientRequestId) ||
        (requestId !== undefined && !safePositiveInteger(requestId)) ||
        !safePositiveInteger(expectedGeneration) ||
        (previousCaptureMs !== undefined && !safePositiveInteger(previousCaptureMs))) {
      savePendingOperation();
      return undefined;
    }
    return { context: { command, expectedGeneration, previousCaptureMs }, clientRequestId, requestId };
  } catch {
    return undefined;
  }
};

const savePendingOperation = (receipt?: RetainedReceipt<InventoryOperation>) => {
  try {
    if (receipt) {
      const { context, clientRequestId, requestId } = receipt;
      window.sessionStorage.setItem(pendingOperationKey,
        `${context.command}:${clientRequestId}:${requestId ?? ''}:${context.expectedGeneration}:${context.previousCaptureMs ?? ''}`);
    } else {
      window.sessionStorage.removeItem(pendingOperationKey);
    }
  } catch {
    // Browser storage is only a restart/reload recovery aid.
  }
};

const requestFailureText = (reason: unknown) => {
  if (!(reason instanceof MutationHttpError)) {
    return 'The inventory request could not be submitted.';
  }
  switch (reason.statusCode) {
    case 400: return 'The inventory request was malformed. Refresh and try again.';
    case 401: return 'The device password is incorrect.';
    case 409: return 'Another inventory operation is already in progress.';
    case 429: return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503: return 'Inventory control is temporarily unavailable. Review system health.';
    default: return `The inventory request failed (HTTP ${reason.statusCode}).`;
  }
};

const operationFailureText = (operation: InventoryControlOperationResponse) => {
  switch (operation.status) {
    case 'generation_conflict':
      return 'The accepted inventory changed since this panel was loaded. Refresh and try again.';
    case 'invalid_state':
      return 'This action is no longer valid for the current inventory state. Refresh the panel.';
    case 'no_authoritative_inventory':
      return 'No authoritative inventory is available. Review system health.';
    default:
      return `The station rejected this inventory operation (${identifierLabel(operation.status)}).`;
  }
};

const acceptedText = (command: InventoryControlCommand) => {
  switch (command) {
    case 'rescan': return 'Rescan started. Measurements pause while the complete hardware set is rebuilt.';
    case 'accept': return 'Saving the proposal. Waiting for Enenra to confirm the inventory.';
    case 'reject': return 'Current inventory kept. Measurements continue.';
  }
};

interface ObserverResetRecovery {
  complete: boolean;
  failure?: string;
  message: string;
}

const recoverAfterObserverReset = (
  operation: InventoryOperation, current: InventoryDiagnosticsResponse,
): ObserverResetRecovery => {
  const currentGeneration = current.repository?.generation;
  const control = current.control;
  const load = current.repository?.load;
  if (load === 'storage_error' || load === 'corrupt' || load === 'incompatible') {
    return {
      complete: true,
      failure: 'Enenra restarted, but the accepted inventory could not be read. Review storage diagnostics.',
      message: '',
    };
  }
  if (currentGeneration === undefined || currentGeneration === null || control === null) {
    return { complete: false, message: 'Enenra restarted. Waiting for authoritative inventory…' };
  }
  if (operation.command === 'accept') {
    if (currentGeneration > operation.expectedGeneration) {
      return { complete: true, message: 'The complete inventory was saved and Enenra restarted.' };
    }
    return {
      complete: true,
      failure: 'Enenra restarted before proposal acceptance could be confirmed. Review the authoritative inventory.',
      message: '',
    };
  }
  if (operation.command === 'reject') {
    if (currentGeneration === operation.expectedGeneration && control.state === 'idle' && !control.has_proposal) {
      return { complete: true, message: 'Enenra restarted with the accepted inventory unchanged.' };
    }
    return {
      complete: true,
      failure: 'Enenra restarted, but the accepted inventory no longer matches the rejected proposal base. Review diagnostics.',
      message: '',
    };
  }
  if (currentGeneration === operation.expectedGeneration &&
      control.state === 'awaiting_rescan_decision' && control.has_proposal) {
    return {
      complete: true,
      message: 'Rescan complete. Review the full proposal, then accept it or keep the current inventory.',
    };
  }
  if (currentGeneration === operation.expectedGeneration && control.state === 'idle' && !control.has_proposal) {
    return {
      complete: true,
      message: 'Enenra restarted with no pending proposal. The accepted inventory remains unchanged; review current discovery.',
    };
  }
  return {
    complete: true,
    failure: 'Enenra restarted before the rescan outcome could be reconciled. Review the authoritative inventory.',
    message: '',
  };
};

export function InventoryControlPanel({
  inventory, authority, uptimeMs, onInventoryRefresh,
}: InventoryControlPanelProps) {
  const [password, setPassword] = useDevicePassword(authority);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();
  const [watchingRescan, setWatchingRescan] = useState(false);
  const refresh = useRef(onInventoryRefresh);
  const rescanWatchStarted = useRef(0);
  const rescanWatchCapturedMs = useRef(0);
  refresh.current = onInventoryRefresh;

  const pending = useRetainedOperation({
    load: readPendingOperation,
    save: savePendingOperation,
    intervalMs: 500,
    timeoutMs: 15_000,
    read: async (signal) => (await fetchInventoryControlOperation(signal)).value,
    submitted: (event) => {
      setPassword('');
      if (event.kind === 'rejected') {
        setMessage(undefined);
        setFailure(requestFailureText(event.reason));
      } else {
        setMessage(event.kind === 'accepted'
          ? 'Accepted by Web. Waiting for the station task…'
          : 'The submission response was interrupted. Checking the device for this operation…');
      }
    },
    observe: async (event, { context }, signal) => {
      switch (event.kind) {
        case 'waiting':
          return;
        case 'missing': {
          const authoritative = await refresh.current(signal);
          if (signal.aborted) return;
          if (!authoritative) {
            setMessage('Enenra restarted. Waiting for authoritative inventory…');
            return;
          }
          const recovered = recoverAfterObserverReset(context, authoritative);
          setMessage(recovered.message || undefined);
          setFailure(recovered.failure);
          return recovered.complete ? 'done' : undefined;
        }
        case 'interrupted':
          setMessage('Contact with Enenra was interrupted. This panel will keep checking…');
          return;
        case 'replaced':
          setFailure('The submitted inventory operation was replaced by another request.');
          return 'done';
        case 'timeout':
          setMessage(undefined);
          setFailure('The inventory operation could not be confirmed. Refresh and review the current inventory.');
          return 'done';
        case 'matching': {
          setPassword('');
          setFailure(undefined);
          const current = event.value;
          if (current.state === 'queued') {
            setMessage('Request accepted by Web and queued for the station task…');
            return;
          }
          if (current.state === 'accepted') {
            setMessage(acceptedText(current.command));
            if (current.command === 'rescan') {
              rescanWatchStarted.current = performance.now();
              rescanWatchCapturedMs.current = context.previousCaptureMs ?? 0;
              setWatchingRescan(true);
              return 'retain';
            }
            if (current.command === 'reject') {
              const latest = await refresh.current(signal);
              if (signal.aborted) return;
              if (latest?.repository?.generation === context.expectedGeneration &&
                  latest.control?.state === 'idle' && !latest.control.has_proposal) return 'done';
              setMessage('Checking the current inventory…');
              return;
            }
            if (current.command === 'accept') {
              const latest = await refresh.current(signal);
              if (signal.aborted) return;
              if (latest?.control?.state === 'awaiting_rescan_decision' &&
                  latest.control.last_status !== 'ok' &&
                  (latest.captured_ms ?? 0) > (context.previousCaptureMs ?? 0)) {
                setMessage(undefined);
                setFailure('Enenra could not save the proposal. The accepted inventory is unchanged.');
                return 'done';
              }
            }
            return;
          }
          setMessage(undefined);
          setFailure(operationFailureText(current));
          void refresh.current();
          return 'done';
        }
      }
    },
  });
  const generation = inventory.repository?.generation ?? undefined;
  const controlState = inventory.control?.state;
  const proposalId = inventory.control?.proposal_id;
  const proposalReady = inventory.control?.has_proposal === true && !!proposalId &&
    controlState === 'awaiting_rescan_decision';
  const busy = pending.busy || watchingRescan;
  const authorizationReady = authority === 'open' || (authority === 'configured' && password !== '');
  const canRescan = generation !== undefined && controlState === 'idle' && !busy && authorizationReady;

  const expiresMs = inventory.control?.expires_ms;
  useEffect(() => {
    if (!proposalReady || !expiresMs) return;
    const remaining = expiresMs - Math.max(uptimeMs ?? 0, inventory.captured_ms ?? 0);
    const deadline = performance.now() + Math.max(0, remaining) + 500;
    let attempts = 0;
    const poll = startVisiblePoll(async (signal) => {
      const delay = deadline - performance.now();
      if (delay > 0) return delay;
      const updated = await refresh.current(signal);
      if (signal.aborted) return;
      if (updated?.control?.state === 'idle') {
        setMessage('No pending proposal. The accepted inventory is in use.');
        return;
      }
      if (updated && updated.control?.proposal_id !== proposalId) return;
      if (++attempts < 4) return 1_500;
      setFailure('Could not confirm proposal expiry. Refresh diagnostics before deciding.');
    }, { abortWhenHidden: true });
    return poll.stop;
  }, [proposalId, expiresMs, proposalReady, uptimeMs, inventory.captured_ms]);

  useEffect(() => {
    if (!watchingRescan) return;
    if (proposalReady) {
      savePendingOperation();
      setWatchingRescan(false);
      setMessage('Rescan complete. Review the full proposal, then accept it or keep the current inventory.');
      return;
    }
    if (controlState === 'restart_required') {
      savePendingOperation();
      setWatchingRescan(false);
      setMessage('Enenra needs to restart. Check the inventory after it reconnects.');
      return;
    }
    if (inventory.captured_ms !== null &&
        inventory.captured_ms > rescanWatchCapturedMs.current &&
        inventory.control?.last_status === 'unchanged' &&
        controlState === 'idle' && inventory.control?.has_proposal === false) {
      savePendingOperation();
      setWatchingRescan(false);
      setMessage('Rescan found no inventory change. The accepted inventory remains unchanged.');
      return;
    }
    let stopped = false;
    let timer = 0;
    let request: AbortController | undefined;
    let requestTimeout = 0;
    const poll = async () => {
      request = new AbortController();
      requestTimeout = window.setTimeout(() => request?.abort(), rescanPollTimeoutMs);
      await refresh.current(request.signal);
      window.clearTimeout(requestTimeout);
      request = undefined;
      if (stopped) return;
      if (performance.now() - rescanWatchStarted.current >= 30_000) {
        savePendingOperation();
        setWatchingRescan(false);
        setMessage(undefined);
        setFailure('The rescan did not reach a visible terminal state. Refresh and review diagnostics.');
        return;
      }
      timer = window.setTimeout(poll, 750);
    };
    timer = window.setTimeout(poll, 750);
    return () => {
      stopped = true;
      window.clearTimeout(timer);
      window.clearTimeout(requestTimeout);
      request?.abort();
    };
  }, [controlState, inventory.captured_ms, proposalReady, watchingRescan]);

  const submit = (command: InventoryControlCommand) => {
    if (generation === undefined || busy) return;
    setMessage('Submitting inventory operation…');
    setFailure(undefined);
    return pending.start({ command, expectedGeneration: generation,
      previousCaptureMs: inventory.captured_ms || undefined }, (clientRequestId, signal) =>
      mutateInventoryControl(command, {
        expected_generation: generation,
        ...(command === 'rescan' ? {} : { proposal_id: proposalId }),
        client_request_id: clientRequestId,
        ...(password === '' ? {} : { owner_password: password }),
      }, signal), (reason) => reason instanceof MutationHttpError);
  };

  return <section class="grid gap-4 border-t border-base-300 bg-base-300 p-5" aria-label="Inventory controls">
    <div>
      <strong>Inventory control</strong>
      <p>Measurements pause during the scan. Matched sensors resume while you review any changes.</p>
    </div>
    {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">
      Device password
      <PasswordInput value={password} maxLength={64} autoComplete="current-password"
        disabled={busy} onValue={setPassword}
        onEdit={() => { setMessage(undefined); setFailure(undefined); }} />
    </label>}
    <div class="flex flex-wrap gap-2">
      <button class="d-btn d-btn-soft" type="button" disabled={!canRescan} onClick={() => void submit('rescan')}>
        Rescan hardware
      </button>
      {proposalReady && <>
        <button class="d-btn d-btn-warning" type="button" disabled={busy || !authorizationReady}
          onClick={() => void submit('accept')}>Accept complete proposal</button>
        <button class="d-btn d-btn-ghost" type="button" disabled={busy || !authorizationReady}
          onClick={() => void submit('reject')}>Keep accepted inventory</button>
      </>}
    </div>
    {(authority === 'failed_closed' || authority === 'starting' || authority === undefined) &&
      <small class="mt-3 block text-sm leading-snug text-base-content/60">Inventory changes are disabled until system authorization is available.</small>}
    {generation === undefined && <small class="mt-3 block text-sm leading-snug text-base-content/60">
      Controls require a valid authoritative inventory generation.
    </small>}
    {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
    {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
  </section>;
}
