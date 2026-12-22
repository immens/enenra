import { SettingsRow } from './Disclosure';
import type { TargetedSubmitEvent } from 'preact';
import { submissionResponseTimeoutMs } from './operationReceipt';
import { useLayoutEffect, useRef, useState } from 'preact/hooks';

import {
  mutateOwnerPassword, MutationHttpError,
} from './api';
import { DevicePreferencesForm } from './DevicePreferencesForm';
import { EvaluatorProfileSettingsForm } from './EvaluatorProfileSettingsForm';
import { MqttSettingsForm } from './MqttSettingsForm';
import { ManualTimeSyncForm } from './ManualTimeSyncForm';
import { NetworkSettingsForm, type NetworkChange } from './NetworkSettingsForm';
import { PasswordInput } from './PasswordInput';
import { WeatherSettingsForm } from './WeatherSettingsForm';
import type {
  ConfigurationResponse, SystemHealthResponse, SystemTimeResponse, TimeZoneCatalogResponse,
  WeatherProviderChoice,
} from './types';

interface SettingsViewProps {
  configuration?: ConfigurationResponse;
  timeZoneCatalog?: TimeZoneCatalogResponse;
  timeZoneCatalogError?: string;
  timeZoneCatalogLoading: boolean;
  onLoadTimeZones: () => void;
  systemTime?: SystemTimeResponse;
  weatherProviders?: WeatherProviderChoice[];
  error?: string;
  timeError?: string;
  onRetry: () => void;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onAuthorityChanged: () => void;
  onConfigurationChanged: () => void;
  onNetworkConfigurationChanged: (change: NetworkChange) => void;
  onWeatherConfigurationChanged: () => void;
  onSystemTimeChanged: () => Promise<void>;
}

const passwordSizeError = 'The new password must be 8–64 UTF-8 bytes.';

export const settingsSplitView = window.matchMedia('(min-width: 64rem)');

function showPanel(layout: HTMLElement, selected?: HTMLDetailsElement) {
  const rows = layout.querySelectorAll<HTMLDetailsElement>('details.disclosure');
  const current = selected ?? layout.querySelector('details.disclosure[open]:focus-within')
    ?? layout.querySelector('details.disclosure[open]') ?? rows[0];
  for (const row of rows) row.open = row === current;
}

const passwordFailureText = (reason: unknown) => {
  if (!(reason instanceof MutationHttpError)) {
    return 'The device did not confirm the password change. Its outcome is unknown. Verify access before submitting again.';
  }
  switch (reason.statusCode) {
    case 400:
      return passwordSizeError;
    case 401:
      return 'The current password is incorrect.';
    case 409:
      return 'Authorization state changed. Refreshing the current state may be required.';
    case 429:
      return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503:
      return 'The device could not confirm the password change. Review diagnostics before trying again.';
    default:
      return `The device password request failed (HTTP ${reason.statusCode}).`;
  }
};

