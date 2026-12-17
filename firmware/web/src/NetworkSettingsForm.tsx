import { byteLength, unicastIpv4, validHost } from './settingsValidation';
import type { TargetedSubmitEvent } from 'preact';
import { useLayoutEffect, useState } from 'preact/hooks';

import {
  fetchNetworkConfigurationOperation, mutateNetworkCredentials, mutateNetworkProfile,
  MutationHttpError,
} from './api';
import type { OperationIdentity } from './operationReceipt';
import { PasswordInput, useDevicePassword } from './PasswordInput';
import { identifierLabel } from './presentation';
import { type RetainedReceipt, useRetainedOperation } from './useRetainedOperation';
import type {
  ConfigurationResponse, ConfigurationSetting, NetworkConfigurationOperationResponse,
  NetworkIpTimeProfile, SystemHealthResponse,
} from './types';

interface NetworkSettingsFormProps {
  configuration: ConfigurationResponse;
  expert: boolean;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onConfigurationChanged: (change: NetworkChange) => void;
}

export type NetworkChange = 'credentials' | 'profile';

const pendingOperationReceiptKey = 'enenra.network.pending-operation';

const safePositiveInteger = (value: number) => Number.isSafeInteger(value) && value > 0;
const usableIpv4 = (value: string | null | undefined): value is string => typeof value === 'string' &&
  /^(?:\d{1,3}\.){3}\d{1,3}$/.test(value) && value !== '0.0.0.0' &&
  value.split('.').every((octet) => String(Number(octet)) === octet && Number(octet) <= 255);

const readPendingOperationReceipt = (): RetainedReceipt<NetworkChange> | undefined => {
  try {
    const value = window.sessionStorage.getItem(pendingOperationReceiptKey);
    if (value === null) return undefined;
    const [context, clientRequestText, requestText] = value.split(':');
    const clientRequestId = Number(clientRequestText);
    const requestId = requestText === '' ? undefined : Number(requestText);
    if ((context !== 'credentials' && context !== 'profile') ||
        !safePositiveInteger(clientRequestId) ||
        (requestId !== undefined && !safePositiveInteger(requestId))) {
      savePendingOperationReceipt();
      return undefined;
    }
    return { context, clientRequestId, requestId };
  } catch {
    return undefined;
  }
};

const savePendingOperationReceipt = (receipt?: RetainedReceipt<NetworkChange>) => {
  try {
    if (receipt) {
      window.sessionStorage.setItem(pendingOperationReceiptKey,
        `${receipt.context}:${receipt.clientRequestId}:${receipt.requestId ?? ''}`);
    } else {
      window.sessionStorage.removeItem(pendingOperationReceiptKey);
    }
  } catch {
    // Browser storage is an optional recovery aid.
  }
};

const setting = (configuration: ConfigurationResponse, key: string): ConfigurationSetting | undefined =>
  configuration.settings.find((candidate) => candidate.key === key);

const profile = (configuration: ConfigurationResponse): NetworkIpTimeProfile => {
  const value = setting(configuration, 'network.station.ip_time_profile')?.active;
  if (typeof value === 'object' && value !== null && 'assignment' in value) return value;
  return {
    assignment: 'dhcp',
    static_ipv4: { address: '0.0.0.0', prefix_length: 0, gateway: null, dns: [] },
    sntp_servers: [],
  };
};

const endpointList = (value: string) => value
  .split(/[\s,]+/u)
  .map((item) => item.trim())
  .filter(Boolean);

const mutationFailureText = (reason: unknown) => {
  if (!(reason instanceof MutationHttpError)) {
    return 'The network request could not be submitted.';
  }
  switch (reason.statusCode) {
    case 400:
      return 'Check this section. One or more values were rejected.';
    case 401:
      return 'The device password is incorrect.';
    case 409:
      return 'Another network change is already in progress.';
    case 429:
      return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503:
      return 'Network configuration is temporarily unavailable. Review diagnostics.';
    default:
      return `The network request failed (HTTP ${reason.statusCode}).`;
  }
};

