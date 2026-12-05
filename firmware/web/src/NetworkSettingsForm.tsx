import type { JSX } from 'preact';
import { useEffect, useRef, useState } from 'preact/hooks';

import {
  fetchNetworkConfigurationOperation, mutateNetworkCredentials, mutateNetworkProfile,
  NetworkConfigurationMutationError,
} from './api';
import { createClientRequestId } from './clientRequestId';
import { receiveOperationReceipt, type OperationIdentity } from './operationReceipt';
import { PasswordInput } from './PasswordInput';
import { identifierLabel } from './presentation';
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

interface PendingNetworkOperationReceipt {
  change: NetworkChange;
  clientRequestId: number;
  requestId?: number;
  startedAtMs: number;
}

const pendingOperationReceiptKey = 'enenra.network.pending-operation';
const operationPollTimeoutMs = 2_000;
const operationRegistrationTimeoutMs = 45_000;

const safePositiveInteger = (value: number) => Number.isSafeInteger(value) && value > 0;
const usableIpv4 = (value: string | null | undefined): value is string => typeof value === 'string' &&
  /^(?:\d{1,3}\.){3}\d{1,3}$/.test(value) && value !== '0.0.0.0' &&
  value.split('.').every((octet) => String(Number(octet)) === octet && Number(octet) <= 255);

const readPendingOperationReceipt = (): PendingNetworkOperationReceipt | undefined => {
  try {
    const value = window.sessionStorage.getItem(pendingOperationReceiptKey);
    if (value === null) return undefined;
    const [change, clientRequestText, requestText, startedAtText, ...extra] = value.split(':');
    const clientRequestId = Number(clientRequestText);
    const requestId = requestText === '' ? undefined : Number(requestText);
    const startedAtMs = Number(startedAtText);
    if ((change !== 'credentials' && change !== 'profile') ||
        extra.length !== 0 || !safePositiveInteger(clientRequestId) ||
        (requestId !== undefined && !safePositiveInteger(requestId)) ||
        !safePositiveInteger(startedAtMs)) {
      window.sessionStorage.removeItem(pendingOperationReceiptKey);
      return undefined;
    }
    return { change, clientRequestId, requestId, startedAtMs };
  } catch {
    return undefined;
  }
};

const writePendingOperationReceipt = (receipt: PendingNetworkOperationReceipt) => {
  try {
    window.sessionStorage.setItem(
      pendingOperationReceiptKey,
      `${receipt.change}:${receipt.clientRequestId}:${receipt.requestId ?? ''}:${receipt.startedAtMs}`,
    );
  } catch {
    // The live page still observes the operation when browser storage is unavailable.
  }
};