export function SettingsView({
  configuration, timeZoneCatalog, timeZoneCatalogError, timeZoneCatalogLoading, onLoadTimeZones,
  systemTime, weatherProviders, error, timeError, onRetry, expert, authority,
  onAuthorityChanged,
  onConfigurationChanged, onNetworkConfigurationChanged, onWeatherConfigurationChanged, onSystemTimeChanged,
}: SettingsViewProps) {
  const [passwordBusy, setPasswordBusy] = useState(false);
  const [passwordMessage, setPasswordMessage] = useState<string>();
  const [passwordError, setPasswordError] = useState<string>();
  const layout = useRef<HTMLDivElement>(null);

  useLayoutEffect(() => {
    const sync = () => {
      if (settingsSplitView.matches && layout.current && (configuration || error)) showPanel(layout.current);
    };
    sync();
    settingsSplitView.addEventListener('change', sync);
    return () => settingsSplitView.removeEventListener('change', sync);
  }, [configuration, error, expert]);

  const submitPassword = async (
    event: TargetedSubmitEvent<HTMLFormElement>,
    transaction: 'create' | 'replace',
  ) => {
    event.preventDefault();
    const form = event.currentTarget;
    const fields = new FormData(form);
    const currentPassword = String(fields.get('current_password') ?? '');
    const newPassword = String(fields.get('new_password') ?? '');
    const confirmation = String(fields.get('new_password_confirmation') ?? '');
    if (newPassword !== confirmation) {
      setPasswordMessage(undefined);
      setPasswordError('The new-password fields do not match.');
      return;
    }
    const bytes = new TextEncoder().encode(newPassword).length;
    if (bytes < 8 || bytes > 64) {
      setPasswordMessage(undefined);
      setPasswordError(passwordSizeError);
      return;
    }

    setPasswordBusy(true);
    setPasswordMessage(undefined);
    setPasswordError(undefined);
    const controller = new AbortController();
    const timeout = window.setTimeout(() => controller.abort(), submissionResponseTimeoutMs);
    try {
      await mutateOwnerPassword(transaction, {
        ...(transaction === 'create' ? {} : { current_password: currentPassword }),
        new_password: newPassword,
      }, controller.signal);
      setPasswordMessage('Device password updated.');
    } catch (reason) {
      setPasswordError(passwordFailureText(reason));
    } finally {
      onAuthorityChanged();
      window.clearTimeout(timeout);
      form.reset();
      setPasswordBusy(false);
    }
  };

  return <section class="settings-view grid gap-4" aria-label="Device settings">
    {(error || timeError) && <div class="d-alert d-alert-soft d-alert-error d-alert-vertical sm:d-alert-horizontal">
      <div role="alert">{[error, timeError].filter(Boolean).join(' · ')}</div>
      <button class="d-btn d-btn-soft" type="button" onClick={onRetry}>Retry settings reads</button>
    </div>}
    {!configuration && !error && <div class="d-alert d-alert-soft">Loading configuration…</div>}
    {configuration?.state === 'starting' && <div class="d-alert d-alert-soft">Configuration is not ready.</div>}

    <div ref={layout} class="settings-layout grid gap-8" onClick={event => {
      if (!settingsSplitView.matches || !(event.target instanceof Element)) return;
      const row = event.target.closest('.disclosure > summary')?.parentElement;
      if (!(row instanceof HTMLDetailsElement)) return;
      event.preventDefault();
      showPanel(event.currentTarget, row);
      if (event.currentTarget.getBoundingClientRect().top < 64) event.currentTarget.scrollIntoView();
    }}>
      <section aria-labelledby="settings-connectivity" class="row-group">
        <h2 id="settings-connectivity" class="section-anchor" tabIndex={-1}>Network and access</h2>
        {configuration?.state === 'ready' && <NetworkSettingsForm
          configuration={configuration}
          expert={expert}
          authority={authority}
          onConfigurationChanged={onNetworkConfigurationChanged}
        />}

        <SettingsRow title="Device password" id="owner-password"
          value={authority === 'configured' ? 'Set' : authority === 'open' ? 'Not set'
            : authority === 'failed_closed' ? 'Unavailable' : 'Checking…'}>
          <p>Used to confirm changes. There is no login or browser session.</p>
          {authority === 'open' && <form class="grid gap-3" onSubmit={(event) => void submitPassword(event, 'create')}>
            <label class="grid gap-1.5 text-sm text-base-content/80">New password
              <PasswordInput name="new_password"
                autoComplete="new-password" required disabled={passwordBusy} />
            </label>
            <label class="grid gap-1.5 text-sm text-base-content/80">Confirm new password
              <PasswordInput name="new_password_confirmation"
                autoComplete="new-password" required disabled={passwordBusy} />
            </label>
            <button class="d-btn d-btn-primary" type="submit" disabled={passwordBusy}>Set device password</button>
          </form>}

        {authority === 'configured' && <form class="grid gap-3" onSubmit={(event) => void submitPassword(event, 'replace')}>
          <label class="grid gap-1.5 text-sm text-base-content/80">Current password
            <PasswordInput name="current_password" maxLength={64}
              autoComplete="current-password" required disabled={passwordBusy} />
          </label>
          <label class="grid gap-1.5 text-sm text-base-content/80">New password
            <PasswordInput name="new_password"
              autoComplete="new-password" required disabled={passwordBusy} />
          </label>
          <label class="grid gap-1.5 text-sm text-base-content/80">Confirm new password
            <PasswordInput name="new_password_confirmation"
              autoComplete="new-password" required disabled={passwordBusy} />
          </label>
          <button class="d-btn d-btn-primary" type="submit" disabled={passwordBusy}>Replace password</button>
        </form>}

          {(authority === 'starting' || authority === undefined) &&
            <div class="d-alert d-alert-soft">Loading device-password state…</div>}
          {authority === 'failed_closed' && <div class="d-alert d-alert-soft d-alert-error">
            Device password verification failed closed. Remote recovery is intentionally unavailable.
          </div>}
          {passwordMessage && <div class="d-alert d-alert-soft d-alert-success" role="status">{passwordMessage}</div>}
          {passwordError && <div class="d-alert d-alert-soft d-alert-error" role="alert">{passwordError}</div>}
        </SettingsRow>
      </section>

      <section aria-labelledby="settings-device" class="row-group">
        <h2 id="settings-device" class="section-anchor" tabIndex={-1}>Device and services</h2>
        {configuration?.state === 'ready' && <DevicePreferencesForm
          configuration={configuration}
          timeZoneCatalog={timeZoneCatalog}
          timeZoneCatalogError={timeZoneCatalogError}
          timeZoneCatalogLoading={timeZoneCatalogLoading}
          onLoadTimeZones={onLoadTimeZones}
          expert={expert}
          authority={authority}
          onConfigurationChanged={onWeatherConfigurationChanged}
        />}

        <ManualTimeSyncForm time={systemTime} authority={authority}
          onTimeChanged={onSystemTimeChanged} />

        {configuration?.state === 'ready' && <WeatherSettingsForm
          configuration={configuration}
          providers={weatherProviders}
          expert={expert}
          authority={authority}
          onConfigurationChanged={onWeatherConfigurationChanged}
        />}

        {configuration?.state === 'ready' && <MqttSettingsForm
          configuration={configuration}
          expert={expert}
          authority={authority}
          onConfigurationChanged={onConfigurationChanged}
        />}
      </section>

      {configuration?.state === 'ready' && expert && <section aria-labelledby="settings-expert" class="row-group">
        <h2 id="settings-expert" class="section-anchor" tabIndex={-1}>Room-condition profile</h2>
        <SettingsRow title="Assessment">
          <EvaluatorProfileSettingsForm
            configuration={configuration}
            authority={authority}
            onConfigurationChanged={onConfigurationChanged}
          />
        </SettingsRow>
      </section>}
    </div>
    <p class="text-sm text-base-content/70">Leaving Settings or saving another section discards unsaved edits.</p>
  </section>;
}
