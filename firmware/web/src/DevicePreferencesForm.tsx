import type { JSX } from 'preact';
import { useEffect, useMemo, useState } from 'preact/hooks';

import {
  ConfigurationMutationError, fetchConfigurationMutationOperation, mutateConfiguration,
} from './api';
import { createClientRequestId } from './clientRequestId';
import { PasswordInput } from './PasswordInput';
import type {
  ConfigurationMutationOperationResponse, ConfigurationMutationValue, ConfigurationResponse,
  ConfigurationSetting, SystemHealthResponse, TimeZoneCatalogResponse,
} from './types';

interface DevicePreferencesFormProps {
  configuration: ConfigurationResponse;
  timeZoneCatalog?: TimeZoneCatalogResponse;
  timeZoneCatalogError?: string;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onConfigurationChanged: () => void;
}

const labels: Record<string, string> = {
  'indicator.brightness_level': 'Indicator brightness',
  'system.time_zone': 'Time zone',
};

const editable = (setting: ConfigurationSetting) =>
  !setting.key.startsWith('network.station.') &&
  setting.mutability === 'live' &&
  setting.sensitivity === 'non_secret' &&
  (setting.type === 'enumerated' || setting.type === 'boolean' || setting.type === 'utf8');

const currentValue = (setting: ConfigurationSetting): ConfigurationMutationValue | undefined =>
  typeof setting.active === 'string' || typeof setting.active === 'boolean'
    ? setting.active
    : undefined;

const defaultText = (setting: ConfigurationSetting) => {
  if (typeof setting.default === 'boolean') return setting.default ? 'Enabled' : 'Disabled';
  return typeof setting.default === 'string' ? setting.default : 'Unavailable';
};

const submissionFailureText = (reason: unknown) => {
  if (!(reason instanceof ConfigurationMutationError)) {
    return 'The submission response was interrupted. Checking whether the device accepted it…';
  }
  switch (reason.statusCode) {
    case 400:
      return 'One or more settings were rejected. Refresh and review this section.';
    case 401:
      return 'The device password is incorrect.';
    case 409:
      return 'Another settings change is already in progress.';
    case 429:
      return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503:
      return 'Configuration is temporarily unavailable. Review diagnostics.';
    default:
      return `The settings request failed (HTTP ${reason.statusCode}).`;
  }
};

const operationFailureText = (operation: ConfigurationMutationOperationResponse) => {
  switch (operation.status) {
    case 'revision_conflict':
      return 'Settings changed since this page was loaded. Refresh and review the draft.';
    case 'invalid_update':
      return 'The device rejected one or more setting values.';
    case 'apply_failed':
      return 'The device could not apply this settings generation. The previous generation remains active.';
    case 'persistence_failed_rolled_back':
      return 'The device could not save this change and restored the previous settings.';
    case 'rollback_failed':
      return 'The device could not restore the previous settings. Review diagnostics.';
    case 'none':
    case 'applied':
      return `The settings change failed (${operation.status}).`;
  }
};

const delay = (milliseconds: number) =>
  new Promise<void>((resolve) => window.setTimeout(resolve, milliseconds));

const submissionResponseTimeoutMs = 3_000;

const fetchOperation = async () => {
  const controller = new AbortController();
  const timeout = window.setTimeout(() => controller.abort(), 2_000);
  try {
    return (await fetchConfigurationMutationOperation(controller.signal)).value;
  } finally {
    window.clearTimeout(timeout);
  }
};

const observeOperation = async (clientRequestId: number, requestId?: number) => {
  const deadline = Date.now() + 12_000;
  while (Date.now() < deadline) {
    try {
      const operation = await fetchOperation();
      if (operation?.client_request_id === clientRequestId &&
          (requestId === undefined || operation.request_id === requestId)) {
        if (operation.state === 'succeeded' || operation.state === 'failed') return operation;
      }
    } catch {
      // A short observer failure does not imply that the station-owned transaction failed.
    }
    await delay(300);
  }
  return undefined;
};

