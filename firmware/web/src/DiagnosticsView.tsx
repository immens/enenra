import type {
  AmbientLightDiagnosticsResponse, AssessmentDiagnosticsResponse, ConditionLevel,
  DiagnosticEventRecord, DiagnosticEventsResponse, DriverInputDiagnosticsResponse,
  InventoryDiagnosticDevice, InventoryDiagnosticsResponse, MaintenanceDiagnosticsResponse,
  MqttDiagnosticsResponse, NetworkDiagnosticsResponse, PlatformDiagnosticsResponse,
  StationDevice,
  SystemHealthResponse, SystemTimeResponse, WeatherResponse,
} from './types';
import { InventoryControlPanel } from './InventoryControlPanel';
import { MaintenancePanel } from './MaintenancePanel';
import {
  ambientLightStateLabel, attentionFactorLabel, authenticationAuthorityLabel, conditionLevelLabel,
  diagnosticStateTone, driverInputPurposeLabel,
  driverInputQualityPolicyLabel, driverInputRequirementLabel, driverInputStateLabel, driverStateLabel,
  identifierLabel, intervalLabel as interval, inventoryDeviceMatchLabel, inventoryLoadStatusLabel,
  inventoryObservationKindLabel, inventoryReconciliationStatusLabel, ioOperationLabel, metricLabel, metricStatusLabel,
  mqttStateLabel, networkAssignmentLabel, networkStationStateLabel, systemControlStateLabel,
  systemControlStatusLabel, systemHealthIssueLabel, systemSubsystemStatusLabel, timeSourceLabel,
  timeSynchronizationResultLabel, timeValidityLabel, weatherFreshnessLabel, weatherStateLabel,
  weatherResultDetailLabel, weatherTransportErrorLabel,
} from './presentation';
import type { DiagnosticStateTone } from './presentation';
import {
  diagnosticBadgeClass, driverBadgeClass, eventMarkerClass, inputBadgeClass, inventoryBadgeClass,
  resourceCardClass,
} from './ui';

interface DiagnosticsViewProps {
  platform?: PlatformDiagnosticsResponse;
  assessment?: AssessmentDiagnosticsResponse;
  mqtt?: MqttDiagnosticsResponse;
  light?: AmbientLightDiagnosticsResponse;
  network?: NetworkDiagnosticsResponse;
  weather?: WeatherResponse;
  events?: DiagnosticEventsResponse;
  driverInputs?: DriverInputDiagnosticsResponse;
  inventory?: InventoryDiagnosticsResponse;
  maintenance?: MaintenanceDiagnosticsResponse;
  devices?: StationDevice[];
  system?: SystemHealthResponse;
  time?: SystemTimeResponse;
  error?: string;
  loading: boolean;
  overviewReadAt?: Date;
  detailsOpen: boolean;
  detailsLoading: boolean;
  detailsError?: string;
  onDetailsChange: (open: boolean) => void;
  onDetailsRefresh: () => void;
  onInventoryRefresh: () => Promise<InventoryDiagnosticsResponse | undefined>;
  onMaintenanceRefresh: (signal: AbortSignal) => Promise<MaintenanceDiagnosticsResponse | undefined>;
}

const assessmentDomains = [
  ['co2', 'CO₂'], ['particulate', 'Particulate matter'], ['voc', 'VOC'],
  ['nox', 'NOx'], ['formaldehyde', 'Formaldehyde'], ['comfort', 'Comfort'],
] as const;

const assessmentTones: Record<ConditionLevel, DiagnosticStateTone> = {
  good: 'healthy', fair: 'warning', poor: 'failure', very_poor: 'failure',
};

function AssessmentDiagnostics({ assessment, loading }: {
  assessment?: AssessmentDiagnosticsResponse;
  loading: boolean;
}) {
  return <section class="d-card d-card-border bg-base-200 p-5" aria-labelledby="assessment-heading">
    <h3 id="assessment-heading">Room-condition assessment</h3>
    {assessment?.state === 'ready' ? <dl class="mt-3 grid gap-2 sm:grid-cols-2 lg:grid-cols-3">
      {assessmentDomains.map(([id, label]) => {
        const condition = assessment.domains[id];
        const level = condition.available ? condition.level : null;
        return <div class="grid content-start gap-1 rounded-box bg-base-300 p-3" key={id}>
          <dt class="font-semibold">{label}</dt>
          <dd class="grid justify-items-start gap-1 text-left">
            <span class={diagnosticBadgeClass(level === null ? 'neutral' : assessmentTones[level])}>
              {conditionLevelLabel(level, 'Unavailable')}
            </span>
            {level !== null && level !== 'good' && condition.factor !== 'none' &&
              <span class="text-sm">{attentionFactorLabel(condition.factor)}</span>}
            <small class="text-base-content/70">{metricStatusLabel(condition.quality, condition.reason)}</small>
          </dd>
        </div>;
      })}
    </dl> : <p class="mt-2 text-sm text-base-content/70">
      {assessment?.state === 'starting' ? 'Waiting for the first station assessment.'
        : loading ? 'Reading assessments…' : 'Assessment diagnostics unavailable.'}
    </p>}
  </section>;
}

