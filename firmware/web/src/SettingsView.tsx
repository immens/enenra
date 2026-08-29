import type { JSX } from 'preact';
import { useState } from 'preact/hooks';

import {
  mutateOwnerPassword, OwnerPasswordMutationError,
} from './api';
import { DevicePreferencesForm } from './DevicePreferencesForm';
import { EvaluatorProfileSettingsForm } from './EvaluatorProfileSettingsForm';
import { MqttSettingsForm } from './MqttSettingsForm';
import { ManualTimeSyncForm } from './ManualTimeSyncForm';
import { NetworkSettingsForm } from './NetworkSettingsForm';
import { PasswordInput } from './PasswordInput';
import { WeatherSettingsForm } from './WeatherSettingsForm';
import type {
  ConfigurationResponse, SystemHealthResponse, SystemTimeResponse, TimeZoneCatalogResponse,
} from './types';

interface SettingsViewProps {
  configuration?: ConfigurationResponse;
  timeZoneCatalog?: TimeZoneCatalogResponse;
  timeZoneCatalogError?: string;
  systemTime?: SystemTimeResponse;
  error?: string;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onExpertChange: (enabled: boolean) => void;
  onAuthorityChanged: () => void;
  onConfigurationChanged: () => void;
  onSystemTimeChanged: () => Promise<void>;
}

const passwordFailureText = (reason: unknown) => {
  if (!(reason instanceof OwnerPasswordMutationError)) {
    return 'The device password request could not be completed.';
  }
  switch (reason.statusCode) {
    case 400:
      return 'Check that the new password is 8–64 UTF-8 bytes and try again.';
    case 401:
      return 'The current password is incorrect.';
    case 409:
      return 'Authorization state changed. Refreshing the current state may be required.';
    case 429:
      return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503:
      return 'Device password verification is temporarily unavailable. Review diagnostics.';
    default:
      return `The device password request failed (HTTP ${reason.statusCode}).`;
  }
};

export function SettingsView({
  configuration, timeZoneCatalog, timeZoneCatalogError, systemTime, error, expert, authority,
  onExpertChange, onAuthorityChanged,
  onConfigurationChanged, onSystemTimeChanged,
}: SettingsViewProps) {
  const [passwordBusy, setPasswordBusy] = useState(false);
  const [passwordMessage, setPasswordMessage] = useState<string>();
  const [passwordError, setPasswordError] = useState<string>();

  const submitPassword = async (
    event: JSX.TargetedSubmitEvent<HTMLFormElement>,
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

    setPasswordBusy(true);
    setPasswordMessage(undefined);
    setPasswordError(undefined);
    try {
      await mutateOwnerPassword(transaction, {
        ...(transaction === 'create' ? {} : { current_password: currentPassword }),
        new_password: newPassword,
      });
      setPasswordMessage('Device password updated.');
      onAuthorityChanged();
    } catch (reason) {
      setPasswordError(passwordFailureText(reason));
    } finally {
      form.reset();
      setPasswordBusy(false);
    }
  };

  return <section class="settings-panel" aria-label="Device settings">
    <div class="panel-heading settings-heading">
      <div>
        <p class="eyebrow">Configuration</p>
        <h2>Settings</h2>
        <p class="settings-intro">Connectivity, access protection, and device preferences.</p>
      </div>
      <button
        class={`expert-toggle ${expert ? 'active' : ''}`}
        type="button"
        aria-pressed={expert}
        onClick={() => onExpertChange(!expert)}
      >Expert {expert ? 'on' : 'off'}</button>
    </div>

    <p class="settings-note">Secrets are write-only and are never returned by the device.</p>
    {error && <div class="settings-error">{error}</div>}
    {!configuration && !error && <div class="settings-empty">Loading configuration…</div>}
    {configuration?.state === 'starting' && <div class="settings-empty">Configuration is not ready.</div>}

    <div class="settings-layout">
      {configuration?.state === 'ready' && <NetworkSettingsForm
        configuration={configuration}
        expert={expert}
        authority={authority}
        onConfigurationChanged={onConfigurationChanged}
      />}

      <section id="owner-password" class="owner-password" aria-labelledby="owner-password-title"
        tabindex={-1}>
          <div>
            <p class="eyebrow">Authorization</p>
            <h3 id="owner-password-title">Device password</h3>
            <p>Used only to confirm state-changing requests. There is no login or browser session.</p>
          </div>

          {authority === 'open' && <form onSubmit={(event) => void submitPassword(event, 'create')}>
            <label>New password
              <PasswordInput name="new_password" minLength={8} maxLength={64}
                autoComplete="new-password" required disabled={passwordBusy} />
            </label>
            <label>Confirm new password
              <PasswordInput name="new_password_confirmation" minLength={8} maxLength={64}
                autoComplete="new-password" required disabled={passwordBusy} />
            </label>
            <button type="submit" disabled={passwordBusy}>Set device password</button>
          </form>}

        {authority === 'configured' && <form onSubmit={(event) => void submitPassword(event, 'replace')}>
          <h4>Replace password</h4>
          <label>Current password
            <PasswordInput name="current_password" maxLength={64}
              autoComplete="current-password" required disabled={passwordBusy} />
          </label>
          <label>New password
            <PasswordInput name="new_password" minLength={8} maxLength={64}
              autoComplete="new-password" required disabled={passwordBusy} />
          </label>
          <label>Confirm new password
            <PasswordInput name="new_password_confirmation" minLength={8} maxLength={64}
              autoComplete="new-password" required disabled={passwordBusy} />
          </label>
          <button type="submit" disabled={passwordBusy}>Replace password</button>
        </form>}

          {(authority === 'starting' || authority === undefined) &&
            <div class="settings-empty">Loading device-password state…</div>}
          {authority === 'failed_closed' && <div class="settings-error">
            Device password verification failed closed. Remote recovery is intentionally unavailable.
          </div>}
          {passwordMessage && <div class="password-result success" role="status">{passwordMessage}</div>}
          {passwordError && <div class="password-result error" role="alert">{passwordError}</div>}
      </section>

      {configuration?.state === 'ready' && <DevicePreferencesForm
        configuration={configuration}
        timeZoneCatalog={timeZoneCatalog}
        timeZoneCatalogError={timeZoneCatalogError}
        expert={expert}
        authority={authority}
        onConfigurationChanged={onConfigurationChanged}
      />}

      <ManualTimeSyncForm time={systemTime} authority={authority}
        onTimeChanged={onSystemTimeChanged} />

      {configuration?.state === 'ready' && <WeatherSettingsForm
        configuration={configuration}
        expert={expert}
        authority={authority}
        onConfigurationChanged={onConfigurationChanged}
      />}

      {configuration?.state === 'ready' && <MqttSettingsForm
        configuration={configuration}
        expert={expert}
        authority={authority}
        onConfigurationChanged={onConfigurationChanged}
      />}

      {configuration?.state === 'ready' && expert && <EvaluatorProfileSettingsForm
        configuration={configuration}
        authority={authority}
        onConfigurationChanged={onConfigurationChanged}
      />}
    </div>
  </section>;
}
