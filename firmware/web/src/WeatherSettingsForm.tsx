import type { JSX } from 'preact';
import { useEffect, useMemo, useState } from 'preact/hooks';

import { ConfigurationMutationError, mutateConfiguration } from './api';
import { createClientRequestId } from './clientRequestId';
import {
  configurationOperationFailureText, configurationSubmissionFailureText,
  observeConfigurationOperation, submissionResponseTimeoutMs,
} from './configurationTransaction';
import { PasswordInput } from './PasswordInput';
import { identifierLabel, intervalLabel } from './presentation';
import type {
  ConfigurationMutationValue, ConfigurationResponse, ConfigurationSetting, SystemHealthResponse,
  WeatherProviderChoice,
} from './types';

interface WeatherSettingsFormProps {
  configuration: ConfigurationResponse;
  providers?: WeatherProviderChoice[];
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
  configuration, providers, expert, authority, onConfigurationChanged,
}: WeatherSettingsFormProps) {
  const weatherEnabled = setting(configuration, 'weather.enabled');
  const weatherRefresh = setting(configuration, 'weather.refresh_interval');
  const weatherProvider = setting(configuration, 'weather.provider');
  const locationLabel = setting(configuration, 'system.location.label');
  const locationLatitude = setting(configuration, 'system.location.latitude');
  const locationLongitude = setting(configuration, 'system.location.longitude');
  const available = weatherEnabled && weatherRefresh && weatherProvider && locationLabel && locationLatitude &&
    locationLongitude;

  const active = useMemo(() => ({
    enabled: scalar(weatherEnabled?.active) === true,
    refresh: String(scalar(weatherRefresh?.active) ?? '1_hour'),
    provider: String(scalar(weatherProvider?.active) ?? 'open_meteo'),
    label: String(scalar(locationLabel?.active) ?? ''),
    latitude: Number(scalar(locationLatitude?.active) ?? 0),
    longitude: Number(scalar(locationLongitude?.active) ?? 0),
  }), [configuration.revision]);

  const [enabled, setEnabled] = useState(active.enabled);
  const [refresh, setRefresh] = useState(active.refresh);
  const [provider, setProvider] = useState(active.provider);
  const [apiKey, setApiKey] = useState('');
  const [clearApiKey, setClearApiKey] = useState(false);
  const [ownerPassword, setOwnerPassword] = useState('');
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();

  useEffect(() => {
    setEnabled(active.enabled);
    setRefresh(active.refresh);
    setProvider(active.provider);
    setApiKey('');
    setClearApiKey(false);
    setOwnerPassword('');
    setMessage(undefined);
    setFailure(undefined);
  }, [configuration.revision]);

  const updates: Record<string, ConfigurationMutationValue> = {};
  const selected = providers?.find((candidate) => candidate.id === provider);
  const fixedRefreshMs = selected?.fixed_refresh_ms ?? null;
  const credential = selected?.credential_key;
  const keyConfigured = credential != null && setting(configuration, credential)?.configured === true;
  const keyValid = /^[ -~]*$/.test(apiKey);
  if (enabled !== active.enabled) updates['weather.enabled'] = enabled;
  if (fixedRefreshMs === null && refresh !== active.refresh) updates['weather.refresh_interval'] = refresh;
  if (provider !== active.provider) updates['weather.provider'] = provider;
  if (credential && (apiKey || clearApiKey)) updates[credential] = clearApiKey ? '' : apiKey;
  const dirty = Object.keys(updates).length !== 0;
  const disabled = busy || authority === 'failed_closed' || authority === 'starting' || !selected;
  const configuredLocation = active.label.trim().length !== 0;
  const canEnable = configuredLocation && selected?.available === true &&
    (!credential || (!clearApiKey && (keyConfigured || apiKey.length !== 0)));

  const clearResult = () => {
    setMessage(undefined);
    setFailure(undefined);
  };

  const submit = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || disabled || !keyValid || (enabled && !canEnable)) return;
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
        setApiKey('');
        setClearApiKey(false);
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
    setApiKey('');
    setClearApiKey(false);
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
      <label class="grid gap-1.5 text-sm text-base-content/80">Weather provider
        <select class="d-select w-full" value={provider}
          onChange={(event) => {
            setProvider(event.currentTarget.value);
            setApiKey('');
            setClearApiKey(false);
            clearResult();
          }} disabled={disabled}>
          {providers?.map((choice) => <option value={choice.id} key={choice.id}>
            {choice.name}{choice.available ? '' : ' (not available yet)'}
          </option>)}
        </select>
      </label>
      {selected && !selected.available && <p class="text-sm text-base-content/70">
        You can save this provider and its key with weather disabled. This firmware cannot fetch from it yet.
      </p>}
      {credential && <div class="grid gap-2">
        <label class="grid gap-1.5 text-sm text-base-content/80">
          {keyConfigured ? 'Replace provider API key' : 'Provider API key'}
          <PasswordInput key={credential} value={apiKey} onValue={(value) => {
            setApiKey(value);
            clearResult();
          }} maxLength={256} autoComplete="new-password" disabled={disabled || clearApiKey} />
        </label>
        {keyConfigured && <p class="text-sm text-base-content/70">An API key is saved for this provider.</p>}
        {keyConfigured && !enabled && <label class="flex cursor-pointer items-center gap-3">
          <input class="d-checkbox d-checkbox-sm" type="checkbox" checked={clearApiKey}
            onChange={(event) => {
              setClearApiKey(event.currentTarget.checked);
              setApiKey('');
              clearResult();
            }} disabled={disabled} /> Clear saved API key
        </label>}
        {!keyValid && <p class="text-sm text-error" role="alert">Use printable ASCII characters in the API key.</p>}
      </div>}
      <label class="flex cursor-pointer items-center gap-3"><input class="d-checkbox d-checkbox-sm" type="checkbox" checked={enabled}
        onChange={(event) => { setEnabled(event.currentTarget.checked); clearResult(); }}
        disabled={disabled || (!canEnable && !enabled)} /> Enable weather</label>
      {expert && (fixedRefreshMs === null ? <label class="grid gap-1.5 text-sm text-base-content/80">Refresh interval
        <select class="d-select w-full" value={refresh} onChange={(event) => { setRefresh(event.currentTarget.value); clearResult(); }}
          disabled={disabled}>
          {weatherRefresh.options.map((option) => <option value={option} key={option}>
            {identifierLabel(option)}
          </option>)}
        </select>
      </label> : <p class="text-sm text-base-content/80">
        Refresh interval is fixed at {intervalLabel(fixedRefreshMs)}.
      </p>)}
      {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">Device password confirmation
        <PasswordInput value={ownerPassword} onValue={setOwnerPassword} maxLength={64}
          autoComplete="current-password" required={dirty} disabled={disabled} />
      </label>}
      <button class="d-btn d-btn-primary" type="submit" disabled={disabled || !dirty || !keyValid || (enabled && !canEnable)}>
        {busy ? 'Applying weather settings…' : 'Apply weather settings'}
      </button>
      {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
      {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
    </form>
  </section>;
}
