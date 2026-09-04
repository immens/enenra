import { useEffect, useRef, useState } from 'preact/hooks';

import {
  fetchInventoryControlOperation, InventoryControlMutationError, mutateInventoryControl,
} from './api';
import { createClientRequestId } from './clientRequestId';
import { PasswordInput } from './PasswordInput';
import { identifierLabel } from './presentation';
import type {
  InventoryControlCommand, InventoryControlOperationResponse, InventoryDiagnosticsResponse,
  SystemHealthResponse,
} from './types';

interface InventoryControlPanelProps {
  inventory: InventoryDiagnosticsResponse;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onInventoryRefresh: () => Promise<InventoryDiagnosticsResponse | undefined>;
}

interface PendingInventoryOperation {
  command: InventoryControlCommand;
  clientRequestId: number;
  requestId?: number;
  expectedGeneration: number;
  startedAtMs: number;
}

const pendingOperationKey = 'enenra.inventory.pending-operation';
const submissionResponseTimeoutMs = 3_000;
const operationPollTimeoutMs = 2_000;
const operationRegistrationTimeoutMs = 15_000;

const safePositiveInteger = (value: number) => Number.isSafeInteger(value) && value > 0;

const readPendingOperation = (): PendingInventoryOperation | undefined => {
  try {
    const value = window.sessionStorage.getItem(pendingOperationKey);
    if (value === null) return undefined;
    const [command, clientText, requestText, generationText, startedText, ...extra] = value.split(':');
    const clientRequestId = Number(clientText);
    const requestId = requestText === '' ? undefined : Number(requestText);
    const expectedGeneration = Number(generationText);
    const startedAtMs = Number(startedText);
    if ((command !== 'rescan' && command !== 'accept' && command !== 'reject') ||
        extra.length !== 0 || !safePositiveInteger(clientRequestId) ||
        (requestId !== undefined && !safePositiveInteger(requestId)) ||
        !safePositiveInteger(expectedGeneration) || !safePositiveInteger(startedAtMs)) {
      window.sessionStorage.removeItem(pendingOperationKey);
      return undefined;
    }
    return { command, clientRequestId, requestId, expectedGeneration, startedAtMs };
  } catch {
    return undefined;
  }
};

const writePendingOperation = (operation: PendingInventoryOperation) => {
  try {
    window.sessionStorage.setItem(
      pendingOperationKey,
      `${operation.command}:${operation.clientRequestId}:${operation.requestId ?? ''}:` +
      `${operation.expectedGeneration}:${operation.startedAtMs}`,
    );
  } catch {
    // Correlation survives in the live page when browser storage is unavailable.
  }
};

const clearPendingOperation = () => {
  try {
    window.sessionStorage.removeItem(pendingOperationKey);
  } catch {
    // Browser storage is only a restart/reload recovery aid.
  }
};

const requestFailureText = (reason: unknown) => {
  if (!(reason instanceof InventoryControlMutationError)) {
    return 'The inventory request could not be submitted.';
  }
  switch (reason.statusCode) {
    case 400: return 'The inventory request was malformed. Refresh and try again.';
    case 401: return 'The system password is incorrect.';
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
    case 'accept': return 'Proposal accepted. The complete inventory will be saved, then Enenra will restart.';
    case 'reject': return 'Current inventory kept. Enenra will restart and restore the accepted topology.';
  }
};

interface ObserverResetRecovery {
  complete: boolean;
  failure?: string;
  message: string;
}

