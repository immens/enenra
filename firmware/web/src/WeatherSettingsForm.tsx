import type { JSX } from 'preact';
import { useEffect, useMemo, useState } from 'preact/hooks';

import { ConfigurationMutationError, mutateConfiguration } from './api';
import { createClientRequestId } from './clientRequestId';
import {
  configurationOperationFailureText, configurationSubmissionFailureText,
  observeConfigurationOperation, submissionResponseTimeoutMs,
} from './configurationTransaction';
import { PasswordInput } from './PasswordInput';
import type {
  ConfigurationMutationValue, ConfigurationResponse, ConfigurationSetting, SystemHealthResponse,
} from './types';

interface WeatherSettingsFormProps {
  configuration: ConfigurationResponse;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onConfigurationChanged: () => void;
}

interface GeocodingResult {
  id: number;
  name: string;
  latitude: number;
  longitude: number;
  timezone?: string;
  admin1?: string;
  country?: string;
}

interface GeocodingResponse {
  results?: GeocodingResult[];
}

const setting = (configuration: ConfigurationResponse, key: string) =>
  configuration.settings.find((candidate) => candidate.key === key);

const scalar = (value: ConfigurationSetting['active'] | undefined) =>
  typeof value === 'string' || typeof value === 'number' || typeof value === 'boolean'
    ? value
    : undefined;

const locationLabel = (result: GeocodingResult) =>
  [result.name, result.admin1, result.country]
    .filter((part, index, values) => part && values.indexOf(part) === index)
    .join(', ');