const clearPendingOperationReceipt = () => {
  try {
    window.sessionStorage.removeItem(pendingOperationReceiptKey);
  } catch {
    // Browser storage is an optional recovery aid, not an operation dependency.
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
  if (!(reason instanceof NetworkConfigurationMutationError)) {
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
  return `The previous network was restored (${identifierLabel(operation.status)}).`;
};

export function NetworkSettingsForm({
  configuration, expert, authority, onConfigurationChanged,
}: NetworkSettingsFormProps) {
  const [initialReceipt] = useState(readPendingOperationReceipt);
  const [ssid, setSsid] = useState('');
  const [passphrase, setPassphrase] = useState('');
  const [hidden, setHidden] = useState(false);
  const [assignment, setAssignment] = useState<'dhcp' | 'static'>('dhcp');
  const [address, setAddress] = useState('0.0.0.0');
  const [prefixLength, setPrefixLength] = useState(24);
  const [gateway, setGateway] = useState('');
  const [dnsServers, setDnsServers] = useState('');
  const [sntpServers, setSntpServers] = useState('');
  const [credentialsOwnerPassword, setCredentialsOwnerPassword] = useState('');
  const [profileOwnerPassword, setProfileOwnerPassword] = useState('');
  const [activeChange, setActiveChange] = useState<NetworkChange | undefined>(initialReceipt?.change);
  const [submittingChange, setSubmittingChange] = useState<NetworkChange>();
  const [pendingReceipt, setPendingReceipt] = useState(initialReceipt);
  const [operation, setOperation] = useState<NetworkConfigurationOperationResponse>();
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();
  const configurationChanged = useRef(onConfigurationChanged);
  const pendingReceiptRef = useRef(pendingReceipt);
  const submissionRequest = useRef<{ clientRequestId: number; controller: AbortController }>();
  configurationChanged.current = onConfigurationChanged;
  pendingReceiptRef.current = pendingReceipt;
  const pendingClientRequestId = pendingReceipt?.clientRequestId;

  useEffect(() => {
    const activeProfile = profile(configuration);
    const activeSsid = setting(configuration, 'network.station.ssid')?.active;
    const activeHidden = setting(configuration, 'network.station.hidden')?.active;
    setSsid(typeof activeSsid === 'string' ? activeSsid : '');
    setPassphrase('');
    setHidden(activeHidden === true);
    setAssignment(activeProfile.assignment);
    setAddress(activeProfile.static_ipv4.address);
    setPrefixLength(activeProfile.static_ipv4.prefix_length || 24);
    setGateway(activeProfile.static_ipv4.gateway ?? '');
    setDnsServers(activeProfile.static_ipv4.dns.join('\n'));
    setSntpServers(activeProfile.sntp_servers.join('\n'));
    setCredentialsOwnerPassword('');
    setProfileOwnerPassword('');
  }, [configuration.revision]);

  useEffect(() => {
    if (pendingClientRequestId === undefined) return;
    let stopped = false;
    let timer = 0;
    let requestTimeout = 0;
    let request: AbortController | undefined;
    const poll = async () => {
      request = new AbortController();
      requestTimeout = window.setTimeout(() => request?.abort(), operationPollTimeoutMs);
      try {
        const update = await fetchNetworkConfigurationOperation(request.signal);
        const pendingReceipt = pendingReceiptRef.current;
        if (stopped || pendingReceipt?.clientRequestId !== pendingClientRequestId) return;
        const current = update.value;
        if (!current || current.client_request_id !== pendingReceipt.clientRequestId) {
          if (pendingReceipt.requestId !== undefined) {
            stopped = true;
            clearPendingOperationReceipt();
            setPendingReceipt(undefined);
            setSubmittingChange(undefined);
            setMessage(undefined);
            setFailure('The accepted network operation was lost, likely because the device restarted. Review the active settings.');
          } else if (Date.now() - pendingReceipt.startedAtMs >= operationRegistrationTimeoutMs) {
            stopped = true;
            clearPendingOperationReceipt();
            setPendingReceipt(undefined);
            setSubmittingChange(undefined);
            setMessage(undefined);
            setFailure('The device did not register this network change. Review the active settings and try again.');
          }
          return;
        }
        if (pendingReceipt.requestId !== undefined && current.request_id !== pendingReceipt.requestId) {
          stopped = true;
          clearPendingOperationReceipt();
          setPendingReceipt(undefined);
          setSubmittingChange(undefined);
          setMessage(undefined);
          setFailure('The accepted network operation is no longer available.');
          return;
        }
        if (submissionRequest.current?.clientRequestId === pendingReceipt.clientRequestId) {
          submissionRequest.current.controller.abort();
          submissionRequest.current = undefined;
        }
        setSubmittingChange(undefined);
        if (pendingReceipt.requestId === undefined) {
          const identified = { ...pendingReceipt, requestId: current.request_id };
          writePendingOperationReceipt(identified);
          setPendingReceipt(identified);
        }
        setOperation(current);
        setFailure(undefined);
        setMessage(pendingReceipt.change === 'credentials'
          ? 'Accepted. Testing the new Wi-Fi credentials and requesting an IP address…'
          : 'Accepted. Applying the IP and time profile with the stored Wi-Fi credentials…');
        if (current.state === 'succeeded') {
          stopped = true;
          setMessage(pendingReceipt.change === 'credentials'
            ? 'Wi-Fi credentials accepted and saved.'
            : 'IP and time settings saved.');
          setPassphrase('');
          setCredentialsOwnerPassword('');
          setProfileOwnerPassword('');
          clearPendingOperationReceipt();
          setPendingReceipt(undefined);
          configurationChanged.current(pendingReceipt.change);
          return;
        }
        if (current.state === 'failed' || current.state === 'rejected') {
          stopped = true;
          setMessage(undefined);
          setFailure(operationFailureText(current));
          setPassphrase('');
          setCredentialsOwnerPassword('');
          setProfileOwnerPassword('');
          clearPendingOperationReceipt();
          setPendingReceipt(undefined);
          return;
        }
      } catch {
        if (!stopped && !request.signal.aborted) {
          setMessage('Contact with Enenra was interrupted during the network change. This page will keep checking…');
        }
      } finally {
        window.clearTimeout(requestTimeout);
        request = undefined;
        if (!stopped) timer = window.setTimeout(poll, 1_000);
      }
    };
    void poll();
    return () => {
      stopped = true;
      window.clearTimeout(timer);
      window.clearTimeout(requestTimeout);
      request?.abort();
    };
  }, [pendingClientRequestId]);

  const beginDraftEdit = () => {
    setMessage(undefined);
    setFailure(undefined);
    setOperation(undefined);
  };

  const beginOperation = async (
    change: NetworkChange,
    submit: (
      clientRequestId: number,
      signal: AbortSignal,
    ) => Promise<OperationIdentity>,
  ) => {
    const clientRequestId = createClientRequestId();
    const receipt = { change, clientRequestId, startedAtMs: Date.now() };
    writePendingOperationReceipt(receipt);
    setPendingReceipt(receipt);
    setActiveChange(change);
    setSubmittingChange(change);
    setMessage(change === 'credentials'
      ? 'Submitting the Wi-Fi credential change…'
      : 'Submitting the IP and time change…');
    setFailure(undefined);
    setOperation(undefined);
    const controller = new AbortController();
    submissionRequest.current = { clientRequestId, controller };
    try {
      const requestId = await receiveOperationReceipt(clientRequestId,
        (signal) => submit(clientRequestId, signal), controller);
      if (submissionRequest.current?.clientRequestId !== clientRequestId) return;
      const identified = { ...receipt, requestId };
      writePendingOperationReceipt(identified);
      setPendingReceipt(identified);
      setSubmittingChange(undefined);
      setMessage(change === 'credentials'
        ? 'Accepted. Testing the new Wi-Fi credentials and requesting an IP address…'
        : 'Accepted. Applying the IP and time profile with the stored Wi-Fi credentials…');
    } catch (reason) {
      if (submissionRequest.current?.clientRequestId !== clientRequestId) return;
      setSubmittingChange(undefined);
      setPassphrase('');
      setCredentialsOwnerPassword('');
      setProfileOwnerPassword('');
      if (reason instanceof NetworkConfigurationMutationError) {
        clearPendingOperationReceipt();
        setPendingReceipt(undefined);
        setMessage(undefined);
        setFailure(mutationFailureText(reason));
      } else {
        setMessage('The submission response was interrupted. Checking the device for this operation…');
      }
    } finally {
      if (submissionRequest.current?.clientRequestId === clientRequestId) {
        submissionRequest.current = undefined;
      }
    }
  };

  const submitCredentials = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (changesDisabled) return;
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

  const submitProfile = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (changesDisabled) return;
    const dns = endpointList(dnsServers);
    const sntp = endpointList(sntpServers);
    if (dns.length > 2) {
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

  const busy = pendingReceipt !== undefined;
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
              minLength={8} maxLength={63} autoComplete="new-password" required disabled={busy} />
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
        <button class="d-btn d-btn-primary" type="submit" disabled={changesDisabled}>
          {submittingChange === 'credentials'
            ? 'Submitting…'
            : pendingReceipt !== undefined && activeChange === 'credentials'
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
          {submittingChange === 'profile'
            ? 'Submitting…'
            : pendingReceipt !== undefined && activeChange === 'profile'
              ? 'Testing profile…'
              : 'Test and save IP & time'}
        </button>
      </form>
      {result('profile')}
    </section>
  </div>;
}
