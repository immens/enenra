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

interface MqttSettingsFormProps {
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

export function MqttSettingsForm({
  configuration, expert, authority, onConfigurationChanged,
}: MqttSettingsFormProps) {
  const enabledSetting = setting(configuration, 'mqtt.enabled');
  const hostSetting = setting(configuration, 'mqtt.broker_host');
  const portSetting = setting(configuration, 'mqtt.broker_port');
  const usernameSetting = setting(configuration, 'mqtt.username');
  const passwordSetting = setting(configuration, 'mqtt.password');
  const intervalSetting = setting(configuration, 'mqtt.publish_interval');
  const available = enabledSetting && hostSetting && portSetting && usernameSetting &&
    passwordSetting && intervalSetting;
  const active = useMemo(() => ({
    enabled: scalar(enabledSetting?.active) === true,
    host: String(scalar(hostSetting?.active) ?? ''),
    port: String(scalar(portSetting?.active) ?? '1883'),
    username: String(scalar(usernameSetting?.active) ?? ''),
    interval: String(scalar(intervalSetting?.active) ?? '60_seconds'),
    passwordConfigured: passwordSetting?.configured === true,
  }), [configuration.revision]);

  const [enabled, setEnabled] = useState(active.enabled);
  const [host, setHost] = useState(active.host);
  const [port, setPort] = useState(active.port);
  const [username, setUsername] = useState(active.username);
  const [interval, setInterval] = useState(active.interval);
  const [newPassword, setNewPassword] = useState('');
  const [clearPassword, setClearPassword] = useState(false);
  const [ownerPassword, setOwnerPassword] = useState('');
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();

  useEffect(() => {
    setEnabled(active.enabled);
    setHost(active.host);
    setPort(active.port);
    setUsername(active.username);
    setInterval(active.interval);
    setNewPassword('');
    setClearPassword(false);
    setOwnerPassword('');
    setMessage(undefined);
    setFailure(undefined);
  }, [configuration.revision]);

  const updates: Record<string, ConfigurationMutationValue> = {};
  if (enabled !== active.enabled) updates['mqtt.enabled'] = enabled;
  if (host !== active.host) updates['mqtt.broker_host'] = host;
  if (port !== active.port) updates['mqtt.broker_port'] = port;
  if (username !== active.username) updates['mqtt.username'] = username;
  if (interval !== active.interval) updates['mqtt.publish_interval'] = interval;
  if (newPassword.length !== 0) updates['mqtt.password'] = newPassword;
  else if (clearPassword) updates['mqtt.password'] = '';
  const dirty = Object.keys(updates).length !== 0;
  const disabled = busy || authority === 'failed_closed' || authority === 'starting';
  const parsedPort = Number.parseInt(port, 10);
  const portValid = /^\d{1,5}$/.test(port) && parsedPort >= 1 && parsedPort <= 65_535;
  const passwordWillExist = newPassword.length !== 0 ||
    (active.passwordConfigured && !clearPassword);
  const brokerValid = !enabled || host.trim().length !== 0;
  const credentialsValid = !passwordWillExist || username.length !== 0;
  const valid = portValid && brokerValid && credentialsValid;

  const clearResult = () => {
    setMessage(undefined);
    setFailure(undefined);
  };

  const submit = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || disabled || !valid) return;
    const clientRequestId = createClientRequestId();
    setBusy(true);
    setMessage('Submitting one atomic MQTT settings change…');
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
      setMessage('Accepted. Applying and saving MQTT settings…');
    } catch (reason) {
      if (reason instanceof ConfigurationMutationError) {
        setOwnerPassword('');
        setNewPassword('');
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
    setNewPassword('');
    setBusy(false);
    if (!operation) {
      setMessage(undefined);
      setFailure('The device did not publish a result in time. Refresh to verify the active settings.');
    } else if (operation.state === 'succeeded') {
      setFailure(undefined);
      setMessage('MQTT settings applied and saved.');
      onConfigurationChanged();
    } else {
      setMessage(undefined);
      setFailure(configurationOperationFailureText(operation));
      if (operation.status === 'revision_conflict') onConfigurationChanged();
    }
  };

  if (!available) {
    return <section class="d-card d-card-border grid gap-4 bg-base-200 p-5"><div class="d-alert d-alert-soft">
      MQTT configuration is unavailable in this firmware.
    </div></section>;
  }

  return <section class="d-card d-card-border grid gap-4 bg-base-200 p-5" aria-labelledby="mqtt-settings-title">
    <div>
      <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Local integration</p>
      <h3 id="mqtt-settings-title">MQTT telemetry</h3>
      <p>Publishes retained station state to a trusted plaintext broker on the local LAN.</p>
    </div>

    <form class="grid gap-3" onSubmit={(event) => void submit(event)}>
      <label class="flex cursor-pointer items-center gap-3"><input class="d-checkbox d-checkbox-sm" type="checkbox" checked={enabled}
        onChange={(event) => { setEnabled(event.currentTarget.checked); clearResult(); }}
        disabled={disabled} /> Enable MQTT</label>
      <label class="grid gap-1.5 text-sm text-base-content/80">Broker host
        <input class="d-input w-full" value={host} maxlength={hostSetting.maximum_size}
          placeholder="broker.local" autoComplete="off" disabled={disabled}
          onInput={(event) => { setHost(event.currentTarget.value); clearResult(); }} />
      </label>
      <label class="grid gap-1.5 text-sm text-base-content/80">Broker port
        <input class="d-input w-full" value={port} maxlength={portSetting.maximum_size} inputMode="numeric"
          pattern="[0-9]{1,5}" disabled={disabled}
          onInput={(event) => { setPort(event.currentTarget.value); clearResult(); }} />
      </label>
      <label class="grid gap-1.5 text-sm text-base-content/80">Broker username <small>Optional unless the broker password is set.</small>
        <input class="d-input w-full" value={username} maxlength={usernameSetting.maximum_size}
          autoComplete="username" disabled={disabled}
          onInput={(event) => { setUsername(event.currentTarget.value); clearResult(); }} />
      </label>
      <label class="grid gap-1.5 text-sm text-base-content/80">New broker password <small>
        {active.passwordConfigured ? 'A password is stored. Leave blank to keep it.'
          : 'No broker password is stored. Leave blank for anonymous access.'}
      </small>
        <PasswordInput value={newPassword} onValue={(value) => {
          setNewPassword(value);
          if (value.length !== 0) setClearPassword(false);
          clearResult();
        }} maxLength={passwordSetting.maximum_size} autoComplete="new-password" disabled={disabled} />
      </label>
      {active.passwordConfigured && <label class="flex cursor-pointer items-center gap-3"><input class="d-checkbox d-checkbox-sm" type="checkbox"
        checked={clearPassword} disabled={disabled || newPassword.length !== 0}
        onChange={(event) => { setClearPassword(event.currentTarget.checked); clearResult(); }} />
        Clear the stored broker password</label>}
      {expert && <label class="grid gap-1.5 text-sm text-base-content/80">Publish interval
        <select class="d-select w-full" value={interval} disabled={disabled}
          onChange={(event) => { setInterval(event.currentTarget.value); clearResult(); }}>
          {intervalSetting.options.map((option) => <option value={option} key={option}>
            {identifierLabel(option)}
          </option>)}
        </select>
      </label>}
      {!brokerValid && <div class="d-alert d-alert-soft d-alert-error">A broker host is required while MQTT is enabled.</div>}
      {!portValid && <div class="d-alert d-alert-soft d-alert-error">Broker port must be between 1 and 65535.</div>}
      {!credentialsValid && <div class="d-alert d-alert-soft d-alert-error">A broker password requires a username.</div>}
      {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">Device password confirmation
        <PasswordInput value={ownerPassword} onValue={setOwnerPassword} maxLength={64}
          autoComplete="current-password" required={dirty} disabled={disabled} />
      </label>}
      <button class="d-btn d-btn-primary" type="submit" disabled={disabled || !dirty || !valid}>
        {busy ? 'Applying MQTT settings…' : 'Apply MQTT settings'}
      </button>
      {message && <div class="d-alert d-alert-soft d-alert-info" role="status">{message}</div>}
      {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
    </form>
  </section>;
}
