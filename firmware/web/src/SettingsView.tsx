import type { JSX } from 'preact';
import { useState } from 'preact/hooks';

import {
  mutateOwnerPassword, OwnerPasswordMutationError,
} from './api';
import type {
  ConfigurationResponse, ConfigurationSetting, ConfigurationValue, NetworkIpTimeProfile,
  SystemHealthResponse,
} from './types';

const labels: Record<string, string> = {
  'indicator.brightness_level': 'Indicator brightness',
  'network.station.ssid': 'Wi-Fi network',
  'network.station.passphrase': 'Wi-Fi passphrase',
  'network.station.hidden': 'Hidden network',
  'network.station.ip_time_profile': 'IP and time profile',
};

const isNetworkProfile = (value: ConfigurationValue): value is NetworkIpTimeProfile =>
  typeof value === 'object' && value !== null && 'assignment' in value;

const networkProfileText = (profile: NetworkIpTimeProfile) => {
  const address = profile.assignment === 'dhcp'
    ? 'DHCP'
    : `${profile.static_ipv4.address}/${profile.static_ipv4.prefix_length}`;
  const time = profile.sntp_servers.length === 0
    ? 'SNTP automatic'
    : `SNTP ${profile.sntp_servers.join(', ')}`;
  return `${address} · ${time}`;
};

const valueText = (setting: ConfigurationSetting, value: ConfigurationValue) => {
  if (setting.sensitivity === 'secret') {
    return setting.configured ? 'Configured · value hidden' : 'Not configured';
  }
  if (isNetworkProfile(value)) return networkProfileText(value);
  if (typeof value === 'boolean') return value ? 'Enabled' : 'Disabled';
  if (typeof value === 'string') return value || 'Not configured';
  return 'Unavailable';
};

interface SettingsViewProps {
  configuration?: ConfigurationResponse;
  error?: string;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onExpertChange: (enabled: boolean) => void;
  onAuthorityChanged: () => void;
}

const passwordFailureText = (reason: unknown) => {
  if (!(reason instanceof OwnerPasswordMutationError)) {
    return 'The owner password request could not be completed.';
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
      return 'Owner authorization is temporarily unavailable. Review diagnostics.';
    default:
      return `The owner password request failed (HTTP ${reason.statusCode}).`;
  }
};

export function SettingsView({
  configuration, error, expert, authority, onExpertChange, onAuthorityChanged,
}: SettingsViewProps) {
  const settings = (configuration?.settings ?? [])
    .filter((setting) => expert || setting.disclosure === 'ordinary');
  const [passwordBusy, setPasswordBusy] = useState(false);
  const [passwordMessage, setPasswordMessage] = useState<string>();
  const [passwordError, setPasswordError] = useState<string>();

  const submitPassword = async (
    event: JSX.TargetedSubmitEvent<HTMLFormElement>,
    transaction: 'create' | 'replace' | 'remove',
  ) => {
    event.preventDefault();
    const form = event.currentTarget;
    const fields = new FormData(form);
    const currentPassword = String(fields.get('current_password') ?? '');
    const newPassword = String(fields.get('new_password') ?? '');
    const confirmation = String(fields.get('new_password_confirmation') ?? '');
    if (transaction !== 'remove' && newPassword !== confirmation) {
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
        ...(transaction === 'remove' ? {} : { new_password: newPassword }),
      });
      setPasswordMessage(transaction === 'remove'
        ? 'Owner password removed. Device changes are currently open.'
        : 'Owner password updated.');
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
        <h2>Current settings</h2>
      </div>
      <button
        class={`expert-toggle ${expert ? 'active' : ''}`}
        type="button"
        aria-pressed={expert}
        onClick={() => onExpertChange(!expert)}
      >Expert {expert ? 'on' : 'off'}</button>
    </div>

    <p class="settings-note">Configuration values are read-only in this slice · secrets are never returned by the device.</p>
    {error && <div class="settings-error">{error}</div>}
    {!configuration && !error && <div class="settings-empty">Loading configuration…</div>}
    {configuration?.state === 'starting' && <div class="settings-empty">Configuration is not ready.</div>}

    <section class="owner-password" aria-labelledby="owner-password-title">
      <div>
        <p class="eyebrow">Authorization</p>
        <h3 id="owner-password-title">Owner password</h3>
        <p>Used only to confirm state-changing requests. There is no login or browser session.</p>
      </div>

      {authority === 'open' && <form onSubmit={(event) => void submitPassword(event, 'create')}>
        <label>New password
          <input name="new_password" type="password" minlength={8} maxlength={64}
            autocomplete="new-password" required disabled={passwordBusy} />
        </label>
        <label>Confirm new password
          <input name="new_password_confirmation" type="password" minlength={8} maxlength={64}
            autocomplete="new-password" required disabled={passwordBusy} />
        </label>
        <button type="submit" disabled={passwordBusy}>Set owner password</button>
      </form>}

      {authority === 'configured' && <div class="owner-password-actions">
        <form onSubmit={(event) => void submitPassword(event, 'replace')}>
          <h4>Replace password</h4>
          <label>Current password
            <input name="current_password" type="password" maxlength={64}
              autocomplete="current-password" required disabled={passwordBusy} />
          </label>
          <label>New password
            <input name="new_password" type="password" minlength={8} maxlength={64}
              autocomplete="new-password" required disabled={passwordBusy} />
          </label>
          <label>Confirm new password
            <input name="new_password_confirmation" type="password" minlength={8} maxlength={64}
              autocomplete="new-password" required disabled={passwordBusy} />
          </label>
          <button type="submit" disabled={passwordBusy}>Replace password</button>
        </form>
        <form class="danger-zone" onSubmit={(event) => void submitPassword(event, 'remove')}>
          <h4>Remove password</h4>
          <p>This reopens state-changing requests to anyone with local access.</p>
          <label>Current password
            <input name="current_password" type="password" maxlength={64}
              autocomplete="current-password" required disabled={passwordBusy} />
          </label>
          <button type="submit" disabled={passwordBusy}>Remove password</button>
        </form>
      </div>}

      {(authority === 'starting' || authority === undefined) &&
        <div class="settings-empty">Loading owner-authorization state…</div>}
      {authority === 'failed_closed' && <div class="settings-error">
        Owner authorization failed closed. Remote recovery is intentionally unavailable.
      </div>}
      {passwordMessage && <div class="password-result success" role="status">{passwordMessage}</div>}
      {passwordError && <div class="password-result error" role="alert">{passwordError}</div>}
    </section>

    <div class="setting-list">
      {settings.map((setting) => <article class="setting" key={setting.key}>
        <div class="setting-copy">
          <strong>{labels[setting.key] ?? setting.key}</strong>
          <span>{valueText(setting, setting.active)}</span>
          {setting.sensitivity === 'non_secret' && <small>
            Default: {valueText(setting, setting.default)}
          </small>}
        </div>
        <div class="setting-meta">
          <span>{setting.disclosure}</span>
          <span>{setting.mutability === 'live' ? 'live' : 'restart'}</span>
        </div>
      </article>)}
    </div>
  </section>;
}