const bytes = (value: number) => {
  if (value >= 1024 * 1024) return `${(value / (1024 * 1024)).toFixed(1)} MiB`;
  if (value >= 1024) return `${(value / 1024).toFixed(1)} KiB`;
  return `${value} B`;
};

const uptime = (milliseconds: number) => {
  const seconds = Math.floor(milliseconds / 1000);
  const days = Math.floor(seconds / 86_400);
  const hours = Math.floor((seconds % 86_400) / 3_600);
  const minutes = Math.floor((seconds % 3_600) / 60);
  return `${days}d ${hours}h ${minutes}m`;
};

const hex = (value: number, width: number) => `0x${value.toString(16).toUpperCase().padStart(width, '0')}`;

const weatherResult = (weather?: WeatherResponse) => {
  if (!weather) return 'unavailable';
  const context = [identifierLabel(weather.result.status)];
  if (weather.result.http_status !== 0) context.push(`HTTP ${weather.result.http_status}`);
  const detail = weatherResultDetailLabel(weather.result.status, weather.result.detail);
  if (detail !== undefined) context.push(detail);
  const transport = weatherTransportErrorLabel(weather.result.transport_error);
  if (transport) context.push(transport);
  return context.join(' · ');
};

const weatherNextAction = (weather?: WeatherResponse) => {
  if (!weather || weather.result.next_action_ms === null) return 'none scheduled';
  const remaining = weather.result.next_action_ms - weather.captured_ms;
  return remaining <= 0 ? 'due now' : `in ${interval(remaining)}`;
};

const networkStateTone = (network?: NetworkDiagnosticsResponse) => {
  if (network?.station.state === 'disabled' && network.captive.active) {
    return 'progress';
  }
  return diagnosticStateTone(network?.station.state);
};

const networkState = (network?: NetworkDiagnosticsResponse) => {
  if (!network) return 'unavailable';
  if (network.captive.candidate_active) {
    return network.captive.active ? 'AP + station trial' : 'station trial';
  }
  if (network.station.state === 'connected' && network.captive.active) {
    return 'AP + station handover';
  }
  if (network.station.state === 'reconnect_wait') return 'reconnecting';
  if (network.station.state === 'disabled' && network.captive.active) return 'captive only';
  return networkStationStateLabel(network.station.state);
};

const localWallTime = (time?: SystemTimeResponse) => {
  if (time?.validity !== 'valid' || time.utc_unix_seconds === null) return 'Unavailable';
  try {
    return new Intl.DateTimeFormat(undefined, {
      dateStyle: 'medium', timeStyle: 'medium', timeZone: time.time_zone,
    }).format(new Date(time.utc_unix_seconds * 1_000));
  } catch {
    return 'Invalid time-zone projection';
  }
};

const features = (platform: PlatformDiagnosticsResponse) => [
  ['Sensor station', platform.features.sensor_station],
  ['Network', platform.features.network],
  ['Trend history', platform.features.trend_history],
  ['Web status', platform.features.web_status],
  ['MQTT telemetry', platform.features.mqtt_telemetry],
  ['RGB output', platform.features.rgb_output],
  ['SSD1306 output', platform.features.ssd1306_output],
  ['Protected storage', platform.features.protected_storage],
] as const;

const eventLabels: Record<string, string> = {
  'sensor.state_changed': 'Sensor state changed',
  'sensor.failed': 'Sensor failed',
  'sensor.device_fault': 'Device fault reported',
  'inventory.enrolled': 'Hardware inventory enrolled',
  'inventory.reconciled': 'Hardware inventory checked',
  'inventory.device_unavailable': 'Accepted device unavailable',
  'source.selected': 'Canonical source selected',
  'source.fallback': 'Fallback source selected',
  'source.restored': 'Preferred source restored',
  'source.unavailable': 'Canonical source unavailable',
  'maintenance.accepted': 'Maintenance accepted',
  'maintenance.running': 'Maintenance running',
  'maintenance.succeeded': 'Maintenance succeeded',
  'maintenance.failed': 'Maintenance failed',
  'maintenance.unavailable': 'Maintenance unavailable',
  'recovery.started': 'Sensor recovery started',
  'recovery.succeeded': 'Sensor recovery succeeded',
  'recovery.failed': 'Sensor recovery failed',
};

const eventAge = (now: number | undefined, timestamp: number) => {
  if (now === undefined) return `boot + ${uptime(timestamp)}`;
  if (timestamp > now) return 'time unavailable';
  const seconds = Math.floor((now - timestamp) / 1000);
  if (seconds < 60) return `${seconds} s ago`;
  const minutes = Math.floor(seconds / 60);
  if (minutes < 60) return `${minutes} min ago`;
  return `${Math.floor(minutes / 60)} h ago`;
};

