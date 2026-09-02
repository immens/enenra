import { useEffect, useRef, useState } from 'preact/hooks';

import { MaintenanceMutationError, mutateMaintenance } from './api';
import { createClientRequestId } from './clientRequestId';
import { PasswordInput } from './PasswordInput';
import {
  identifierLabel, maintenanceStateLabel, maintenanceSubmissionStateLabel,
} from './presentation';
import type {
  MaintenanceDeviceDiagnostic, MaintenanceDiagnosticsResponse, MaintenanceOperation,
  MaintenanceSubmissionState, SystemHealthResponse,
} from './types';

interface MaintenancePanelProps {
  maintenance?: MaintenanceDiagnosticsResponse;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onMaintenanceRefresh: () => Promise<MaintenanceDiagnosticsResponse | undefined>;
}

interface PendingOperation {
  clientRequestId: number;
  requestId?: number;
  instance: string;
  operation: MaintenanceOperation;
}

const activeState = (state?: MaintenanceSubmissionState) => state === 'queued' || state === 'accepted' ||
  state === 'running';

const operationLabel = (operation: MaintenanceOperation) => {
  switch (operation) {
    case 'fan_cleaning': return 'Clean fan';
  }
};

const operationDescription = (operation: MaintenanceOperation) => {
  switch (operation) {
    case 'fan_cleaning':
      return 'Runs the SPS30 manufacturer cleaning cycle for about 10 seconds. Particle measurements pause and resume only after a fresh validated sample.';
  }
};

const requestFailureText = (reason: unknown) => {
  if (!(reason instanceof MaintenanceMutationError)) {
    return 'The submission response was interrupted. This panel will check the device.';
  }
  switch (reason.statusCode) {
    case 400: return 'The maintenance request was malformed. Refresh and try again.';
    case 401: return 'The system password is incorrect.';
    case 409: return 'Another maintenance operation is already in progress.';
    case 429: return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503: return 'Maintenance control is temporarily unavailable. Review system health.';
    default: return `The maintenance request failed (HTTP ${reason.statusCode}).`;
  }
};

const terminalText = (snapshot: MaintenanceDiagnosticsResponse) => {
  const control = snapshot.control;
  switch (control.state) {
    case 'succeeded': return { message: 'Fan cleaning completed and a fresh particle sample was accepted.' };
    case 'failed':
      return { failure: `Fan cleaning failed: ${identifierLabel(control.result.status)}.` };
    case 'busy': return { failure: 'Another maintenance operation is already in progress.' };
    case 'unavailable':
      return { failure: `The operation is not available now: ${identifierLabel(control.result.status)}.` };
    default: return undefined;
  }
};

const deviceContext = (device: MaintenanceDeviceDiagnostic) =>
  `${identifierLabel(device.family)} · I²C${device.bus} · 0x${device.address.toString(16).padStart(2, '0')}`;

