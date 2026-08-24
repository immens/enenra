import type {
  ConfigurationResponse, ConfigurationSetting, ConfigurationValue, NetworkIpTimeProfile,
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
  onExpertChange: (enabled: boolean) => void;
}

export function SettingsView({ configuration, error, expert, onExpertChange }: SettingsViewProps) {
  const settings = (configuration?.settings ?? [])
    .filter((setting) => expert || setting.disclosure === 'ordinary');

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

    <p class="settings-note">Read-only view · secret values are never returned by the device.</p>
    {error && <div class="settings-error">{error}</div>}
    {!configuration && !error && <div class="settings-empty">Loading configuration…</div>}
    {configuration?.state === 'starting' && <div class="settings-empty">Configuration is not ready.</div>}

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