const driverInputApplication = (
  input: DriverInputDiagnosticsResponse['inputs'][number], capturedMs: number,
) => {
  if (input.last_application === 'staged') {
    return input.last_applied_ms === null
      ? 'Input prepared · waiting for a measurement command; nothing applied yet'
      : `Input prepared · last device application ${eventAge(capturedMs, input.last_applied_ms)}`;
  }
  if (input.last_applied_ms === null) return 'No value applied to device yet';
  const applied = `Applied to device ${eventAge(capturedMs, input.last_applied_ms)}`;
  return input.last_application === 'unchanged'
    ? `${applied} · current value unchanged`
    : applied;
};

const deviceName = (identity: string | null, devices?: StationDevice[]) => {
  if (!identity) return undefined;
  const device = devices?.find((candidate) => candidate.instance === identity);
  return device ? `${device.model} · ${identity}` : identity;
};

const inventoryDeviceName = (device: InventoryDiagnosticDevice) =>
  `${device.model} · ${device.instance}`;

const inventoryDeviceContext = (device: InventoryDiagnosticDevice) => {
  const serial = device.manufacturer_serial?.value;
  const endpoint = `I²C${device.bus} · 0x${device.address.toString(16).padStart(2, '0')}`;
  return [identifierLabel(device.family), endpoint, serial ? `serial ${serial}` : undefined,
    device.capabilities.map(metricLabel).join(' · ')].filter(Boolean).join(' · ');
};

const eventContext = (event: DiagnosticEventRecord, devices?: StationDevice[]) => {
  const parts: string[] = [];
  const subject = deviceName(event.subject, devices);
  if (subject) parts.push(subject);
  if (event.capability) parts.push(metricLabel(event.capability));
  if (event.operation) parts.push(identifierLabel(event.operation));
  if (event.previous_state && event.current_state) {
    parts.push(`${identifierLabel(event.previous_state)} → ${identifierLabel(event.current_state)}`);
  }
  if (event.inventory) {
    parts.push(`${event.inventory.found}/${event.inventory.accepted} found`);
    if (event.inventory.missing) parts.push(`${event.inventory.missing} missing`);
    if (event.inventory.replaced) parts.push(`${event.inventory.replaced} replaced`);
  }
  if (event.status !== 'ok') {
    parts.push(`${identifierLabel(event.status)} · ${identifierLabel(event.context)}`);
    if (event.io_operation !== 'none') parts.push(ioOperationLabel(event.io_operation));
  }
  return parts.join(' · ');
};

