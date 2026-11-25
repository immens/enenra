import { useEffect, useRef, useState } from 'preact/hooks';

import { MaintenanceMutationError, mutateMaintenance } from './api';
import { createClientRequestId } from './clientRequestId';
import { PasswordInput } from './PasswordInput';
import {
  ascReferenceDescription, identifierLabel, maintenanceOperationLabel, maintenanceStateLabel, maintenanceSubmissionStateLabel,
} from './presentation';
import type {
  MaintenanceDeviceDiagnostic, MaintenanceDiagnosticsResponse, MaintenanceOperation,
  MaintenanceSubmissionState, SystemHealthResponse,
} from './types';
import { inventoryBadgeClass } from './ui';

interface MaintenancePanelProps {
  maintenance?: MaintenanceDiagnosticsResponse;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onMaintenanceRefresh: () => Promise<MaintenanceDiagnosticsResponse | undefined>;
}

interface PendingOperation {
  clientRequestId: number;
  requestId?: number;
  observationStartedAtMs?: number;
  instance: string;
  operation: MaintenanceOperation;
}

const submissionResponseTimeoutMs = 3_000;
const operationRegistrationTimeoutMs = 15_000;

const activeState = (state?: MaintenanceSubmissionState) => state === 'queued' || state === 'accepted' ||
  state === 'running';