const recoverAfterObserverReset = (
  operation: PendingInventoryOperation, current: InventoryDiagnosticsResponse,
): ObserverResetRecovery => {
  const currentGeneration = current.repository?.generation;
  const control = current.control;
  if (currentGeneration === undefined || currentGeneration === null || control === null) {
    return { complete: false, message: 'Enenra restarted. Waiting for authoritative inventory…' };
  }
  if (operation.command === 'accept') {
    if (currentGeneration > operation.expectedGeneration) {
      return { complete: true, message: acceptedText('accept') };
    }
    return {
      complete: true,
      failure: 'Enenra restarted before proposal acceptance could be confirmed. Review the authoritative inventory.',
      message: '',
    };
  }
  if (operation.command === 'reject') {
    if (currentGeneration === operation.expectedGeneration && control.state === 'idle' && !control.has_proposal) {
      return { complete: true, message: acceptedText('reject') };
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
  inventory, authority, onInventoryRefresh,
}: InventoryControlPanelProps) {
  const [password, setPassword] = useState('');
  const [pending, setPending] = useState<PendingInventoryOperation | undefined>(readPendingOperation);
  const [submitting, setSubmitting] = useState(false);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();
  const [watchingRescan, setWatchingRescan] = useState(false);
  const refresh = useRef(onInventoryRefresh);
  const rescanWatchStarted = useRef(0);
  const rescanWatchCapturedMs = useRef(0);
  const submissionRequest = useRef<{ clientRequestId: number; controller: AbortController }>();
  refresh.current = onInventoryRefresh;

  const generation = inventory.repository?.generation ?? undefined;
  const controlState = inventory.control?.state;
  const proposalReady = inventory.control?.has_proposal === true &&
    controlState === 'awaiting_rescan_decision';
  const busy = submitting || pending !== undefined || watchingRescan;
  const authorizationReady = authority === 'open' || (authority === 'configured' && password !== '');
  const canRescan = generation !== undefined && controlState === 'idle' && !busy && authorizationReady;

  useEffect(() => {
    if (pending === undefined) return;
    let stopped = false;
    let timer = 0;
    let requestTimeout = 0;
    let request: AbortController | undefined;
    const poll = async () => {
      request = new AbortController();
      requestTimeout = window.setTimeout(() => request?.abort(), operationPollTimeoutMs);
      try {
        const update = await fetchInventoryControlOperation(request.signal);
        const current = update.value;
        if (!current || current.client_request_id !== pending.clientRequestId) {
          if (pending.requestId !== undefined) {
            const authoritative = await refresh.current();
            if (authoritative === undefined) {
              setMessage('Enenra restarted. Waiting for authoritative inventory…');
              return;
            }
            const recovered = recoverAfterObserverReset(pending, authoritative);
            setMessage(recovered.message || undefined);
            setFailure(recovered.failure);
            if (!recovered.complete) return;
            clearPendingOperation();
            setPending(undefined);
            setSubmitting(false);
            return;
          }
          if (Date.now() - pending.startedAtMs >= operationRegistrationTimeoutMs) {
            clearPendingOperation();
            setPending(undefined);
            setSubmitting(false);
            setFailure('The submitted inventory operation was not observed. Refresh and review the current inventory.');
          }
          return;
        }
        if (pending.requestId !== undefined && current.request_id !== pending.requestId) {
          clearPendingOperation();
          setPending(undefined);
          setSubmitting(false);
          setFailure('The submitted inventory operation was replaced by another request.');
          return;
        }
        if (submissionRequest.current?.clientRequestId === pending.clientRequestId) {
          submissionRequest.current.controller.abort();
          submissionRequest.current = undefined;
        }
        if (pending.requestId === undefined) {
          const identified = { ...pending, requestId: current.request_id };
          writePendingOperation(identified);
          setPending(identified);
        }
        setSubmitting(false);
        setFailure(undefined);
        if (current.state === 'queued') {
          setMessage('Request accepted by Web and queued for the station task…');
          return;
        }
        setPending(undefined);
        if (current.state === 'accepted') {
          setMessage(acceptedText(current.command));
          if (current.command === 'rescan') {
            rescanWatchStarted.current = Date.now();
            rescanWatchCapturedMs.current = inventory.captured_ms ?? 0;
            setWatchingRescan(true);
          } else {
            clearPendingOperation();
          }
          void refresh.current();
        } else {
          clearPendingOperation();
          setMessage(undefined);
          setFailure(operationFailureText(current));
          void refresh.current();
        }
      } catch {
        if (!request.signal.aborted) {
          setMessage('Contact with Enenra was interrupted. This panel will keep checking…');
        }
      } finally {
        window.clearTimeout(requestTimeout);
        request = undefined;
        if (!stopped && pending !== undefined) timer = window.setTimeout(poll, 500);
      }
    };
    void poll();
    return () => {
      stopped = true;
      window.clearTimeout(timer);
      window.clearTimeout(requestTimeout);
      request?.abort();
    };
  }, [pending]);

  useEffect(() => {
    if (!watchingRescan) return;
    if (proposalReady) {
      clearPendingOperation();
      setWatchingRescan(false);
      setMessage('Rescan complete. Review the full proposal, then accept it or keep the current inventory.');
      return;
    }
    if (controlState === 'restart_required') {
      clearPendingOperation();
      setWatchingRescan(false);
      setMessage('Rescan found no inventory change. Enenra is restarting the sensor topology.');
      return;
    }
    if (rescanWatchCapturedMs.current > 0 &&
        inventory.captured_ms !== null &&
        inventory.captured_ms < rescanWatchCapturedMs.current &&
        controlState === 'idle' && inventory.control?.has_proposal === false) {
      clearPendingOperation();
      setWatchingRescan(false);
      setMessage('Rescan found no inventory change. The accepted inventory remains unchanged.');
      return;
    }
    let stopped = false;
    let timer = 0;
    const poll = async () => {
      await refresh.current();
      if (stopped) return;
      if (Date.now() - rescanWatchStarted.current >= 30_000) {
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
    };
  }, [controlState, inventory.captured_ms, proposalReady, watchingRescan]);

  const submit = async (command: InventoryControlCommand) => {
    if (generation === undefined || busy) return;
    const operation: PendingInventoryOperation = {
      command,
      clientRequestId: createClientRequestId(),
      expectedGeneration: generation,
      startedAtMs: Date.now(),
    };
    writePendingOperation(operation);
    setPending(operation);
    setSubmitting(true);
    setWatchingRescan(false);
    setMessage('Submitting inventory operation…');
    setFailure(undefined);
    const controller = new AbortController();
    submissionRequest.current = { clientRequestId: operation.clientRequestId, controller };
    const timeout = window.setTimeout(() => controller.abort(), submissionResponseTimeoutMs);
    try {
      const accepted = await mutateInventoryControl(command, {
        expected_generation: operation.expectedGeneration,
        client_request_id: operation.clientRequestId,
        ...(password === '' ? {} : { owner_password: password }),
      }, controller.signal);
      if (submissionRequest.current?.clientRequestId !== operation.clientRequestId) return;
      if (accepted.client_request_id !== operation.clientRequestId) {
        throw new Error('The device returned a mismatched inventory-operation receipt.');
      }
      const identified = { ...operation, requestId: accepted.request_id };
      writePendingOperation(identified);
      setPending(identified);
      setMessage('Accepted by Web. Waiting for the station task…');
    } catch (reason) {
      if (submissionRequest.current?.clientRequestId !== operation.clientRequestId) return;
      setSubmitting(false);
      if (reason instanceof InventoryControlMutationError) {
        clearPendingOperation();
        setPending(undefined);
        setMessage(undefined);
        setFailure(requestFailureText(reason));
      } else {
        setMessage('The submission response was interrupted. Checking the device for this operation…');
      }
    } finally {
      window.clearTimeout(timeout);
      if (submissionRequest.current?.clientRequestId === operation.clientRequestId) {
        submissionRequest.current = undefined;
      }
      setPassword('');
    }
  };

  return <section class="grid gap-4 border-t border-base-300 bg-base-300 p-5" aria-label="Inventory controls">
    <div>
      <strong>Inventory control</strong>
      <p>A rescan pauses measurements and rebuilds the complete observed set. Nothing becomes authoritative until you explicitly accept the proposal.</p>
    </div>
    {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">
      System password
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