export function DiagnosticsView({
  platform, assessment, mqtt, light, network, weather, events, driverInputs, inventory, maintenance, devices, system,
  time, error, loading, overviewReadAt, detailsOpen, detailsLoading, detailsError,
  onDetailsChange, onDetailsRefresh, onInventoryRefresh, onMaintenanceRefresh,
}: DiagnosticsViewProps) {
  const resources = platform ? [
    {
      name: 'Internal heap',
      status: platform.resources.internal_heap.headroom_status,
      used: platform.resources.internal_heap.used_percent,
      peak: platform.resources.internal_heap.peak_used_percent,
      free: platform.resources.internal_heap.free_bytes,
      minimum: platform.resources.internal_heap.minimum_free_bytes,
      largest: platform.resources.internal_heap.largest_free_block_bytes,
      total: platform.resources.internal_heap.total_bytes,
      present: true,
    },
    {
      name: 'PSRAM',
      status: platform.resources.psram.headroom_status,
      used: platform.resources.psram.used_percent,
      peak: platform.resources.psram.peak_used_percent,
      free: platform.resources.psram.free_bytes,
      minimum: platform.resources.psram.minimum_free_bytes,
      largest: platform.resources.psram.largest_free_block_bytes,
      total: platform.resources.psram.total_bytes,
      present: platform.resources.psram.present,
    },
    {
      name: 'Web task stack',
      status: platform.resources.web_task_stack.headroom_status,
      used: platform.resources.web_task_stack.peak_used_percent,
      peak: platform.resources.web_task_stack.peak_used_percent,
      free: platform.resources.web_task_stack.minimum_free_bytes,
      minimum: platform.resources.web_task_stack.minimum_free_bytes,
      largest: null,
      total: platform.resources.web_task_stack.total_bytes,
      present: true,
    },
    ...([
      ['Weather task stack', platform.resources.weather_worker],
      ['MQTT owner task stack', platform.resources.mqtt_worker],
    ] as const).flatMap(([name, worker]) => worker.available && worker.task_stack
      ? [{
        name,
        status: worker.task_stack.headroom_status,
        used: worker.task_stack.peak_used_percent,
        peak: worker.task_stack.peak_used_percent,
        free: worker.task_stack.minimum_free_bytes,
        minimum: worker.task_stack.minimum_free_bytes,
        largest: null,
        total: worker.task_stack.total_bytes,
        present: true,
      }]
      : []),
  ] : [];
  const inputGroups = Object.values((driverInputs?.inputs ?? []).reduce<Record<string, {
    name: string;
    inputs: DriverInputDiagnosticsResponse['inputs'];
  }>>((groups, input) => {
    const group = groups[input.target.instance] ?? {
      name: `${input.target.model} · ${input.target.instance}`,
      inputs: [],
    };
    group.inputs.push(input);
    groups[input.target.instance] = group;
    return groups;
  }, {}));

  return <section class="grid gap-4">
    <header>
      <h2>Diagnostics</h2>
      {overviewReadAt && <p class="mt-1 text-sm text-base-content/80">
        Overview last read <time dateTime={overviewReadAt.toISOString()}>{overviewReadAt.toLocaleTimeString()}</time>
      </p>}
    </header>

    {error && <div class="d-alert d-alert-soft d-alert-error" role="alert">{error}</div>}
    <AssessmentDiagnostics assessment={assessment} loading={loading} />

      <div class="grid grid-cols-[repeat(auto-fit,minmax(min(100%,300px),1fr))] gap-3">
        <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
          <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Ambient light · VEML7700</p>
          <strong class={diagnosticBadgeClass(diagnosticStateTone(light?.state))}>
            {ambientLightStateLabel(light?.state)}
          </strong>
          <dl>
            <div><dt>Illuminance</dt><dd>{light?.current && light.sample
              ? `${light.sample.saturated ? '≥ ' : ''}${light.sample.lux.toFixed(1)} lx`
              : 'No current sample'}</dd></div>
            <div><dt>Identification</dt><dd>{light?.identified ? 'ID confirmed' : 'Not confirmed'}</dd></div>
            {light?.sample && <>
              <div><dt>Last sample</dt><dd>{interval(light.sample.age_ms)} ago · {light.sample.raw} counts</dd></div>
              <div><dt>Range</dt><dd>{light.sample.saturated ? 'Saturated · lower bound' : 'Not saturated'}</dd></div>
            </>}
            <div><dt>Current error</dt><dd>{light ? identifierLabel(light.last_error.status) : 'Unavailable'}</dd></div>
            <div><dt>Errors this boot</dt><dd>{light?.error_count ?? 'Unavailable'}</dd></div>
            {light?.last_failure && <div><dt>Last failure</dt><dd>
              {identifierLabel(light.last_failure.error.status)} · {identifierLabel(light.last_failure.error.context)} · {' '}
              {ioOperationLabel(light.last_failure.error.operation)} · {interval(light.last_failure.age_ms)} ago
            </dd></div>}
          </dl>
          <p class="mt-3 text-sm text-base-content/60">System peripheral only. Automatic brightness is not enabled.</p>
        </article>
        <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
          <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">System</p>
          <strong class={diagnosticBadgeClass(diagnosticStateTone(system?.status))}>
            {systemSubsystemStatusLabel(system?.status ?? 'starting')}
          </strong>
          <dl>
            <div><dt>Issue</dt><dd>{systemHealthIssueLabel(system?.issue ?? 'none')}</dd></div>
            <div><dt>Owner authority</dt><dd>
              {authenticationAuthorityLabel(system?.subsystems.authentication.authority ?? 'starting')}
            </dd></div>
            {(system?.subsystems.authentication.storage_detail ?? 0) !== 0 &&
              <div><dt>Auth storage detail</dt><dd>{system?.subsystems.authentication.storage_detail}</dd></div>}
            {(system?.subsystems.authentication.crypto_detail ?? 0) !== 0 &&
              <div><dt>Auth crypto detail</dt><dd>{system?.subsystems.authentication.crypto_detail}</dd></div>}
          </dl>
        </article>
        <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
          <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">System time</p>
          <strong>{localWallTime(time)}</strong>
          <dl>
            <div><dt>Validity / source</dt><dd>{timeValidityLabel(time?.validity)} · {' '}
              {timeSourceLabel(time?.source)}</dd></div>
            <div><dt>Time zone</dt><dd>{time?.time_zone || 'unavailable'}</dd></div>
            <div><dt>Last synchronization</dt><dd>
              {timeSynchronizationResultLabel(time?.last_synchronization.result)}
              {time?.last_synchronization.age_ms !== null && time?.last_synchronization.age_ms !== undefined
                ? ` · ${uptime(time.last_synchronization.age_ms)} ago` : ''}</dd></div>
            <div><dt>IANA catalogue</dt><dd>{time?.catalog_version ?? 'unavailable'}</dd></div>
          </dl>
        </article>
        <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
          <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Network</p>
          <strong class={diagnosticBadgeClass(networkStateTone(network))}>
            {networkState(network)}
          </strong>
          <dl>
            <div><dt>Accepted network</dt><dd>{network?.station.configured
              ? network.station.accepted_ssid : 'not configured'}</dd></div>
            <div><dt>Address / assignment</dt><dd>{network?.station.ipv4 ?? 'unavailable'} · {' '}
              {networkAssignmentLabel(network?.station.assignment)}</dd></div>
            <div><dt>Device address</dt><dd>{network?.station.mdns_name ?? 'unavailable'}</dd></div>
            <div><dt>Captive access</dt><dd>{network?.captive.active ? 'available' : 'inactive'} · {' '}
              {network?.captive.clients ?? 0} clients</dd></div>
            <div><dt>Reconnect attempts</dt><dd>{network?.recovery.reconnect_attempts ?? 0}
              {network?.recovery.next_action_in_ms === null ||
                network?.recovery.next_action_in_ms === undefined
                ? '' : ` · next in ${interval(network.recovery.next_action_in_ms)}`}</dd></div>
            {(network?.recovery.last_failure.status ?? 'none') !== 'none' &&
              <div><dt>Last failure</dt><dd>{identifierLabel(network?.recovery.last_failure.status)} · {' '}
                {network?.recovery.last_failure.detail}</dd></div>}
            {(network?.recovery.dropped_platform_events ?? 0) !== 0 &&
              <div><dt>Dropped events</dt><dd>{network?.recovery.dropped_platform_events}</dd></div>}
          </dl>
        </article>
        <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
          <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">MQTT telemetry</p>
          <strong class={diagnosticBadgeClass(diagnosticStateTone(mqtt?.state))}>
            {mqtt?.state === 'fault' && !mqtt.session_usable ? 'Disconnected' : mqttStateLabel(mqtt?.state)}
          </strong>
          {mqtt?.enabled && mqtt.state === 'fault' && !mqtt.session_usable &&
            <p role="status">Broker connection unavailable. Retrying automatically; no measurements are being sent.</p>}
          <dl>
            <div><dt>Enabled / session</dt><dd>{mqtt?.enabled ? 'enabled' : 'disabled'} · {' '}
              {mqtt?.session_usable ? 'usable' : 'not usable'}</dd></div>
            <div><dt>Last publication</dt><dd>{mqtt?.last_publication.generation === null || !mqtt
              ? 'none'
              : `generation ${mqtt.last_publication.generation} · ${interval(mqtt.last_publication.age_ms ?? 0)} ago`}</dd></div>
            <div><dt>Connections / disconnects</dt><dd>{mqtt?.counters.connections ?? 0} / {' '}
              {mqtt?.counters.disconnects ?? 0}</dd></div>
            <div><dt>Publication failures</dt><dd>{mqtt?.counters.publication_failures ?? 0}</dd></div>
            {(mqtt?.last_error.status ?? 'ok') !== 'ok' && <div><dt>Last error</dt><dd>
              {identifierLabel(mqtt?.last_error.status)} · {mqtt?.last_error.detail}
            </dd></div>}
          </dl>
        </article>
        <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
          <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Weather provider</p>
          <strong class={diagnosticBadgeClass(diagnosticStateTone(weather?.state))}>
            {weatherStateLabel(weather?.state)}
          </strong>
          <dl>
            <div><dt>Provider</dt><dd>{weather?.provider?.name ??
              weather?.providers?.find((choice) => choice.id === weather.provider_id)?.name ?? 'Unavailable'}</dd></div>
            {weather && <div><dt>Effective refresh</dt><dd>{interval(weather.effective_refresh_ms)}</dd></div>}
            <div><dt>Current / forecast</dt><dd>{weatherFreshnessLabel(weather?.current.freshness)} · {' '}
              {weatherFreshnessLabel(weather?.forecast.freshness)}</dd></div>
            <div><dt>Last acquisition</dt><dd>{weather?.acquisition.age_ms === null || !weather
              ? 'none'
              : `${interval(weather.acquisition.age_ms)} ago`}</dd></div>
            <div><dt>Last result</dt><dd>{weatherResult(weather)}</dd></div>
            <div><dt>Failures / next action</dt><dd>{weather?.result.consecutive_failures ?? 0} · {' '}
              {weatherNextAction(weather)}</dd></div>
            {(weather?.result.retry_after_seconds ?? 0) !== 0 && <div><dt>Provider retry hint</dt><dd>
              {interval((weather?.result.retry_after_seconds ?? 0) * 1_000)}
            </dd></div>}
          </dl>
        </article>

      </div>

      <article class="d-card d-card-border overflow-hidden bg-base-200">
        <div class="flex items-center justify-between gap-5 border-b border-base-300 p-5 max-sm:flex-col max-sm:items-start [&_strong]:mt-2 [&_strong]:block">
          <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Sensor acquisition</p><strong>{devices?.length ?? 0} devices</strong></div>
          <small>Boot-lifetime volatile evidence</small>
        </div>
        {!devices?.length && <div class="d-alert d-alert-soft">No live sensor diagnostics available.</div>}
        {!!devices?.length && <div class="d-list">
          {devices.map((device) => <div class="grid grid-cols-1 gap-3 border-b border-base-300 p-4 last:border-b-0 sm:grid-cols-[minmax(0,1fr)_minmax(240px,auto)]" key={`health-${device.instance}`}>
            <div class="min-w-0 [&_small]:mt-1 [&_small]:block [&_small]:break-words">
              <strong>{device.model}</strong>
              <small>{device.instance}</small>
            </div>
            <div class="min-w-0 text-right max-sm:text-left [&_small]:mt-1 [&_small]:block [&_small]:break-words">
              <strong class={driverBadgeClass(device.state)}>{driverStateLabel(device.state)}</strong>
              <small>{device.acquisition_error_count} acquisition errors this boot</small>
              {device.last_acquisition_error
                ? <small>Last: {identifierLabel(device.last_acquisition_error.status)} · {' '}
                  {identifierLabel(device.last_acquisition_error.context)} · {' '}
                  {device.last_acquisition_error.io_operation !== 'none' && <>
                    {ioOperationLabel(device.last_acquisition_error.io_operation)} · {' '}
                  </>}
                  {device.last_acquisition_error.age_ms === null
                    ? 'time unavailable'
                    : `${interval(device.last_acquisition_error.age_ms)} ago`}</small>
                : <small>No acquisition error observed</small>}
              {device.device_status.supported && (device.device_status.available
                ? <small>{device.device_status.fault_mask === 0
                  ? 'Hardware status clear'
                  : `Hardware fault mask 0x${device.device_status.fault_mask.toString(16).padStart(8, '0')}`}
                  {' · '}{device.device_status.age_ms === null
                    ? 'time unavailable'
                    : `checked ${interval(device.device_status.age_ms)} ago`}</small>
                : <small>{device.device_status.checked_ms === null
                  ? 'Hardware status not checked yet'
                  : `Hardware status unavailable · ${identifierLabel(device.device_status.last_error.status)}`}</small>)}
            </div>
          </div>)}
        </div>}
      </article>

      <MaintenancePanel maintenance={maintenance}
        authority={system?.subsystems.authentication.authority}
        onMaintenanceRefresh={onMaintenanceRefresh} />

      <details class="d-card d-card-border bg-base-200 p-5" open={detailsOpen}
        onToggle={(event) => onDetailsChange(event.currentTarget.open)}
        aria-busy={detailsLoading || (detailsOpen && loading)}>
        <summary class="cursor-pointer rounded-sm text-sm font-semibold">Detailed diagnostics</summary>
        <div class="mt-4 grid gap-4">
          <div>
            <button class="d-btn d-btn-soft" type="button" disabled={loading || detailsLoading} onClick={onDetailsRefresh}>
              {loading || detailsLoading ? 'Reading details…' : 'Reload details'}
            </button>
          </div>
          {detailsError && <div class="d-alert d-alert-soft d-alert-error" role="alert">{detailsError}</div>}
          {!platform && !detailsError && <div class="d-alert d-alert-soft">Reading platform diagnostics…</div>}
          {platform && <div class="grid grid-cols-[repeat(auto-fit,minmax(min(100%,300px),1fr))] gap-3">
            <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
              <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Firmware</p>
              <strong>{platform.build.project} {platform.build.version}</strong>
              <dl>
                <div><dt>Built</dt><dd>{platform.build.compiled_date} · {platform.build.compiled_time}</dd></div>
                <div><dt>ESP-IDF</dt><dd>{platform.build.idf_version}</dd></div>
                <div><dt>Board</dt><dd>{platform.build.board_profile}</dd></div>
                <div><dt>ELF SHA-256</dt><dd class="diagnostic-hash">{platform.build.app_elf_sha256}</dd></div>
              </dl>
            </article>
            <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
              <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Platform</p>
              <strong>{platform.platform.target.toUpperCase()}</strong>
              <dl>
                <div><dt>Cores</dt><dd>{platform.platform.core_count}</dd></div>
                <div><dt>Silicon revision</dt><dd>{platform.platform.silicon_revision}</dd></div>
                <div><dt>Configured clock</dt><dd>{platform.platform.configured_cpu_mhz} MHz</dd></div>
                <div><dt>Uptime when read</dt><dd>{uptime(platform.uptime_ms)}</dd></div>
                <div><dt>Reset</dt><dd>{identifierLabel(platform.platform.reset.reason)} {' '}
                  ({platform.platform.reset.code})</dd></div>
              </dl>
            </article>
            <article class="d-card d-card-border bg-base-200 p-5 [&>strong]:mt-2 [&>strong]:text-lg">
              <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Station loop</p>
              <strong>{platform.resources.station_loop.available
                ? `${platform.resources.station_loop.cycle_wall_share_percent?.toFixed(2)}% wall share`
                : 'Collecting first window'}</strong>
              {platform.resources.station_loop.available && <dl>
                <div><dt>Window</dt><dd>{((platform.resources.station_loop.window_duration_ms ?? 0) / 1000).toFixed(1)} s</dd></div>
                <div><dt>Cycles</dt><dd>{platform.resources.station_loop.cycle_count}</dd></div>
                <div><dt>Maximum pass</dt><dd>{((platform.resources.station_loop.cycle_wall_max_us ?? 0) / 1000).toFixed(1)} ms</dd></div>
                <div><dt>Maximum late</dt><dd>{platform.resources.station_loop.scheduler_late_max_ms} ms</dd></div>
                {platform.resources.station_loop.station_task_stack?.available && <>
                  <div><dt>Station stack peak</dt><dd>{platform.resources.station_loop.station_task_stack.peak_used_percent?.toFixed(1)}%</dd></div>
                  <div><dt>Station stack minimum</dt><dd>{bytes(platform.resources.station_loop.station_task_stack.minimum_free_bytes ?? 0)}</dd></div>
                </>}
              </dl>}
              <small class="mt-3 block text-sm leading-snug text-base-content/60">Serialized pass wall time, not CPU utilization.</small>
            </article>
          </div>}
          {platform && <div class="grid grid-cols-[repeat(auto-fit,minmax(min(100%,300px),1fr))] gap-3" aria-label="Resource headroom">
            {resources.map((resource) => <article class={resourceCardClass(resource.status)} key={resource.name}>
              <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">{resource.name}</p><strong>{resource.present ? `${resource.used.toFixed(1)}% used` : 'Not present'}</strong></div>
              {resource.present && <dl>
                <div><dt>Free / total</dt><dd>{bytes(resource.free)} / {bytes(resource.total)}</dd></div>
                <div><dt>Peak used</dt><dd>{resource.peak.toFixed(1)}%</dd></div>
                <div><dt>Minimum free</dt><dd>{bytes(resource.minimum)}</dd></div>
                {resource.largest !== null && <div><dt>Largest block</dt><dd>{bytes(resource.largest)}</dd></div>}
              </dl>}
            </article>)}
          </div>}

          {platform && <article class="d-card d-card-border flex flex-row items-center justify-between gap-6 bg-base-200 p-5 max-sm:flex-col max-sm:items-start">
            <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Compiled features</p><strong>{platform.features.sensor_driver_capacity} sensor-driver slots</strong></div>
            <div class="flex flex-wrap justify-end gap-2 max-sm:justify-start">{features(platform).map(([name, enabled]) =>
              <span class={enabled
                ? 'd-badge d-badge-soft d-badge-success d-badge-sm'
                : 'd-badge d-badge-soft d-badge-sm line-through opacity-60'} key={name}>{name}</span>)}</div>
          </article>}

          <article class="d-card d-card-border overflow-hidden bg-base-200">
            <div class="flex items-center justify-between gap-5 border-b border-base-300 p-5 max-sm:flex-col max-sm:items-start [&_strong]:mt-2 [&_strong]:block">
              <div>
                <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Accepted hardware inventory</p>
                <strong>{inventory?.repository?.generation === null || !inventory?.repository
                  ? 'No authoritative generation'
                  : `Generation ${inventory.repository.generation}`}</strong>
              </div>
              <small>{inventory?.control
                ? `${systemControlStateLabel(inventory.control.state)} · ${systemControlStatusLabel(inventory.control.last_status)}`
                : 'Waiting for inventory state'}</small>
            </div>
            {!inventory && <div class="d-alert d-alert-soft">Reading hardware inventory…</div>}
            {inventory?.state === 'starting' &&
              <div class="d-alert d-alert-soft">Hardware inventory is not initialized yet.</div>}
            {inventory?.state === 'ready' && <>
              <dl class="px-5 pb-5">
                <div><dt>Repository</dt><dd>{inventoryLoadStatusLabel(inventory.repository?.load)}
                  {(inventory.repository?.storage_detail ?? 0) !== 0
                    ? ` · detail ${inventory.repository?.storage_detail}` : ''}</dd></div>
                <div><dt>Observed set</dt><dd>{inventory.observation?.kind === 'current_discovery'
                  ? 'Startup reconciliation'
                  : inventoryObservationKindLabel(inventory.observation?.kind ?? null)}</dd></div>
                <div><dt>Reconciliation</dt><dd>
                  {inventoryReconciliationStatusLabel(inventory.observation?.reconciliation)}
                </dd></div>
                {inventory.observation && <div><dt>Summary</dt><dd>
                  {inventory.observation.summary.matched} matched · {inventory.observation.summary.missing} missing · {' '}
                  {inventory.observation.summary.replaced} replaced · {inventory.observation.summary.additional} additional
                </dd></div>}
              </dl>
              {inventory.accepted.length === 0 &&
                <div class="d-alert d-alert-soft">The accepted inventory contains no devices.</div>}
              <div class="d-list">
                {inventory.accepted.map((record) => <section class="grid grid-cols-1 gap-3 border-b border-base-300 p-4 last:border-b-0 sm:grid-cols-[minmax(0,1fr)_auto]" key={record.expected.instance}>
                  <div class="grid min-w-0 gap-1">
                    <strong>{inventoryDeviceName(record.expected)}</strong>
                    <small>{inventoryDeviceContext(record.expected)}</small>
                  </div>
                  <span class={inventoryBadgeClass(record.match ?? 'pending')}>
                    {inventoryDeviceMatchLabel(record.match)}
                  </span>
                  {record.match === 'replaced' && record.observed && <div class="d-alert d-alert-soft d-alert-warning col-span-full grid gap-1">
                    <small>Observed instead</small>
                    <strong>{inventoryDeviceName(record.observed)}</strong>
                    <small>{inventoryDeviceContext(record.observed)}</small>
                  </div>}
                </section>)}
                {inventory.additional.map((device) => <section class="grid grid-cols-1 gap-3 border-b border-base-300 p-4 last:border-b-0 sm:grid-cols-[minmax(0,1fr)_auto]" key={device.instance}>
                  <div class="grid min-w-0 gap-1">
                    <strong>{inventoryDeviceName(device)}</strong>
                    <small>{inventoryDeviceContext(device)}</small>
                  </div>
                  <span class={inventoryBadgeClass('additional')}>additional</span>
                </section>)}
              </div>
              {inventory.control?.has_proposal && <small class="mt-3 block text-sm leading-snug text-base-content/60">
                This complete rescan proposal is not authoritative until explicitly accepted.
              </small>}
              {inventory.observation?.kind === 'current_discovery' &&
                <small class="block border-t border-base-300 px-5 py-4 text-sm leading-snug text-base-content/60">
                  Normal startup checks accepted hardware only. Use Rescan hardware to discover additional compiled devices.
                </small>}
              <InventoryControlPanel inventory={inventory}
                authority={system?.subsystems.authentication.authority}
                onInventoryRefresh={onInventoryRefresh} />
            </>}
          </article>

          <article class="d-card d-card-border overflow-hidden bg-base-200">
            <div class="flex items-center justify-between gap-5 border-b border-base-300 p-5 max-sm:flex-col max-sm:items-start [&_strong]:mt-2 [&_strong]:block">
              <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Applied driver inputs</p><strong>{driverInputs?.inputs.length ?? 0} declared</strong></div>
              <small>{driverInputs?.state === 'ready' ? 'Current volatile state' : 'Waiting for input dispatch'}</small>
            </div>
            {!driverInputs && <div class="d-alert d-alert-soft">Reading driver inputs…</div>}
            {driverInputs?.state === 'starting' && <div class="d-alert d-alert-soft">Driver inputs are not initialized yet.</div>}
            {driverInputs?.state === 'ready' && inputGroups.length === 0 &&
              <div class="d-alert d-alert-soft">No enabled driver declares an external input.</div>}
            {inputGroups.map((group) => <section class="d-card d-card-border m-4 overflow-hidden bg-base-300" key={group.name}>
              <strong class="block border-b border-base-200 px-4 py-3">{group.name}</strong>
              <div class="d-list">
              {group.inputs.map((input) => <div class="grid grid-cols-1 gap-3 border-b border-base-200 p-4 last:border-b-0 sm:grid-cols-[minmax(0,1fr)_minmax(240px,1fr)]" key={`${input.target.instance}-${input.capability}`}>
                <div class="grid min-w-0 gap-1 [&_small]:block [&_small]:break-words">
                  <span>{metricLabel(input.capability)}</span>
                  <small>{driverInputPurposeLabel(input.purpose)} · {' '}
                    {driverInputRequirementLabel(input.requirement)} · {' '}
                    {driverInputQualityPolicyLabel(input.quality_policy)}</small>
                </div>
                <div class="min-w-0 text-right max-sm:text-left [&_small]:mt-1 [&_small]:block [&_small]:break-words">
                  <strong class={inputBadgeClass(input.state)}>{driverInputStateLabel(input.state)}</strong>
                  <small>{identifierLabel(input.last_result.status)} · {' '}
                    {identifierLabel(input.last_result.context)}
                    {input.last_result.io_operation !== 'none'
                      ? ` · ${ioOperationLabel(input.last_result.io_operation)}`
                      : ''}
                    {input.last_result.detail ? ` · ${input.last_result.detail}` : ''}</small>
                  <small>{driverInputApplication(
                    input, driverInputs?.captured_ms ?? 0,
                  )}</small>
                  {input.last_applied_provenance && <small>
                    {identifierLabel(input.last_applied_provenance.producer)} · {' '}
                    {input.last_applied_provenance.sources
                      .map((source) => deviceName(source, devices) ?? source).join(' + ')}
                  </small>}
                </div>
              </div>)}
              </div>
            </section>)}
          </article>

          <article class="d-card d-card-border overflow-hidden bg-base-200">
            <div class="flex items-center justify-between gap-5 border-b border-base-300 p-5 max-sm:flex-col max-sm:items-start [&_strong]:mt-2 [&_strong]:block">
              <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Volatile significant events</p><strong>{events?.count ?? 0} retained</strong></div>
              <small>{events?.overwritten ? `${events.overwritten} older events overwritten` : `Capacity ${events?.capacity ?? 0}`}</small>
            </div>
            {!events && <div class="d-alert d-alert-soft">Reading event history…</div>}
            {events && events.events.length === 0 && <div class="d-alert d-alert-soft">No significant event recorded.</div>}
            {events && <ol class="d-list m-0 p-0">{[...events.events].reverse().map((event) =>
              <li class="d-list-row" key={event.sequence}>
                <span class={eventMarkerClass(event.severity)} aria-hidden="true" />
                <div>
                  <div class="flex items-baseline justify-between gap-4"><strong>
                    {eventLabels[event.event] ?? identifierLabel(event.event)}
                  </strong><time>{eventAge(platform?.uptime_ms, event.timestamp_ms)}</time></div>
                  {eventContext(event, devices) && <small>{eventContext(event, devices)}</small>}
                </div>
              </li>)}</ol>}
          </article>
        </div>
      </details>
  </section>;
}