const operationFailureText = (operation: NetworkConfigurationOperationResponse) => {
  const platformFailure = () => {
    switch (operation.platform_failure) {
      case 'authentication_rejected': return 'Wi-Fi authentication failed. Check the new passphrase.';
      case 'association_rejected': return 'The access point rejected the connection or could not be found.';
      case 'ip_configuration_rejected': return 'The requested IP configuration could not be used.';
      case 'timed_out': return 'The candidate network did not become usable before the trial timeout.';
      case 'commit_failed': return 'The candidate connected, but persistent configuration could not be committed.';
      case 'platform_error': return 'The Wi-Fi subsystem could not start the candidate network. The previous network remains active.';
      default: return null;
    }
  };
  const typedPlatformFailure = platformFailure();
  if (typedPlatformFailure !== null) return typedPlatformFailure;
  if (operation.state === 'rejected') {
    switch (operation.start_status) {
      case 'stale_generation': return 'Settings changed since this page was loaded. Refresh and try again.';
      case 'invalid_candidate': return 'The submitted network settings are not valid.';
      case 'busy': return 'Another network change is already in progress.';
      case 'runtime_rejected': return `The network trial could not start (${identifierLabel(operation.runtime_status)}). The previous network remains active.`;
      default: return `The network change could not start (${identifierLabel(operation.start_status, 'Unknown')}).`;
    }
  }
  if (operation.status === 'persistence_outcome_unknown') {
    return 'The device could not confirm which network settings were saved. Restart the station and review the active settings.';
  }
  return `The previous network was restored (${identifierLabel(operation.status)}).`;
};

