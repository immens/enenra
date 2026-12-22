import { SettingsRow } from './Disclosure';
import { byteLength } from './settingsValidation';
import type { TargetedSubmitEvent } from 'preact';
import { useLayoutEffect, useMemo, useRef, useState } from 'preact/hooks';

import { searchLocations, type GeocodingResult } from './api';
import { BrightnessFields, brightnessError, brightnessVisible, isBrightness } from './BrightnessFields';
import { useConfigurationTransaction } from './configurationTransaction';
import { PasswordInput, useDevicePassword } from './PasswordInput';
import { identifierLabel } from './presentation';
import type {
  ConfigurationMutationValue, ConfigurationResponse, ConfigurationSetting, SystemHealthResponse,
  TimeZoneCatalogResponse,
} from './types';

interface DevicePreferencesFormProps {
  configuration: ConfigurationResponse;
  timeZoneCatalog?: TimeZoneCatalogResponse;
  timeZoneCatalogError?: string;
  timeZoneCatalogLoading: boolean;
  onLoadTimeZones: () => void;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onConfigurationChanged: () => void;
}

const labels: Record<string, string> = {
  'system.time_zone': 'Time zone',
};

const setting = (configuration: ConfigurationResponse, key: string) =>
  configuration.settings.find((candidate) => candidate.key === key);

const editable = (candidate: ConfigurationSetting) =>
  !candidate.key.startsWith('network.station.') &&
  !candidate.key.startsWith('weather.') &&
  !candidate.key.startsWith('mqtt.') &&
  !candidate.key.startsWith('system.location.') &&
  candidate.mutability === 'live' &&
  candidate.sensitivity === 'non_secret' &&
  (candidate.type === 'enumerated' || candidate.type === 'boolean' || candidate.type === 'utf8');

const currentValue = (candidate: ConfigurationSetting): ConfigurationMutationValue | undefined =>
  typeof candidate.active === 'string' || typeof candidate.active === 'number' ||
  typeof candidate.active === 'boolean'
    ? candidate.active
    : undefined;

const defaultText = (candidate: ConfigurationSetting) => {
  if (typeof candidate.default === 'boolean') return candidate.default ? 'Enabled' : 'Disabled';
  if (candidate.type === 'enumerated' && typeof candidate.default === 'string') {
    return identifierLabel(candidate.default);
  }
  return typeof candidate.default === 'string' || typeof candidate.default === 'number'
    ? String(candidate.default)
    : 'Unavailable';
};

const geocodingResultLabel = (result: GeocodingResult) =>
  [result.name, result.admin1, result.country]
    .filter((part, index, values) => part && values.indexOf(part) === index)
    .join(', ');

