import type { TargetedSubmitEvent } from 'preact';
import { useLayoutEffect, useMemo, useState } from 'preact/hooks';

import { useConfigurationTransaction } from './configurationTransaction';
import { PasswordInput, useDevicePassword } from './PasswordInput';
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
  const locationLatitude = setting(configuration, 'system.location.latitude');
  const locationLongitude = setting(configuration, 'system.location.longitude');
  const available = weatherEnabled && weatherRefresh && weatherProvider && locationLatitude && locationLongitude;

  const active = useMemo(() => ({
    enabled: scalar(weatherEnabled?.active) === true,
    refresh: String(scalar(weatherRefresh?.active) ?? ''),
    provider: String(scalar(weatherProvider?.active) ?? ''),
  }), [configuration.revision]);

  const [enabled, setEnabled] = useState(active.enabled);
  const [refresh, setRefresh] = useState(active.refresh);
  const [provider, setProvider] = useState(active.provider);
  const [apiKey, setApiKey] = useState('');
  const [clearApiKey, setClearApiKey] = useState(false);
  const [ownerPassword, setOwnerPassword] = useDevicePassword(authority, expert);
  const { busy, submit: submitConfiguration, message, failure, clearResult } =
    useConfigurationTransaction(configuration.revision, onConfigurationChanged);

  useLayoutEffect(() => setEnabled(active.enabled), [active.enabled]);
  useLayoutEffect(() => setRefresh(active.refresh), [active.refresh]);
  useLayoutEffect(() => setProvider(active.provider), [active.provider]);
  useLayoutEffect(() => {
    setApiKey('');
    setClearApiKey(false);
    setOwnerPassword('');
  }, [configuration.revision]);

  const updates: Record<string, ConfigurationMutationValue> = {};
  const selected = providers?.find((candidate) => candidate.id === provider);
  const fixedRefreshMs = selected?.fixed_refresh_ms ?? null;
  const credential = selected?.credential_key;
  const keySetting = credential ? setting(configuration, credential) : undefined;
  const keyConfigured = keySetting?.configured === true;
  const keyValid = /^[ -~]*$/.test(apiKey);
  if (enabled !== active.enabled) updates['weather.enabled'] = enabled;
  if (expert && fixedRefreshMs === null && refresh !== active.refresh) updates['weather.refresh_interval'] = refresh;
  if (provider !== active.provider) updates['weather.provider'] = provider;
  if (credential && (apiKey || clearApiKey)) updates[credential] = clearApiKey ? '' : apiKey;
  const dirty = Object.keys(updates).length !== 0;
  const disabled = busy || (authority !== 'configured' && authority !== 'open') || !selected;
  const latitude = locationLatitude?.active;
  const longitude = locationLongitude?.active;
  const configuredLocation = typeof latitude === 'number' && typeof longitude === 'number';
  const canEnable = configuredLocation && selected?.available === true &&
    (!credential || (!clearApiKey && (keyConfigured || apiKey.length !== 0)));

  const submit = async (event: TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || disabled || !keyValid || (enabled && !canEnable)) return;
    await submitConfiguration({
      ...(authority === 'configured' ? { owner_password: ownerPassword } : {}),
      updates,
    }, 'Weather settings applied and saved.', () => {
      setApiKey('');
      setClearApiKey(false);
      setOwnerPassword('');
    });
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
      <p>{configuredLocation
        ? `Device location: ${latitude.toFixed(6)}, ${longitude.toFixed(6)}`
        : 'Save latitude and longitude in Device preferences to enable weather.'}</p>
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
          }} maxLength={keySetting?.maximum_size} autoComplete="new-password" disabled={disabled || clearApiKey} />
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
        <PasswordInput value={ownerPassword} onValue={(value) => { setOwnerPassword(value); clearResult(); }} maxLength={64}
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