const operationDescription = (operation: MaintenanceOperation) => {
  switch (operation) {
    case 'fan_cleaning':
      return 'Runs the SPS30 manufacturer cleaning cycle for about 10 seconds. Particle measurements pause and resume only after a fresh validated sample.';
    case 'set_automatic_self_calibration':
      return 'ASC learns from recurring exposure to the manufacturer reference conditions. Enabling it does not calibrate immediately; disabling it does not undo existing corrections. A changed setting is saved by the sensor, once.';
    case 'forced_recalibration':
      return 'Expert operation requiring laboratory-controlled, homogeneous, stable CO₂ and a trusted reference instrument or certified reference gas. Outdoor air alone is not a known reference. Maintain the reference conditions throughout preparation and calibration. The correction survives power loss. Active ASC may subsequently adjust it.';
    case 'factory_reset':
      return 'Erases this sensor’s settings and all ASC/FRC history. This is not undo for the last calibration, does not reset Enenra settings and cannot repair aging or damage.';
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
    case 'succeeded': return { message: control.operation === 'fan_cleaning'
      ? 'Fan cleaning completed and a fresh particle sample was accepted.'
      : `${control.operation ? maintenanceOperationLabel(control.operation) : 'Maintenance'} completed; a fresh sample was accepted. This confirms operation completion, not measurement accuracy.` };
    case 'failed':
      return { failure: `Maintenance failed: ${identifierLabel(control.result.status)}.${control.outcome_uncertain ? ' The command may have changed the sensor. Do not blindly repeat it; inspect the sensor state first.' : ''}` };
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
  const [feedbackFor, setFeedbackFor] = useState<{ instance: string; operation: MaintenanceOperation }>();
  const [expert, setExpert] = useState(false);
  const [references, setReferences] = useState<Record<string, string>>({});
  const [ascSelections, setAscSelections] = useState<Record<string, string>>({});
  const refresh = useRef(onMaintenanceRefresh);
  refresh.current = onMaintenanceRefresh;

  const serverBusy = activeState(maintenance?.control.state);
  const authorizationReady = authority === 'open' || (authority === 'configured' && password !== '');

  useEffect(() => {
    if (pending?.observationStartedAtMs === undefined) return;
    let stopped = false;
    let timer = 0;
    let lastObservedAtMs = pending.observationStartedAtMs;
    const poll = async () => {
      const current = await refresh.current().catch(() => undefined);
      if (stopped) return;
      if (!current || current.control.client_request_id !== pending.clientRequestId ||
          (pending.requestId !== undefined && current.control.request_id !== pending.requestId)) {
        if (performance.now() - lastObservedAtMs >= operationRegistrationTimeoutMs) {
          setPending(undefined);
          setMessage(undefined);
          setFailure('The station did not confirm the maintenance result. Inspect the sensor state before trying again.');
          return;
        }
        setMessage(current ? 'Waiting for the station to register this operation…' :
          'The diagnostics read was interrupted. Retrying…');
        timer = window.setTimeout(poll, 750);
        return;
      }
      lastObservedAtMs = performance.now();
      if (activeState(current.control.state)) {
        setMessage(current.control.state === 'running'
          ? 'Maintenance is running. Waiting for the command result and a fresh sample…'
          : current.control.operation === 'forced_recalibration'
            ? 'Preparing calibration. Keep the trusted reference conditions stable; ordinary measurements continue.'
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
    const isExpert = operation !== 'fan_cleaning';
    if (isExpert && !expert) return;
    setFeedbackFor({ instance: device.instance, operation });
    setMessage(undefined);
    setFailure(undefined);
    const text = operation === 'forced_recalibration' ? references[device.instance] ?? '' :
      operation === 'set_automatic_self_calibration' ? ascSelections[device.instance] ?? '' : '0';
    const value = Number(text);
    const calibration = device.automatic_calibration;
    if (isExpert && (text === '' || !Number.isInteger(value) ||
      (operation === 'forced_recalibration' &&
        (value < calibration.minimum_reference_ppm || value > calibration.maximum_reference_ppm)))) {
      setFailure('Enter an explicit valid reference or select the ASC setting. No command was submitted.');
      return;
    }
    const rollback = device.operations.includes('factory_reset')
      ? 'Only a full sensor reset can erase the entire calibration history; the previous state cannot be restored.'
      : 'There is no documented way to restore this sensor’s factory calibration.';
    if (!window.confirm(
      `Run ${maintenanceOperationLabel(operation).toLowerCase()} on ${device.model}? ` +
      (operation === 'forced_recalibration' ? `${value} ppm reference. I confirm controlled stable reference conditions. ${rollback}` :
        operation === 'set_automatic_self_calibration' ? `Set ASC ${value ? 'on' : 'off'} permanently. This does not undo prior calibration.` :
          operationDescription(operation)),
    )) return;

    const candidate: PendingOperation = {
      clientRequestId: createClientRequestId(),
      instance: device.instance,
      operation,
    };
    setPending(candidate);
    setMessage('Submitting maintenance operation…');
    setFailure(undefined);
    const controller = new AbortController();
    const timer = window.setTimeout(() => controller.abort(), submissionResponseTimeoutMs);
    try {
      const accepted = await mutateMaintenance({
        instance: device.instance,
        operation,
        client_request_id: candidate.clientRequestId,
        ...(isExpert ? { value, confirmed: true } : {}),
        ...(password === '' ? {} : { owner_password: password }),
      }, controller.signal);
      if (accepted.client_request_id !== candidate.clientRequestId) {
        throw new Error('The device returned a mismatched maintenance receipt.');
      }
      setPending({ ...candidate, requestId: accepted.request_id, observationStartedAtMs: performance.now() });
      setMessage('Accepted by Web. Waiting for the station task…');
    } catch (reason) {
      if (reason instanceof MaintenanceMutationError) {
        setPending(undefined);
        setMessage(undefined);
      } else {
        setPending({ ...candidate, observationStartedAtMs: performance.now() });
        setMessage(undefined);
      }
      setFailure(requestFailureText(reason));
    } finally {
      window.clearTimeout(timer);
      setPassword('');
    }
  };

  const capableDevices = maintenance?.devices.filter((device) => device.operations.length !== 0) ?? [];
  return <article class="d-card d-card-border grid gap-4 bg-base-200 p-5">
    <div class="flex items-center justify-between gap-5 border-b border-base-300 p-5 max-sm:flex-col max-sm:items-start">
      <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Sensor maintenance</p><strong>
        {capableDevices.length} serviceable {capableDevices.length === 1 ? 'device' : 'devices'}
      </strong></div>
      <small>Explicit operations only</small>
    </div>
    <label class="flex cursor-pointer items-center gap-3"><input class="d-checkbox d-checkbox-sm" type="checkbox" checked={expert} disabled={pending !== undefined || serverBusy}
      onChange={(event) => setExpert(event.currentTarget.checked)} /> Show expert calibration controls</label>
    {authority === 'configured' && capableDevices.length !== 0 && <label class="grid gap-1.5 text-sm text-base-content/80">
      System password
      <PasswordInput value={password} maxLength={64} autoComplete="current-password"
        disabled={pending !== undefined || serverBusy} onValue={setPassword}
        onEdit={() => { setMessage(undefined); setFailure(undefined); }} />
    </label>}
    {!maintenance && <div class="d-alert d-alert-soft">Reading maintenance capabilities…</div>}
    {maintenance?.state === 'startup' &&
      <div class="d-alert d-alert-soft">Maintenance diagnostics are not initialized yet.</div>}
    {maintenance?.state === 'ready' && capableDevices.length === 0 &&
      <div class="d-alert d-alert-soft">No enabled driver advertises a user maintenance operation.</div>}
    {capableDevices.map((device) => <section class="d-card d-card-border grid grid-cols-1 gap-3 bg-base-300 p-4 sm:grid-cols-[minmax(0,1fr)_auto]" key={device.instance}>
      <div class="grid min-w-0 gap-1">
        <strong>{device.model} · {device.instance}</strong>
        <small>{deviceContext(device)}</small>
      </div>
      <span class={inventoryBadgeClass(device.maintenance.available ? 'matched' : 'pending')}>
        {device.maintenance.available ? 'Available' : maintenanceStateLabel(device.maintenance.state)}
      </span>
      {device.maintenance.state === 'failed' && <p class="mt-3 block text-sm leading-snug text-base-content/60">
        Last operation failed: {identifierLabel(device.maintenance.result.status)}.
        {device.maintenance.outcome_uncertain && ' The sensor may have been changed; do not blindly repeat the command.'}
      </p>}
      {device.automatic_calibration.supported && <p class="mt-3 block text-sm leading-snug text-base-content/60">
        ASC: {device.automatic_calibration.enabled === null ? 'Unknown — setting could not be read' :
          device.automatic_calibration.enabled ? 'Enabled' : 'Disabled'}.
        {' '}This is the last confirmed setting, not calibration accuracy or provenance.
        {device.automatic_calibration.enabled === null && ` (${identifierLabel(device.automatic_calibration.last_error.status)})`}
      </p>}
      {device.operations.filter((operation) => expert || operation === 'fan_cleaning').map((operation) => <div class={operation !== 'fan_cleaning'
        ? 'col-span-full grid gap-4 border-t border-base-content/10 pt-4'
        : 'col-span-full flex items-center justify-between gap-4 max-sm:flex-col max-sm:items-stretch'} key={operation}>
        <p>{operationDescription(operation)}</p>
        {operation === 'forced_recalibration' && <>
          <p>{device.operations.includes('factory_reset')
            ? 'No undo: full sensor reset erases all settings and learned history.'
            : 'No factory-calibration rollback is available for this sensor.'}
            {' '}Preparation: {device.automatic_calibration.preparation_ms / 60_000} minutes after acceptance.</p>
          <label class="grid gap-1.5 text-sm text-base-content/80">Known reference CO₂ (ppm)
            <input class="d-input w-full" type="number" inputMode="numeric" step="1"
              min={device.automatic_calibration.minimum_reference_ppm}
              max={device.automatic_calibration.maximum_reference_ppm}
              value={references[device.instance] ?? ''} disabled={pending !== undefined || serverBusy}
              onInput={(event) => setReferences({ ...references, [device.instance]: event.currentTarget.value })} />
          </label>
        </>}
        {operation === 'set_automatic_self_calibration' && <label class="grid gap-1.5 text-sm text-base-content/80">Desired ASC setting
          <small>{ascReferenceDescription(device.automatic_calibration.reference_schedule)}</small>
          <select class="d-select w-full" value={ascSelections[device.instance] ?? ''} disabled={pending !== undefined || serverBusy}
            onChange={(event) => setAscSelections({ ...ascSelections, [device.instance]: event.currentTarget.value })}>
            <option value="">Select explicitly…</option><option value="1">Enabled</option><option value="0">Disabled</option>
          </select>
        </label>}
        <button class="d-btn d-btn-soft" type="button"
          disabled={!device.maintenance.available || serverBusy || pending !== undefined ||
            !authorizationReady}
          onClick={() => void submit(device, operation)}>{maintenanceOperationLabel(operation)}</button>
        {feedbackFor?.instance === device.instance && feedbackFor.operation === operation && <>
          {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
          {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
        </>}
      </div>)}
    </section>)}
    {(authority === 'failed_closed' || authority === 'starting' || authority === undefined) &&
      <small class="mt-3 block text-sm leading-snug text-base-content/60">Maintenance is disabled until system authorization is available.</small>}
    {!pending && serverBusy && <div class="d-alert d-alert-soft d-alert-info" role="status">
      A maintenance operation is already {' '}
      {maintenance ? maintenanceSubmissionStateLabel(maintenance.control.state).toLowerCase() : 'active'}.
    </div>}
  </article>;
}