export function NetworkSettingsForm({
  configuration, expert, authority, onConfigurationChanged,
}: NetworkSettingsFormProps) {
  const [ssid, setSsid] = useState('');
  const [passphrase, setPassphrase] = useState('');
  const [hidden, setHidden] = useState(false);
  const [assignment, setAssignment] = useState<'dhcp' | 'static'>('dhcp');
  const [address, setAddress] = useState('0.0.0.0');
  const [prefixLength, setPrefixLength] = useState(24);
  const [gateway, setGateway] = useState('');
  const [dnsServers, setDnsServers] = useState('');
  const [sntpServers, setSntpServers] = useState('');
  const [credentialsOwnerPassword, setCredentialsOwnerPassword] = useDevicePassword(authority);
  const [profileOwnerPassword, setProfileOwnerPassword] = useDevicePassword(authority);
  const [operation, setOperation] = useState<NetworkConfigurationOperationResponse>();
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();
  const clearPasswords = () => {
    setPassphrase('');
    setCredentialsOwnerPassword('');
    setProfileOwnerPassword('');
  };
  const acceptedMessage = (change: NetworkChange) => change === 'credentials'
    ? 'Accepted. Testing the new Wi-Fi credentials and requesting an IP address…'
    : 'Accepted. Applying the IP and time profile with the stored Wi-Fi credentials…';
  const pending = useRetainedOperation({
    load: readPendingOperationReceipt,
    save: savePendingOperationReceipt,
    intervalMs: 1_000,
    timeoutMs: 45_000,
    read: async (signal) => (await fetchNetworkConfigurationOperation(signal)).value,
    submitted: (event, change) => {
      if (event.kind === 'accepted') {
        setMessage(acceptedMessage(change));
      } else {
        clearPasswords();
        if (event.kind === 'rejected') {
          setMessage(undefined);
          setFailure(mutationFailureText(event.reason));
        } else {
          setMessage('The submission response was interrupted. Checking the device for this operation…');
        }
      }
    },
    observe: (event, { context: change }) => {
      if (event.kind === 'waiting') return;
      if (event.kind === 'interrupted') {
        setMessage('Contact with Enenra was interrupted during the network change. This page will keep checking…');
        return;
      }
      if (event.kind === 'matching') {
        const current = event.value;
        setOperation(current);
        setFailure(undefined);
        if (current.state === 'succeeded') {
          clearPasswords();
          setMessage(change === 'credentials' ? 'Wi-Fi credentials accepted and saved.' : 'IP and time settings saved.');
          onConfigurationChanged(change);
          return 'done';
        }
        if (current.state === 'failed' || current.state === 'rejected') {
          clearPasswords();
          setMessage(undefined);
          setFailure(operationFailureText(current));
          return 'done';
        }
        setMessage(acceptedMessage(change));
        return;
      }
      clearPasswords();
      setMessage(undefined);
      setFailure(event.kind === 'missing'
        ? 'The accepted network operation was lost, likely because the device restarted. Review the active settings.'
        : event.kind === 'replaced'
          ? 'The accepted network operation is no longer available.'
          : 'The network change could not be confirmed. Review the active settings before trying again.');
      return 'done';
    },
  });
  const [activeChange, setActiveChange] = useState<NetworkChange | undefined>(pending.context);

  const activeProfile = profile(configuration);
  const activeSsid = setting(configuration, 'network.station.ssid')?.active;
  const activeHidden = setting(configuration, 'network.station.hidden')?.active;
  const activeDnsServers = activeProfile.static_ipv4.dns.join('\n');
  const activeSntpServers = activeProfile.sntp_servers.join('\n');
  useLayoutEffect(() => setSsid(typeof activeSsid === 'string' ? activeSsid : ''), [activeSsid]);
  useLayoutEffect(() => setHidden(activeHidden === true), [activeHidden]);
  useLayoutEffect(() => setAssignment(activeProfile.assignment), [activeProfile.assignment]);
  useLayoutEffect(() => setAddress(activeProfile.static_ipv4.address), [activeProfile.static_ipv4.address]);
  useLayoutEffect(() => setPrefixLength(activeProfile.static_ipv4.prefix_length || 24),
    [activeProfile.static_ipv4.prefix_length]);
  useLayoutEffect(() => setGateway(activeProfile.static_ipv4.gateway ?? ''), [activeProfile.static_ipv4.gateway]);
  useLayoutEffect(() => setDnsServers(activeDnsServers), [activeDnsServers]);
  useLayoutEffect(() => setSntpServers(activeSntpServers), [activeSntpServers]);
  useLayoutEffect(() => {
    clearPasswords();
  }, [configuration.revision]);

  const beginDraftEdit = () => {
    setMessage(undefined);
    setFailure(undefined);
    setOperation(undefined);
  };

  const beginOperation = (
    change: NetworkChange,
    send: (clientRequestId: number, signal: AbortSignal) => Promise<OperationIdentity>,
  ) => {
    setActiveChange(change);
    setMessage(change === 'credentials'
      ? 'Submitting the Wi-Fi credential change…'
      : 'Submitting the IP and time change…');
    setFailure(undefined);
    setOperation(undefined);
    return pending.start(change, send, (reason) => reason instanceof MutationHttpError);
  };

  const passphraseSize = byteLength(passphrase);
  const credentialsIssue = byteLength(ssid) > 32 ? 'Network name must fit in 32 UTF-8 bytes.'
    : passphrase && (passphraseSize < 8 || passphraseSize > 63)
      ? 'Wi-Fi passphrase must contain 8–63 UTF-8 bytes.' : '';

  const submitCredentials = async (event: TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (changesDisabled || credentialsIssue) return;
    const payload = {
      expected_revision: configuration.revision,
      ...(authority === 'configured' ? { owner_password: credentialsOwnerPassword } : {}),
      ssid,
      passphrase,
      hidden,
    };
    await beginOperation('credentials', (clientRequestId, signal) =>
      mutateNetworkCredentials({ ...payload, client_request_id: clientRequestId }, signal));
  };

  const submitProfile = async (event: TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (changesDisabled) return;
    const dns = endpointList(dnsServers);
    const sntp = endpointList(sntpServers);
    if (assignment === 'static') {
      const field = !unicastIpv4(address) ? 'Station address'
        : gateway && !unicastIpv4(gateway) ? 'Gateway'
        : dns.some((entry) => !unicastIpv4(entry)) ? 'DNS server' : undefined;
      if (field) {
        setActiveChange('profile');
        setFailure(`${field} must be a unicast IPv4 address with four decimal octets from 0 to 255.`);
        return;
      }
    }
    if (sntp.some((entry) => !validHost(entry, true))) {
      setActiveChange('profile');
      setFailure('Each SNTP server must be a DNS name or a decimal unicast IPv4 address (up to 253 characters).');
      return;
    }
    if (assignment === 'static' && dns.length > 2) {
      setActiveChange('profile');
      setFailure('At most two DNS servers may be configured.');
      return;
    }
    if (sntp.length > 3) {
      setActiveChange('profile');
      setFailure('At most three SNTP servers may be configured.');
      return;
    }
    const payload = {
      expected_revision: configuration.revision,
      ...(authority === 'configured' ? { owner_password: profileOwnerPassword } : {}),
      assignment,
      address: assignment === 'static' ? address : '0.0.0.0',
      prefix_length: assignment === 'static' ? prefixLength : 0,
      gateway: assignment === 'static' && gateway ? gateway : null,
      dns_servers: assignment === 'static' ? dns : [],
      sntp_servers: sntp,
    };
    await beginOperation('profile', (clientRequestId, signal) =>
      mutateNetworkProfile({ ...payload, client_request_id: clientRequestId }, signal));
  };

  const busy = pending.busy;
  const changesDisabled = busy || (authority !== 'configured' && authority !== 'open');
  const savedSsid = setting(configuration, 'network.station.ssid')?.active;
  const hasSavedNetwork = typeof savedSsid === 'string' && savedSsid.length > 0;
  const succeeded = operation?.state === 'succeeded';
  const stationIpv4 = succeeded && usableIpv4(operation.station_ipv4) ? operation.station_ipv4 : undefined;
  const mdnsName = succeeded && (stationIpv4 || hasSavedNetwork || activeChange === 'credentials') &&
    /^enenra-[0-9a-f]{6}\.local$/i.test(operation.mdns_name) ? operation.mdns_name : undefined;
  const phase = failure
    ? undefined
    : operation?.state === 'trial'
      ? 'The device accepted the request. Waiting for a usable IP address…'
      : operation?.state === 'committing'
        ? 'The network is usable. Saving this change…'
        : message;
  const result = (change: NetworkChange) => activeChange === change && <>
    {phase && <div class={succeeded ? 'd-alert d-alert-soft d-alert-success' : 'd-alert d-alert-soft d-alert-info'} role="status">
      <div class="grid gap-2">
        <p>{phase}</p>
        {(stationIpv4 || mdnsName) && <>
          <p>Once this device is on the station’s Wi-Fi network, open:</p>
          <div class="flex flex-wrap gap-x-4 gap-y-2">
            {stationIpv4 && <a class="underline" href={`http://${stationIpv4}/`}>{stationIpv4}</a>}
            {mdnsName && <a class="underline" href={`http://${mdnsName}/`}>{mdnsName}</a>}
          </div>
        </>}
      </div>
    </div>}
    {failure && <div class="d-alert d-alert-soft d-alert-error" role="alert">{failure}</div>}
  </>;

  return <div class="grid gap-4">
    <section class="d-card d-card-border grid gap-4 bg-base-200 p-5" aria-labelledby="network-credentials-title">
      <div>
        <h3 id="network-credentials-title">Wi-Fi credentials</h3>
        <p>The saved passphrase is never returned. Enter a complete new passphrase only when replacing the Wi-Fi credentials.</p>
      </div>
      <form class="grid gap-3" onSubmit={(event) => void submitCredentials(event)}>
        <div class="grid gap-3">
          <label class="grid gap-1.5 text-sm text-base-content/80">Network name (SSID)
            <input class="d-input w-full" value={ssid} onInput={(event) => {
              beginDraftEdit();
              setSsid(event.currentTarget.value);
            }} minlength={1} maxlength={32} autocomplete="off" required disabled={busy} />
          </label>
          <label class="grid gap-1.5 text-sm text-base-content/80">New Wi-Fi passphrase
            <PasswordInput value={passphrase} onEdit={beginDraftEdit} onValue={setPassphrase}
              maxLength={63} autoComplete="new-password" required disabled={busy} />
          </label>
          <label class="flex cursor-pointer items-center gap-3">
            <input class="d-checkbox d-checkbox-sm" checked={hidden} onChange={(event) => {
              beginDraftEdit();
              setHidden(event.currentTarget.checked);
            }} type="checkbox" disabled={busy} />
            Hidden network
          </label>
        </div>
        {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">Device password confirmation
          <PasswordInput value={credentialsOwnerPassword} onEdit={beginDraftEdit}
            onValue={setCredentialsOwnerPassword} maxLength={64} autoComplete="current-password"
            required disabled={busy} />
        </label>}
        {credentialsIssue && <p role="alert" class="text-sm text-error">{credentialsIssue}</p>}
        <button class="d-btn d-btn-primary" type="submit" disabled={changesDisabled || !!credentialsIssue}>
          {pending.submitting && activeChange === 'credentials'
            ? 'Submitting…'
            : busy && activeChange === 'credentials'
              ? 'Testing credentials…'
              : hasSavedNetwork ? 'Test and replace Wi-Fi' : 'Connect to Wi-Fi'}
        </button>
      </form>
      {result('credentials')}
    </section>

    <section class="d-card d-card-border grid gap-4 bg-base-200 p-5" aria-labelledby="network-profile-title">
      <div>
        <h3 id="network-profile-title">IP and time</h3>
        <p>This change reuses the saved Wi-Fi credentials inside the device. The Wi-Fi passphrase is neither requested nor transmitted.</p>
      </div>
      <form class="grid gap-3" onSubmit={(event) => void submitProfile(event)}>
        <label class="grid gap-1.5 text-sm text-base-content/80">Address assignment
          <select class="d-select w-full" value={assignment} onChange={(event) => {
            beginDraftEdit();
            setAssignment(event.currentTarget.value as 'dhcp' | 'static');
          }} disabled={busy}>
            <option value="dhcp">DHCP</option>
            <option value="static">Static IPv4</option>
          </select>
        </label>

        {assignment === 'static' && <fieldset class="d-fieldset d-fieldset-border gap-3 p-4">
          <legend class="d-fieldset-legend">Static IPv4</legend>
          <div class="grid gap-3">
            <label class="grid gap-1.5 text-sm text-base-content/80">Address
              <input class="d-input w-full" value={address} onInput={(event) => {
                beginDraftEdit();
                setAddress(event.currentTarget.value);
              }} inputmode="decimal" maxlength={15} required disabled={busy} />
            </label>
            <label class="grid gap-1.5 text-sm text-base-content/80">Prefix length
              <input class="d-input w-full" value={prefixLength} onInput={(event) => {
                beginDraftEdit();
                setPrefixLength(event.currentTarget.valueAsNumber);
              }} type="number" min={1} max={30} required disabled={busy} />
            </label>
            <label class="grid gap-1.5 text-sm text-base-content/80">Gateway (optional)
              <input class="d-input w-full" value={gateway} onInput={(event) => {
                beginDraftEdit();
                setGateway(event.currentTarget.value);
              }} inputmode="decimal" maxlength={15} disabled={busy} />
            </label>
            <label class="grid gap-1.5 text-sm text-base-content/80">DNS servers (up to two)
              <textarea class="d-textarea w-full" value={dnsServers} onInput={(event) => {
                beginDraftEdit();
                setDnsServers(event.currentTarget.value);
              }} rows={2} placeholder={'192.168.1.1\n1.1.1.1'} disabled={busy} />
            </label>
          </div>
        </fieldset>}

        {expert && <fieldset class="d-fieldset d-fieldset-border gap-3 p-4">
          <legend class="d-fieldset-legend">Expert time source</legend>
          <label class="grid gap-1.5 text-sm text-base-content/80">SNTP servers (up to three; empty uses pool.ntp.org)
            <textarea class="d-textarea w-full" value={sntpServers} onInput={(event) => {
              beginDraftEdit();
              setSntpServers(event.currentTarget.value);
            }} rows={3} placeholder="pool.ntp.org" disabled={busy} />
          </label>
        </fieldset>}

        {authority === 'configured' && <label class="grid gap-1.5 text-sm text-base-content/80">Device password confirmation
          <PasswordInput value={profileOwnerPassword} onEdit={beginDraftEdit}
            onValue={setProfileOwnerPassword} maxLength={64} autoComplete="current-password"
            required disabled={busy} />
        </label>}
        {authority === 'failed_closed' && <div class="d-alert d-alert-soft d-alert-error">
          Device password verification failed closed. Network changes are unavailable.
        </div>}
        <button class="d-btn d-btn-primary" type="submit" disabled={changesDisabled}>
          {pending.submitting && activeChange === 'profile'
            ? 'Submitting…'
            : busy && activeChange === 'profile'
              ? 'Testing profile…'
              : 'Test and save IP & time'}
        </button>
      </form>
      {result('profile')}
    </section>
  </div>;
}