export function WeatherSettingsForm({
  configuration, expert, authority, onConfigurationChanged,
}: WeatherSettingsFormProps) {
  const weatherEnabled = setting(configuration, 'weather.enabled');
  const weatherLatitude = setting(configuration, 'weather.latitude');
  const weatherLongitude = setting(configuration, 'weather.longitude');
  const weatherLabel = setting(configuration, 'weather.location_label');
  const weatherRefresh = setting(configuration, 'weather.refresh_interval');
  const systemTimeZone = setting(configuration, 'system.time_zone');
  const available = weatherEnabled && weatherLatitude && weatherLongitude && weatherLabel &&
    weatherRefresh && systemTimeZone;

  const active = useMemo(() => ({
    enabled: scalar(weatherEnabled?.active) === true,
    latitude: Number(scalar(weatherLatitude?.active) ?? 0),
    longitude: Number(scalar(weatherLongitude?.active) ?? 0),
    label: String(scalar(weatherLabel?.active) ?? ''),
    refresh: String(scalar(weatherRefresh?.active) ?? '1_hour'),
    timeZone: String(scalar(systemTimeZone?.active) ?? 'Etc/UTC'),
  }), [configuration.revision]);

  const [enabled, setEnabled] = useState(active.enabled);
  const [latitude, setLatitude] = useState(String(active.latitude));
  const [longitude, setLongitude] = useState(String(active.longitude));
  const [label, setLabel] = useState(active.label);
  const [refresh, setRefresh] = useState(active.refresh);
  const [adoptedTimeZone, setAdoptedTimeZone] = useState<string>();
  const [suggestedTimeZone, setSuggestedTimeZone] = useState<string>();
  const [query, setQuery] = useState('');
  const [results, setResults] = useState<GeocodingResult[]>([]);
  const [searchBusy, setSearchBusy] = useState(false);
  const [searchError, setSearchError] = useState<string>();
  const [ownerPassword, setOwnerPassword] = useState('');
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();

  useEffect(() => {
    setEnabled(active.enabled);
    setLatitude(String(active.latitude));
    setLongitude(String(active.longitude));
    setLabel(active.label);
    setRefresh(active.refresh);
    setAdoptedTimeZone(undefined);
    setSuggestedTimeZone(undefined);
    setOwnerPassword('');
    setMessage(undefined);
    setFailure(undefined);
  }, [configuration.revision]);

  const numericLatitude = Number(latitude);
  const numericLongitude = Number(longitude);
  const coordinatesValid = Number.isFinite(numericLatitude) && numericLatitude >= -90 &&
    numericLatitude <= 90 && Number.isFinite(numericLongitude) && numericLongitude >= -180 &&
    numericLongitude <= 180;
  const effectiveTimeZone = adoptedTimeZone ?? active.timeZone;
  const updates: Record<string, ConfigurationMutationValue> = {};
  if (enabled !== active.enabled) updates['weather.enabled'] = enabled;
  if (coordinatesValid && numericLatitude !== active.latitude) {
    updates['weather.latitude'] = numericLatitude;
  }
  if (coordinatesValid && numericLongitude !== active.longitude) {
    updates['weather.longitude'] = numericLongitude;
  }
  if (label !== active.label) updates['weather.location_label'] = label;
  if (refresh !== active.refresh) updates['weather.refresh_interval'] = refresh;
  if (adoptedTimeZone && adoptedTimeZone !== active.timeZone) {
    updates['system.time_zone'] = adoptedTimeZone;
  }
  const dirty = Object.keys(updates).length !== 0;
  const disabled = busy || authority === 'failed_closed' || authority === 'starting';
  const draftValid = coordinatesValid && (!enabled || label.trim().length !== 0);

  const clearResult = () => {
    setMessage(undefined);
    setFailure(undefined);
  };

  const search = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    const normalized = query.trim();
    if (normalized.length < 2) {
      setSearchError('Enter at least two characters.');
      return;
    }
    setSearchBusy(true);
    setSearchError(undefined);
    try {
      const language = (navigator.language.split('-')[0] || 'en').toLowerCase();
      const endpoint = new URL('https://geocoding-api.open-meteo.com/v1/search');
      endpoint.searchParams.set('name', normalized);
      endpoint.searchParams.set('count', '5');
      endpoint.searchParams.set('language', language);
      endpoint.searchParams.set('format', 'json');
      const response = await fetch(endpoint, {
        cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer',
      });
      if (!response.ok) throw new Error(`HTTP ${response.status}`);
      const payload = await response.json() as GeocodingResponse;
      setResults(payload.results ?? []);
      if (!payload.results?.length) setSearchError('No matching locations found.');
    } catch (reason) {
      setResults([]);
      setSearchError(reason instanceof Error
        ? `Location search failed (${reason.message}). Manual entry remains available.`
        : 'Location search failed. Manual entry remains available.');
    } finally {
      setSearchBusy(false);
    }
  };

  const chooseLocation = (result: GeocodingResult) => {
    setLatitude(String(result.latitude));
    setLongitude(String(result.longitude));
    setLabel(locationLabel(result));
    setSuggestedTimeZone(result.timezone);
    setAdoptedTimeZone(undefined);
    setResults([]);
    clearResult();
  };

  const submit = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || disabled || !draftValid) return;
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
    return <section class="weather-settings"><div class="settings-empty">
      Weather configuration is unavailable in this firmware.
    </div></section>;
  }

  return <section class="weather-settings" aria-labelledby="weather-settings-title">
    <div>
      <p class="eyebrow">External data</p>
      <h3 id="weather-settings-title">Weather</h3>
      <p>Search is performed by this browser through Open-Meteo. Coordinates and the chosen label are saved on the device.</p>
    </div>

    <form class="location-search" onSubmit={(event) => void search(event)}>
      <label>Find a location
        <input value={query} onInput={(event) => setQuery(event.currentTarget.value)}
          placeholder="City or postal code" disabled={searchBusy} />
      </label>
      <button type="submit" disabled={searchBusy}>{searchBusy ? 'Searching…' : 'Search'}</button>
      {searchError && <div class="configuration-result error" role="alert">{searchError}</div>}
      {results.length !== 0 && <ul class="location-results">
        {results.map((result) => <li key={result.id}>
          <button type="button" onClick={() => chooseLocation(result)}>
            <strong>{locationLabel(result)}</strong>
            <small>{result.latitude.toFixed(4)}, {result.longitude.toFixed(4)} · {result.timezone ?? 'time zone unknown'}</small>
          </button>
        </li>)}
      </ul>}
    </form>

    <form onSubmit={(event) => void submit(event)}>
      <label class="checkbox-field"><input type="checkbox" checked={enabled}
        onChange={(event) => { setEnabled(event.currentTarget.checked); clearResult(); }}
        disabled={disabled} /> Enable weather</label>
      <div class="weather-coordinate-grid">
        <label>Display label
          <input value={label} maxlength={weatherLabel.maximum_size}
            onInput={(event) => { setLabel(event.currentTarget.value); clearResult(); }}
            disabled={disabled} />
        </label>
        <label>Latitude
          <input type="number" min="-90" max="90" step="0.000001" value={latitude}
            onInput={(event) => { setLatitude(event.currentTarget.value); clearResult(); }}
            disabled={disabled} />
        </label>
        <label>Longitude
          <input type="number" min="-180" max="180" step="0.000001" value={longitude}
            onInput={(event) => { setLongitude(event.currentTarget.value); clearResult(); }}
            disabled={disabled} />
        </label>
      </div>
      {!coordinatesValid && <div class="configuration-result error">Enter valid WGS84 coordinates.</div>}
      {suggestedTimeZone && <div class="time-zone-suggestion">
        <span>Location suggests <strong>{suggestedTimeZone}</strong>. Current: {active.timeZone}.</span>
        <button type="button" onClick={() => { setAdoptedTimeZone(suggestedTimeZone); clearResult(); }}
          disabled={disabled || suggestedTimeZone === effectiveTimeZone}>
          {suggestedTimeZone === effectiveTimeZone ? 'Time zone selected' : 'Use suggested time zone'}
        </button>
      </div>}
      {expert && <label>Refresh interval
        <select value={refresh} onChange={(event) => { setRefresh(event.currentTarget.value); clearResult(); }}
          disabled={disabled}>
          {weatherRefresh.options.map((option) => <option value={option} key={option}>{option.replaceAll('_', ' ')}</option>)}
        </select>
      </label>}
      {authority === 'configured' && <label>Device password confirmation
        <PasswordInput value={ownerPassword} onValue={setOwnerPassword} maxLength={64}
          autoComplete="current-password" required={dirty} disabled={disabled} />
      </label>}
      <button type="submit" disabled={disabled || !dirty || !draftValid}>
        {busy ? 'Applying weather settings…' : 'Apply weather settings'}
      </button>
      {message && <div class="configuration-result progress" role="status">{message}</div>}
      {failure && <div class="configuration-result error" role="alert">{failure}</div>}
    </form>
  </section>;
}