export function MaintenancePanel({
  maintenance, authority, onMaintenanceRefresh,
}: MaintenancePanelProps) {
  const [password, setPassword] = useState('');
  const [pending, setPending] = useState<PendingOperation>();
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();
  const refresh = useRef(onMaintenanceRefresh);
  refresh.current = onMaintenanceRefresh;

  const serverBusy = activeState(maintenance?.control.state);
  const authorizationReady = authority === 'open' || (authority === 'configured' && password !== '');

  useEffect(() => {
    if (!pending) return;
    let stopped = false;
    let timer = 0;
    const poll = async () => {
      let current: MaintenanceDiagnosticsResponse | undefined;
      try {
        current = await refresh.current();
      } catch {
        if (stopped) return;
        setMessage('The diagnostics read was interrupted. Retrying…');
        timer = window.setTimeout(poll, 1_500);
        return;
      }
      if (stopped) return;
      if (!current || current.control.client_request_id !== pending.clientRequestId ||
          (pending.requestId !== undefined && current.control.request_id !== pending.requestId)) {
        setMessage('Waiting for the station to register this operation…');
        timer = window.setTimeout(poll, 750);
        return;
      }
      if (activeState(current.control.state)) {
        setMessage(current.control.state === 'running'
          ? 'Fan cleaning is running. Particle measurements are temporarily paused.'
          : 'Maintenance accepted. Waiting for the driver…');
        timer = window.setTimeout(poll, 750);
        return;
      }
      const terminal = terminalText(current);
      setMessage(terminal?.message);
      setFailure(terminal?.failure);
      setPending(undefined);
    };
    void poll();
    return () => {
      stopped = true;
      window.clearTimeout(timer);
    };
  }, [pending]);

  const submit = async (device: MaintenanceDeviceDiagnostic, operation: MaintenanceOperation) => {
    if (pending || serverBusy || !device.maintenance.available || !authorizationReady) return;
    if (!window.confirm(
      `Run ${operationLabel(operation).toLowerCase()} on ${device.model}? ` +
      'Particle measurements will pause for about 10 seconds.',
    )) return;

    const candidate: PendingOperation = {
      clientRequestId: createClientRequestId(),
      instance: device.instance,
      operation,
    };
    setPending(candidate);
    setMessage('Submitting maintenance operation…');
    setFailure(undefined);
    try {
      const accepted = await mutateMaintenance({
        instance: device.instance,
        operation,
        client_request_id: candidate.clientRequestId,
        ...(password === '' ? {} : { owner_password: password }),
      });
      if (accepted.client_request_id !== candidate.clientRequestId) {
        throw new Error('The device returned a mismatched maintenance receipt.');
      }
      setPending({ ...candidate, requestId: accepted.request_id });
      setMessage('Accepted by Web. Waiting for the station task…');
    } catch (reason) {
      if (reason instanceof MaintenanceMutationError) {
        setPending(undefined);
        setMessage(undefined);
      }
      setFailure(requestFailureText(reason));
    } finally {
      setPassword('');
    }
  };

  const capableDevices = maintenance?.devices.filter((device) => device.operations.length !== 0) ?? [];
  return <article class="diagnostic-panel maintenance-panel">
    <div class="event-heading">
      <div><p class="eyebrow">Sensor maintenance</p><strong>
        {capableDevices.length} serviceable {capableDevices.length === 1 ? 'device' : 'devices'}
      </strong></div>
      <small>Explicit operations only</small>
    </div>
    {!maintenance && <div class="settings-empty">Reading maintenance capabilities…</div>}
    {maintenance?.state === 'startup' &&
      <div class="settings-empty">Maintenance diagnostics are not initialized yet.</div>}
    {maintenance?.state === 'ready' && capableDevices.length === 0 &&
      <div class="settings-empty">No enabled driver advertises a user maintenance operation.</div>}
    {capableDevices.map((device) => <section class="maintenance-record" key={device.instance}>
      <div>
        <strong>{device.model} · {device.instance}</strong>
        <small>{deviceContext(device)}</small>
      </div>
      <span class={`inventory-match ${device.maintenance.available ? 'matched' : 'pending'}`}>
        {device.maintenance.available ? 'Available' : maintenanceStateLabel(device.maintenance.state)}
      </span>
      {device.operations.map((operation) => <div class="maintenance-action" key={operation}>
        <p>{operationDescription(operation)}</p>
        <button type="button"
          disabled={!device.maintenance.available || serverBusy || pending !== undefined ||
            !authorizationReady}
          onClick={() => void submit(device, operation)}>{operationLabel(operation)}</button>
      </div>)}
    </section>)}
    {authority === 'configured' && capableDevices.length !== 0 && <label>
      System password
      <PasswordInput value={password} maxLength={64} autoComplete="current-password"
        disabled={pending !== undefined || serverBusy} onValue={setPassword}
        onEdit={() => { setMessage(undefined); setFailure(undefined); }} />
    </label>}
    {(authority === 'failed_closed' || authority === 'starting' || authority === undefined) &&
      <small class="diagnostic-note">Maintenance is disabled until system authorization is available.</small>}
    {!pending && serverBusy && <div class="inventory-control-result progress" role="status">
      A maintenance operation is already {' '}
      {maintenance ? maintenanceSubmissionStateLabel(maintenance.control.state).toLowerCase() : 'active'}.
    </div>}
    {message && <div class="inventory-control-result progress" role="status">{message}</div>}
    {failure && <div class="inventory-control-result error" role="alert">{failure}</div>}
  </article>;
}