export function DevicePreferencesForm({
  configuration, timeZoneCatalog, timeZoneCatalogError, timeZoneCatalogLoading,
  onLoadTimeZones, expert, authority, onConfigurationChanged,
}: DevicePreferencesFormProps) {
  const editableSettings = useMemo(() => configuration.settings.filter(editable), [configuration]);
  const settings = editableSettings.filter((candidate) => expert || candidate.disclosure === 'ordinary');
  const latitudeSetting = setting(configuration, 'system.location.latitude');
  const longitudeSetting = setting(configuration, 'system.location.longitude');
  const locationAvailable = latitudeSetting !== undefined && longitudeSetting !== undefined;
  const activeLocation = useMemo(() => ({
    latitude: typeof latitudeSetting?.active === 'number' ? latitudeSetting.active : null,
    longitude: typeof longitudeSetting?.active === 'number' ? longitudeSetting.active : null,
  }), [configuration.revision]);

  const [draft, setDraft] = useState<Record<string, ConfigurationMutationValue>>({});
  const acceptedValues = useRef<Record<string, ConfigurationMutationValue>>({});
  const [latitude, setLatitude] = useState(String(activeLocation.latitude ?? ''));
  const [longitude, setLongitude] = useState(String(activeLocation.longitude ?? ''));
  const [suggestedTimeZone, setSuggestedTimeZone] = useState<string>();
  const [query, setQuery] = useState('');
  const [results, setResults] = useState<GeocodingResult[]>([]);
  const searchRequest = useRef<AbortController | null>(null);
  useLayoutEffect(() => () => searchRequest.current?.abort(), []);
  const [searchBusy, setSearchBusy] = useState(false);
  const [searchError, setSearchError] = useState<string>();
  const [ownerPassword, setOwnerPassword] = useDevicePassword(authority, expert);
  const { busy, submit: submitConfiguration, message, failure, clearResult } =
    useConfigurationTransaction(configuration.revision, onConfigurationChanged);

  useLayoutEffect(() => {
    const next: Record<string, ConfigurationMutationValue> = {};
    for (const candidate of editableSettings) {
      const value = currentValue(candidate);
      if (value !== undefined) next[candidate.key] = value;
    }
    const previous = acceptedValues.current;
    acceptedValues.current = next;
    setDraft((current) => Object.fromEntries(Object.entries(next).map(([key, value]) =>
      [key, value === previous[key] ? current[key] ?? value : value])));
  }, [configuration.revision]);

  useLayoutEffect(() => setLatitude(String(activeLocation.latitude ?? '')), [activeLocation.latitude]);
  useLayoutEffect(() => setLongitude(String(activeLocation.longitude ?? '')), [activeLocation.longitude]);
  useLayoutEffect(() => setSuggestedTimeZone(undefined),
    [activeLocation.latitude, activeLocation.longitude]);
  useLayoutEffect(() => setOwnerPassword(''), [configuration.revision]);

  const numericLatitude = latitude.trim() ? Number(latitude) : NaN;
  const numericLongitude = longitude.trim() ? Number(longitude) : NaN;
  const coordinatesValid = Number.isFinite(numericLatitude) && numericLatitude >= -90 &&
    numericLatitude <= 90 && Number.isFinite(numericLongitude) && numericLongitude >= -180 &&
    numericLongitude <= 180;
  const locationUntouched = !latitude.trim() && !longitude.trim() &&
    activeLocation.latitude === null && activeLocation.longitude === null;
  const locationValid = !locationAvailable || locationUntouched || coordinatesValid;
  const brightnessIssue = brightnessError(settings, draft);
  const updates: Record<string, ConfigurationMutationValue> = {};
  for (const candidate of settings) {
    if (isBrightness(candidate.key) && !brightnessVisible(candidate.key, draft['brightness.mode'])) continue;
    const value = draft[candidate.key];
    if (value !== undefined && value !== currentValue(candidate)) updates[candidate.key] = value;
  }
  if (locationAvailable && coordinatesValid && numericLatitude !== activeLocation.latitude) {
    updates['system.location.latitude'] = numericLatitude;
  }
  if (locationAvailable && coordinatesValid && numericLongitude !== activeLocation.longitude) {
    updates['system.location.longitude'] = numericLongitude;
  }
  const invalidText = settings.find((candidate) => {
    const value = updates[candidate.key];
    if (candidate.type !== 'utf8' || typeof value !== 'string') return false;
    const size = byteLength(value);
    return size < candidate.minimum_size || size > candidate.maximum_size;
  });
  const dirty = Object.keys(updates).length !== 0;
  const disabled = busy || (authority !== 'configured' && authority !== 'open');

  const update = (key: string, value: ConfigurationMutationValue) => {
    setDraft((current) => ({ ...current, [key]: value }));
    clearResult();
  };

  const search = async () => {
    const normalized = query.trim();
    if (normalized.length < 2) {
      setSearchError('Enter at least two characters.');
      return;
    }
    const request = new AbortController();
    searchRequest.current?.abort();
    searchRequest.current = request;
    setSearchBusy(true);
    setResults([]);
    setSearchError(undefined);
    try {
      const language = (navigator.language.split('-')[0] || 'en').toLowerCase();
      const matches = await searchLocations(normalized, language, request.signal);
      if (request.signal.aborted) return;
      setResults(matches);
      if (!matches.length) setSearchError('No matching locations found.');
    } catch (reason) {
      if (request.signal.aborted) return;
      setSearchError(reason instanceof Error && reason.name === 'TimeoutError'
        ? 'Location search timed out. Enter coordinates manually or try again.'
        : 'Location search failed. Enter coordinates manually or try again.');
    } finally {
      if (searchRequest.current === request) {
        searchRequest.current = null;
        setSearchBusy(false);
      }
    }
  };

  const chooseLocation = (result: GeocodingResult) => {
    setLatitude(String(result.latitude));
    setLongitude(String(result.longitude));
    setSuggestedTimeZone(result.timezone);
    setResults([]);
    clearResult();
  };

  const submit = async (event: TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || disabled || invalidText || !locationValid || brightnessIssue) return;
    await submitConfiguration({
      ...(authority === 'configured' ? { owner_password: ownerPassword } : {}),
      updates,
    }, 'Settings applied and saved.', () => {
      setOwnerPassword('');
    });
  };

  const mode = setting(configuration, 'brightness.mode')?.active;
  return <SettingsRow id="device-settings-title" title="Display and location"
    value={mode === 'automatic' ? 'Auto brightness'
      : mode === 'scheduled' ? 'Scheduled' : mode === 'fixed' ? 'Fixed brightness' : undefined}>
    <div>
      <p>Changes in this section are validated, applied, and saved together.</p>
    </div>
    {settings.length === 0 && !locationAvailable &&
      <div class="d-alert d-alert-soft">No configurable preferences are enabled.</div>}
    {(settings.length !== 0 || locationAvailable) && <form class="grid gap-3" onSubmit={(event) => void submit(event)}>
      {draft['brightness.mode'] && <BrightnessFields settings={settings} draft={draft} update={update}
        disabled={disabled} error={brightnessIssue} />}
      {locationAvailable && <section class="d-card d-card-border grid gap-3 bg-base-300 p-4">
        <div>
          <h4>Location</h4>
          <p>Used for weather. Brightness schedules use the device time zone. Search runs in this browser.</p>
        </div>
        <div class="grid gap-3">
          <label class="grid gap-1.5 text-sm text-base-content/80">Find a location
            <input class="d-input w-full placeholder:text-base-content/70" value={query} onInput={(event) => setQuery(event.currentTarget.value)}
              onKeyDown={(event) => {
                if (event.key === 'Enter') {
                  event.preventDefault();
                  void search();
                }
              }}
              placeholder="City or postal code" disabled={searchBusy} />
          </label>
          <button class="d-btn d-btn-soft" type="button" onClick={() => {
            if (searchBusy) searchRequest.current?.abort();
            else void search();
          }}>
            {searchBusy ? 'Cancel search' : 'Search'}
          </button>
          {searchError && <div class="d-alert d-alert-soft d-alert-error" role="alert">{searchError}</div>}
          {results.length !== 0 && <ul class="d-list m-0 p-0">
            {results.map((result) => <li key={result.id}>
              <button class="d-btn d-btn-ghost h-auto w-full flex-col items-start text-left"
                type="button" onClick={() => chooseLocation(result)}>
                <strong>{geocodingResultLabel(result)}</strong>
                <small>{result.latitude.toFixed(4)}, {result.longitude.toFixed(4)} · {result.timezone ?? 'time zone unknown'}</small>
              </button>
            </li>)}
          </ul>}
        </div>
        <div class="grid grid-cols-1 gap-3 sm:grid-cols-2">
          <label class="grid gap-1.5 text-sm text-base-content/80">Latitude
            <input class="d-input w-full" type="number" min="-90" max="90" step="0.000001" value={latitude}
              onInput={(event) => { setLatitude(event.currentTarget.value); clearResult(); }}
              disabled={disabled} />
          </label>
          <label class="grid gap-1.5 text-sm text-base-content/80">Longitude
            <input class="d-input w-full" type="number" min="-180" max="180" step="0.000001" value={longitude}
              onInput={(event) => { setLongitude(event.currentTarget.value); clearResult(); }}
              disabled={disabled} />
          </label>
        </div>
        {!locationValid && <div class="d-alert d-alert-soft d-alert-error">Enter valid latitude and longitude.</div>}
        {suggestedTimeZone && <div class="d-alert d-alert-soft d-alert-info">
          <span>Location suggests <strong>{suggestedTimeZone}</strong>. Current draft: {String(draft['system.time_zone'] ?? 'Etc/UTC')}.</span>
          <button class="d-btn d-btn-soft" type="button" onClick={() => update('system.time_zone', suggestedTimeZone)}
            disabled={disabled || suggestedTimeZone === draft['system.time_zone']}>
            {suggestedTimeZone === draft['system.time_zone'] ? 'Time zone selected' : 'Use suggested time zone'}
          </button>
        </div>}
      </section>}
      <div class="d-list mt-4">
        {settings.filter(candidate => !isBrightness(candidate.key)).map((candidate) => <label
          class={candidate.key === 'system.time_zone'
            ? 'grid min-w-0 gap-2 p-4 sm:grid-cols-[minmax(0,1fr)_minmax(12rem,1fr)] sm:items-start sm:gap-4'
            : 'd-list-row items-start'}
          key={candidate.key}
        >
          <span class="d-list-col-grow grid min-w-0 gap-1">
            <strong>{labels[candidate.key] ?? candidate.key}</strong>
            <small>Default: {defaultText(candidate)} · {candidate.disclosure}</small>
            {candidate.key === 'system.time_zone' && (timeZoneCatalog
              ? <small>{timeZoneCatalog.count} IANA zones · {timeZoneCatalog.catalog_version}</small>
              : <small>{String(draft[candidate.key] ?? candidate.active ?? 'Unavailable')}</small>)}
            {candidate.key === 'system.time_zone' && timeZoneCatalogError &&
              <small role="alert">{timeZoneCatalogError}</small>}
          </span>
          {candidate.type === 'enumerated' && <select class="d-select w-full"
            value={String(draft[candidate.key] ?? '')}
            onChange={(event) => update(candidate.key, event.currentTarget.value)}
            disabled={disabled}
          >
            {candidate.options.map((option) => <option value={option} key={option}>
              {identifierLabel(option)}
            </option>)}
          </select>}
          {candidate.type === 'boolean' && <input class="d-checkbox d-checkbox-sm"
            type="checkbox"
            checked={draft[candidate.key] === true}
            onChange={(event) => update(candidate.key, event.currentTarget.checked)}
            disabled={disabled}
          />}
          {candidate.type === 'utf8' && candidate.key === 'system.time_zone' && (timeZoneCatalog
            ? <select class="d-select w-full min-w-0" aria-label="Time zone"
              value={String(draft[candidate.key] ?? '')}
              onChange={(event) => update(candidate.key, event.currentTarget.value)}
              disabled={disabled}
            >
              {timeZoneCatalog.zones.map((zone) => <option value={zone} key={zone}>{zone}</option>)}
            </select>
            : <button class="d-btn d-btn-soft" type="button" aria-label="Load time zones"
              disabled={timeZoneCatalogLoading} onClick={onLoadTimeZones}>
              {timeZoneCatalogLoading ? 'Loading time zones…' : 'Load time zones'}
            </button>)}
          {candidate.type === 'utf8' && candidate.key !== 'system.time_zone' && <input class="d-input w-full"
            value={String(draft[candidate.key] ?? '')}
            maxlength={candidate.maximum_size}
            onInput={(event) => update(candidate.key, event.currentTarget.value)}
            disabled={disabled}
          />}
        </label>)}
      </div>
      {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">Device password confirmation
        <PasswordInput value={ownerPassword} onValue={(value) => { setOwnerPassword(value); clearResult(); }} maxLength={64}
          autoComplete="current-password" required={dirty} disabled={disabled} />
      </label>}
      {invalidText && <p class="text-sm text-error" role="alert">
        {labels[invalidText.key] ?? identifierLabel(invalidText.key)} must contain {invalidText.minimum_size}–{invalidText.maximum_size} UTF-8 bytes.
      </p>}
      <button class="d-btn d-btn-primary" type="submit" disabled={disabled || !dirty || !!invalidText || !locationValid || !!brightnessIssue}>
        {busy ? 'Applying settings…' : 'Apply preference changes'}
      </button>
      {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
      {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
    </form>}
  </SettingsRow>;
}
