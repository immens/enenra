import type { JSX } from 'preact';
import { useEffect, useMemo, useState } from 'preact/hooks';

import { ConfigurationMutationError, mutateConfiguration } from './api';
import { createClientRequestId } from './clientRequestId';
import {
  configurationOperationFailureText, configurationSubmissionFailureText,
  observeConfigurationOperation, submissionResponseTimeoutMs,
} from './configurationTransaction';
import { PasswordInput } from './PasswordInput';
import { identifierLabel } from './presentation';
import type {
  ConfigurationMutationValue, ConfigurationResponse, ConfigurationSetting, SystemHealthResponse,
} from './types';

interface WeatherSettingsFormProps {
  configuration: ConfigurationResponse;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onConfigurationChanged: () => void;
}

const setting = (configuration: ConfigurationResponse, key: string) =>
  configuration.settings.find((candidate) => candidate.key === key);

const scalar = (value: ConfigurationSetting['active'] | undefined) =>
  typeof value === 'string' || typeof value === 'number' || typeof value === 'boolean'
    ? value
    : undefined;

export function WeatherSettingsForm({
  configuration, expert, authority, onConfigurationChanged,
}: WeatherSettingsFormProps) {
  const weatherEnabled = setting(configuration, 'weather.enabled');
  const weatherRefresh = setting(configuration, 'weather.refresh_interval');
  const locationLabel = setting(configuration, 'system.location.label');
  const locationLatitude = setting(configuration, 'system.location.latitude');
  const locationLongitude = setting(configuration, 'system.location.longitude');
  const available = weatherEnabled && weatherRefresh && locationLabel && locationLatitude &&
    locationLongitude;

  const active = useMemo(() => ({
    enabled: scalar(weatherEnabled?.active) === true,
    refresh: String(scalar(weatherRefresh?.active) ?? '1_hour'),
    label: String(scalar(locationLabel?.active) ?? ''),
    latitude: Number(scalar(locationLatitude?.active) ?? 0),
    longitude: Number(scalar(locationLongitude?.active) ?? 0),
  }), [configuration.revision]);

  const [enabled, setEnabled] = useState(active.enabled);
  const [refresh, setRefresh] = useState(active.refresh);
  const [ownerPassword, setOwnerPassword] = useState('');
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();

  useEffect(() => {
    setEnabled(active.enabled);
    setRefresh(active.refresh);
    setOwnerPassword('');
    setMessage(undefined);
    setFailure(undefined);
  }, [configuration.revision]);

  const updates: Record<string, ConfigurationMutationValue> = {};
  if (enabled !== active.enabled) updates['weather.enabled'] = enabled;
  if (refresh !== active.refresh) updates['weather.refresh_interval'] = refresh;
  const dirty = Object.keys(updates).length !== 0;
  const disabled = busy || authority === 'failed_closed' || authority === 'starting';
  const configuredLocation = active.label.trim().length !== 0;

  const clearResult = () => {
    setMessage(undefined);
    setFailure(undefined);
  };

  const submit = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || disabled || (enabled && !configuredLocation)) return;
    const clientRequestId = createClientRequestId();
    setBusy(true);
    setMessage('Submitting one atomic weather settings change…');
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
      setMessage('Accepted. Applying and saving weather settings…');
    } catch (reason) {
      if (reason instanceof ConfigurationMutationError) {
        setOwnerPassword('');
        setMessage(undefined);
        setFailure(configurationSubmissionFailureText(reason));
        setBusy(false);
        return;
      }
      setMessage(configurationSubmissionFailureText(reason));
    } finally {
      window.clearTimeout(timeout);
    }

    const operation = await observeConfigurationOperation(clientRequestId, requestId);
    setOwnerPassword('');
    setBusy(false);
    if (!operation) {
      setMessage(undefined);
      setFailure('The device did not publish a result in time. Refresh to verify the active settings.');
    } else if (operation.state === 'succeeded') {
      setFailure(undefined);
      setMessage('Weather settings applied and saved.');
      onConfigurationChanged();
    } else {
      setMessage(undefined);
      setFailure(configurationOperationFailureText(operation));
      if (operation.status === 'revision_conflict') onConfigurationChanged();
    }
  };

  if (!available) {
    return <section class="d-card d-card-border grid gap-4 bg-base-200 p-5"><div class="d-alert d-alert-soft">
      Weather configuration is unavailable in this firmware.
    </div></section>;
  }

  return <section class="d-card d-card-border grid gap-4 bg-base-200 p-5" aria-labelledby="weather-settings-title">
    <div>
      <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">External data</p>
      <h3 id="weather-settings-title">Weather</h3>
      <p>Uses the shared device location configured in Device preferences.</p>
    </div>

    <div class="d-alert d-alert-soft d-alert-info grid gap-1">
      <strong>{configuredLocation ? active.label : 'Display label required for Weather'}</strong>
      <small>{active.latitude.toFixed(6)}, {active.longitude.toFixed(6)}</small>
    </div>

    <form class="grid gap-3" onSubmit={(event) => void submit(event)}>
      <label class="flex cursor-pointer items-center gap-3"><input class="d-checkbox d-checkbox-sm" type="checkbox" checked={enabled}
        onChange={(event) => { setEnabled(event.currentTarget.checked); clearResult(); }}
        disabled={disabled || (!configuredLocation && !enabled)} /> Enable weather</label>
      {expert && <label class="grid gap-1.5 text-sm text-base-content/80">Refresh interval
        <select class="d-select w-full" value={refresh} onChange={(event) => { setRefresh(event.currentTarget.value); clearResult(); }}
          disabled={disabled}>
          {weatherRefresh.options.map((option) => <option value={option} key={option}>
            {identifierLabel(option)}
          </option>)}
        </select>
      </label>}
      {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">Device password confirmation
        <PasswordInput value={ownerPassword} onValue={setOwnerPassword} maxLength={64}
          autoComplete="current-password" required={dirty} disabled={disabled} />
      </label>}
      <button class="d-btn d-btn-primary" type="submit" disabled={disabled || !dirty || (enabled && !configuredLocation)}>
        {busy ? 'Applying weather settings…' : 'Apply weather settings'}
      </button>
      {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
      {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
    </form>
  </section>;
}