export function DevicePreferencesForm({
  configuration, timeZoneCatalog, timeZoneCatalogError, expert, authority, onConfigurationChanged,
}: DevicePreferencesFormProps) {
  const settings = useMemo(() => configuration.settings
    .filter(editable)
    .filter((setting) => expert || setting.disclosure === 'ordinary'),
  [configuration, expert]);
  const [draft, setDraft] = useState<Record<string, ConfigurationMutationValue>>({});
  const [ownerPassword, setOwnerPassword] = useState('');
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();

  useEffect(() => {
    const next: Record<string, ConfigurationMutationValue> = {};
    for (const setting of settings) {
      const value = currentValue(setting);
      if (value !== undefined) next[setting.key] = value;
    }
    setDraft(next);
    setOwnerPassword('');
    setMessage(undefined);
    setFailure(undefined);
  }, [configuration.revision, expert]);

  const updates: Record<string, ConfigurationMutationValue> = {};
  for (const setting of settings) {
    const value = draft[setting.key];
    if (value !== undefined && value !== currentValue(setting)) updates[setting.key] = value;
  }
  const dirty = Object.keys(updates).length !== 0;
  const disabled = busy || authority === 'failed_closed' || authority === 'starting';

  const update = (key: string, value: ConfigurationMutationValue) => {
    setDraft((current) => ({ ...current, [key]: value }));
    setMessage(undefined);
    setFailure(undefined);
  };

  const submit = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || disabled) return;
    const clientRequestId = createClientRequestId();
    setBusy(true);
    setMessage('Submitting one atomic settings change…');
    setFailure(undefined);
    let requestId: number | undefined;
    const controller = new AbortController();
    const timeout = window.setTimeout(() => controller.abort(), submissionResponseTimeoutMs);
    try {
      const accepted = await mutateConfiguration({
        expected_revision: configuration.revision,
        client_request_id: clientRequestId,
        ...(authority === 'configured' ? { owner_password: ownerPassword } : {}),
        updates,
      }, controller.signal);
      if (accepted.client_request_id !== clientRequestId) {
        throw new Error('The device returned a mismatched configuration receipt.');
      }
      requestId = accepted.request_id;
      setMessage('Accepted. Applying and saving the complete settings generation…');
    } catch (reason) {
      if (reason instanceof ConfigurationMutationError) {
        setOwnerPassword('');
        setMessage(undefined);
        setFailure(submissionFailureText(reason));
        setBusy(false);
        return;
      }
      setMessage(submissionFailureText(reason));
    } finally {
      window.clearTimeout(timeout);
    }

    const operation = await observeOperation(clientRequestId, requestId);
    setOwnerPassword('');
    setBusy(false);
    if (operation === undefined) {
      setMessage(undefined);
      setFailure('The device did not publish a result in time. Refresh to verify the active settings.');
      return;
    }
    if (operation.state === 'succeeded') {
      setFailure(undefined);
      setMessage('Settings applied and saved.');
      onConfigurationChanged();
      return;
    }
    setMessage(undefined);
    setFailure(operationFailureText(operation));
    if (operation.status === 'revision_conflict') onConfigurationChanged();
  };

  return <section class="device-settings" aria-labelledby="device-settings-title">
    <div>
      <p class="eyebrow">Device</p>
      <h3 id="device-settings-title">Preferences</h3>
      <p>Changes in this section are validated, applied, and saved together.</p>
    </div>
    {settings.length === 0 && <div class="settings-empty">No configurable preferences are enabled.</div>}
    {settings.length !== 0 && <form onSubmit={(event) => void submit(event)}>
      <div class="setting-list">
        {settings.map((setting) => <label class="setting setting-control" key={setting.key}>
          <span class="setting-copy">
            <strong>{labels[setting.key] ?? setting.key}</strong>
            <small>Default: {defaultText(setting)} · {setting.disclosure}</small>
            {setting.key === 'system.time_zone' && <small>{timeZoneCatalogError ??
              (timeZoneCatalog
                ? `${timeZoneCatalog.count} IANA zones · ${timeZoneCatalog.catalog_version}`
                : 'Loading the IANA catalogue…')}</small>}
          </span>
          {setting.type === 'enumerated' && <select
            value={String(draft[setting.key] ?? '')}
            onChange={(event) => update(setting.key, event.currentTarget.value)}
            disabled={disabled}
          >
            {setting.options.map((option) => <option value={option} key={option}>{option}</option>)}
          </select>}
          {setting.type === 'boolean' && <input
            type="checkbox"
            checked={draft[setting.key] === true}
            onChange={(event) => update(setting.key, event.currentTarget.checked)}
            disabled={disabled}
          />}
          {setting.type === 'utf8' && setting.key === 'system.time_zone' && <select
            value={String(draft[setting.key] ?? '')}
            onChange={(event) => update(setting.key, event.currentTarget.value)}
            disabled={disabled || timeZoneCatalog === undefined}
          >
            {timeZoneCatalog === undefined && <option value={String(draft[setting.key] ?? '')}>
              {String(draft[setting.key] ?? 'Catalogue unavailable')}
            </option>}
            {timeZoneCatalog?.zones.map((zone) => <option value={zone} key={zone}>{zone}</option>)}
          </select>}
          {setting.type === 'utf8' && setting.key !== 'system.time_zone' && <input
            value={String(draft[setting.key] ?? '')}
            minlength={setting.minimum_size}
            maxlength={setting.maximum_size}
            onInput={(event) => update(setting.key, event.currentTarget.value)}
            disabled={disabled}
          />}
        </label>)}
      </div>
      {authority === 'configured' && <label>Device password confirmation
        <PasswordInput value={ownerPassword} onValue={setOwnerPassword} maxLength={64}
          autoComplete="current-password" required={dirty} disabled={disabled} />
      </label>}
      <button type="submit" disabled={disabled || !dirty}>
        {busy ? 'Applying settings…' : 'Apply preference changes'}
      </button>
      {message && <div class="configuration-result progress" role="status">{message}</div>}
      {failure && <div class="configuration-result error" role="alert">{failure}</div>}
    </form>}
  </section>;
}
