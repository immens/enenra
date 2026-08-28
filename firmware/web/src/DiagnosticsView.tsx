import type {
  DiagnosticEventRecord, DiagnosticEventsResponse, DriverInputDiagnosticsResponse,
  InventoryDiagnosticDevice, InventoryDiagnosticsResponse, PlatformDiagnosticsResponse,
  MqttDiagnosticsResponse, StationDevice, SystemHealthResponse,
  SystemTimeResponse,
} from './types';
import { InventoryControlPanel } from './InventoryControlPanel';

interface DiagnosticsViewProps {
  platform?: PlatformDiagnosticsResponse;
  mqtt?: MqttDiagnosticsResponse;
  events?: DiagnosticEventsResponse;
  driverInputs?: DriverInputDiagnosticsResponse;
  inventory?: InventoryDiagnosticsResponse;
  devices?: StationDevice[];
  system?: SystemHealthResponse;
  time?: SystemTimeResponse;
  error?: string;
  loading: boolean;
  onRefresh: () => void;
  onInventoryRefresh: () => Promise<InventoryDiagnosticsResponse | undefined>;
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

const eventAge = (now: number, timestamp: number) => {
  if (timestamp > now) return 'time unavailable';
  const seconds = Math.floor((now - timestamp) / 1000);
  if (seconds < 60) return `${seconds} s ago`;
  const minutes = Math.floor(seconds / 60);
  if (minutes < 60) return `${minutes} min ago`;
  return `${Math.floor(minutes / 60)} h ago`;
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
  return [device.family, endpoint, serial ? `serial ${serial}` : undefined,
    device.capabilities.join(' · ')].filter(Boolean).join(' · ');
};

const eventContext = (event: DiagnosticEventRecord, devices?: StationDevice[]) => {
  const parts: string[] = [];
  const subject = deviceName(event.subject, devices);
  if (subject) parts.push(subject);
  if (event.capability) parts.push(event.capability);
  if (event.previous_state && event.current_state) {
    parts.push(`${event.previous_state} → ${event.current_state}`);
  }
  if (event.inventory) {
    parts.push(`${event.inventory.found}/${event.inventory.accepted} found`);
    if (event.inventory.missing) parts.push(`${event.inventory.missing} missing`);
    if (event.inventory.replaced) parts.push(`${event.inventory.replaced} replaced`);
  }
  if (event.status !== 'ok') parts.push(`${event.status} · ${event.context}`);
  return parts.join(' · ');
};

export function DiagnosticsView({
  platform, mqtt, events, driverInputs, inventory, devices, system, time, error, loading, onRefresh,
  onInventoryRefresh,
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

  return <section class="diagnostics-view">
    <div class="panel-heading diagnostics-heading">
      <div><p class="eyebrow">System inspection</p><h2>Diagnostics</h2></div>
      <button class="refresh-button" type="button" disabled={loading} onClick={onRefresh}>
        {loading ? 'Reading…' : 'Refresh'}
      </button>
    </div>

    {error && <div class="settings-error" role="alert">{error}</div>}
    {!platform && !error && <div class="settings-empty">Reading platform diagnostics…</div>}

    {platform && <>
      <div class="diagnostics-summary">
        <article class="diagnostic-panel">
          <p class="eyebrow">System</p>
          <strong class={`diagnostic-state ${system?.status ?? 'starting'}`}>
            {system?.status ?? 'starting'}
          </strong>
          <dl>
            <div><dt>Issue</dt><dd>{system?.issue ?? 'none'}</dd></div>
            <div><dt>Owner authority</dt><dd>{system?.subsystems.authentication.authority ?? 'starting'}</dd></div>
            {(system?.subsystems.authentication.storage_detail ?? 0) !== 0 &&
              <div><dt>Auth storage detail</dt><dd>{system?.subsystems.authentication.storage_detail}</dd></div>}
            {(system?.subsystems.authentication.crypto_detail ?? 0) !== 0 &&
              <div><dt>Auth crypto detail</dt><dd>{system?.subsystems.authentication.crypto_detail}</dd></div>}
            <div><dt>Uptime</dt><dd>{uptime(platform.uptime_ms)}</dd></div>
            <div><dt>Reset</dt><dd>{platform.platform.reset.reason} ({platform.platform.reset.code})</dd></div>
          </dl>
        </article>
        <article class="diagnostic-panel">
          <p class="eyebrow">System time</p>
          <strong>{localWallTime(time)}</strong>
          <dl>
            <div><dt>Validity / source</dt><dd>{time?.validity ?? 'unavailable'} · {time?.source ?? 'none'}</dd></div>
            <div><dt>Time zone</dt><dd>{time?.time_zone || 'unavailable'}</dd></div>
            <div><dt>Last synchronization</dt><dd>{time?.last_synchronization.result ?? 'none'}
              {time?.last_synchronization.age_ms !== null && time?.last_synchronization.age_ms !== undefined
                ? ` · ${uptime(time.last_synchronization.age_ms)} ago` : ''}</dd></div>
            <div><dt>IANA catalogue</dt><dd>{time?.catalog_version ?? 'unavailable'}</dd></div>
          </dl>
        </article>
        <article class="diagnostic-panel">
          <p class="eyebrow">Firmware</p>
          <strong>{platform.build.project} {platform.build.version}</strong>
          <dl>
            <div><dt>ESP-IDF</dt><dd>{platform.build.idf_version}</dd></div>
            <div><dt>Board</dt><dd>{platform.build.board_profile}</dd></div>
            <div><dt>ELF SHA-256</dt><dd class="diagnostic-hash">{platform.build.app_elf_sha256}</dd></div>
          </dl>
        </article>
        <article class="diagnostic-panel">
          <p class="eyebrow">Platform</p>
          <strong>{platform.platform.target.toUpperCase()}</strong>
          <dl>
            <div><dt>Cores</dt><dd>{platform.platform.core_count}</dd></div>
            <div><dt>Silicon revision</dt><dd>{platform.platform.silicon_revision}</dd></div>
            <div><dt>Configured clock</dt><dd>{platform.platform.configured_cpu_mhz} MHz</dd></div>
          </dl>
        </article>
        <article class="diagnostic-panel">
          <p class="eyebrow">MQTT telemetry</p>
          <strong class={`diagnostic-state ${mqtt?.state === 'fault' ? 'failed' :
            mqtt?.state === 'connected' ? 'healthy' : 'starting'}`}>
            {mqtt?.state ?? 'unavailable'}
          </strong>
          <dl>
            <div><dt>Enabled / session</dt><dd>{mqtt?.enabled ? 'enabled' : 'disabled'} · {' '}
              {mqtt?.session_usable ? 'usable' : 'not usable'}</dd></div>
            <div><dt>Last publication</dt><dd>{mqtt?.last_publication.generation === null || !mqtt
              ? 'none'
              : `generation ${mqtt.last_publication.generation} · ${Math.floor((mqtt.last_publication.age_ms ?? 0) / 1000)} s ago`}</dd></div>
            <div><dt>Connections / disconnects</dt><dd>{mqtt?.counters.connections ?? 0} / {' '}
              {mqtt?.counters.disconnects ?? 0}</dd></div>
            <div><dt>Publication failures</dt><dd>{mqtt?.counters.publication_failures ?? 0}</dd></div>
            {(mqtt?.last_error.status ?? 'ok') !== 'ok' && <div><dt>Last error</dt><dd>
              {mqtt?.last_error.status} · {mqtt?.last_error.detail}
            </dd></div>}
          </dl>
        </article>
        <article class="diagnostic-panel">
          <p class="eyebrow">Station loop</p>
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
          <small class="diagnostic-note">Serialized pass wall time, not CPU utilization.</small>
        </article>
      </div>

      <div class="resource-grid" aria-label="Resource headroom">
        {resources.map((resource) => <article class={`resource-card ${resource.status}`} key={resource.name}>
          <div><p class="eyebrow">{resource.name}</p><strong>{resource.present ? `${resource.used.toFixed(1)}% used` : 'Not present'}</strong></div>
          {resource.present && <dl>
            <div><dt>Free / total</dt><dd>{bytes(resource.free)} / {bytes(resource.total)}</dd></div>
            <div><dt>Peak used</dt><dd>{resource.peak.toFixed(1)}%</dd></div>
            <div><dt>Minimum free</dt><dd>{bytes(resource.minimum)}</dd></div>
            {resource.largest !== null && <div><dt>Largest block</dt><dd>{bytes(resource.largest)}</dd></div>}
          </dl>}
        </article>)}
      </div>

      <article class="diagnostic-panel feature-panel">
        <div><p class="eyebrow">Compiled features</p><strong>{platform.features.sensor_driver_capacity} sensor-driver slots</strong></div>
        <div class="feature-list">{features(platform).map(([name, enabled]) =>
          <span class={enabled ? 'enabled' : 'disabled'} key={name}>{name}</span>)}</div>
      </article>

      <article class="diagnostic-panel inventory-panel">
        <div class="event-heading">
          <div>
            <p class="eyebrow">Accepted hardware inventory</p>
            <strong>{inventory?.repository?.generation === null || !inventory?.repository
              ? 'No authoritative generation'
              : `Generation ${inventory.repository.generation}`}</strong>
          </div>
          <small>{inventory?.control
            ? `${inventory.control.state} · ${inventory.control.last_status}`
            : 'Waiting for inventory state'}</small>
        </div>
        {!inventory && <div class="settings-empty">Reading hardware inventory…</div>}
        {inventory?.state === 'starting' &&
          <div class="settings-empty">Hardware inventory is not initialized yet.</div>}
        {inventory?.state === 'ready' && <>
          <dl class="inventory-summary">
            <div><dt>Repository</dt><dd>{inventory.repository?.load ?? 'unavailable'}
              {(inventory.repository?.storage_detail ?? 0) !== 0
                ? ` · detail ${inventory.repository?.storage_detail}` : ''}</dd></div>
            <div><dt>Observed set</dt><dd>{inventory.observation?.kind === 'current_discovery'
              ? 'Startup reconciliation'
              : inventory.observation?.kind?.replaceAll('_', ' ') ?? 'unavailable'}</dd></div>
            <div><dt>Reconciliation</dt><dd>{inventory.observation?.reconciliation ?? 'unavailable'}</dd></div>
            {inventory.observation && <div><dt>Summary</dt><dd>
              {inventory.observation.summary.matched} matched · {inventory.observation.summary.missing} missing · {' '}
              {inventory.observation.summary.replaced} replaced · {inventory.observation.summary.additional} additional
            </dd></div>}
          </dl>
          {inventory.accepted.length === 0 &&
            <div class="settings-empty">The accepted inventory contains no devices.</div>}
          <div class="inventory-list">
            {inventory.accepted.map((record) => <section class="inventory-record" key={record.expected.instance}>
              <div>
                <strong>{inventoryDeviceName(record.expected)}</strong>
                <small>{inventoryDeviceContext(record.expected)}</small>
              </div>
              <span class={`inventory-match ${record.match ?? 'pending'}`}>
                {record.match ?? 'not observed'}
              </span>
              {record.match === 'replaced' && record.observed && <div class="inventory-observed">
                <small>Observed instead</small>
                <strong>{inventoryDeviceName(record.observed)}</strong>
                <small>{inventoryDeviceContext(record.observed)}</small>
              </div>}
            </section>)}
            {inventory.additional.map((device) => <section class="inventory-record additional" key={device.instance}>
              <div>
                <strong>{inventoryDeviceName(device)}</strong>
                <small>{inventoryDeviceContext(device)}</small>
              </div>
              <span class="inventory-match additional">additional</span>
            </section>)}
          </div>
          {inventory.control?.has_proposal && <small class="diagnostic-note">
            This complete rescan proposal is not authoritative until explicitly accepted.
          </small>}
          {inventory.observation?.kind === 'current_discovery' && <small class="diagnostic-note">
            Normal startup checks accepted hardware only. Use Rescan hardware to discover additional compiled devices.
          </small>}
          <InventoryControlPanel inventory={inventory}
            authority={system?.subsystems.authentication.authority}
            onInventoryRefresh={onInventoryRefresh} />
        </>}
      </article>

      <article class="diagnostic-panel input-panel">
        <div class="event-heading">
          <div><p class="eyebrow">Applied driver inputs</p><strong>{driverInputs?.inputs.length ?? 0} declared</strong></div>
          <small>{driverInputs?.state === 'ready' ? 'Current volatile state' : 'Waiting for input dispatch'}</small>
        </div>
        {!driverInputs && <div class="settings-empty">Reading driver inputs…</div>}
        {driverInputs?.state === 'starting' && <div class="settings-empty">Driver inputs are not initialized yet.</div>}
        {driverInputs?.state === 'ready' && inputGroups.length === 0 &&
          <div class="settings-empty">No enabled driver declares an external input.</div>}
        {inputGroups.map((group) => <section class="input-group" key={group.name}>
          <strong>{group.name}</strong>
          {group.inputs.map((input) => <div class="input-record" key={`${input.target.instance}-${input.capability}`}>
            <div>
              <span>{input.capability.replaceAll('_', ' ')}</span>
              <small>{input.purpose} · {input.requirement} · {input.quality_policy}</small>
            </div>
            <div class="input-result">
              <strong class={input.state}>{input.state}</strong>
              <small>{input.last_result.status} · {input.last_result.context}
                {input.last_result.detail ? ` · ${input.last_result.detail}` : ''}</small>
              <small>{input.last_applied_ms === null
                ? 'Never applied'
                : `Applied ${eventAge(platform.uptime_ms, input.last_applied_ms)}`}</small>
              {input.last_applied_provenance && <small>
                {input.last_applied_provenance.producer} · {input.last_applied_provenance.sources
                  .map((source) => deviceName(source, devices) ?? source).join(' + ')}
              </small>}
            </div>
          </div>)}
        </section>)}
      </article>

      <article class="diagnostic-panel event-panel">
        <div class="event-heading">
          <div><p class="eyebrow">Volatile significant events</p><strong>{events?.count ?? 0} retained</strong></div>
          <small>{events?.overwritten ? `${events.overwritten} older events overwritten` : `Capacity ${events?.capacity ?? 0}`}</small>
        </div>
        {!events && <div class="settings-empty">Reading event history…</div>}
        {events && events.events.length === 0 && <div class="settings-empty">No significant event recorded.</div>}
        {events && <ol class="event-list">{[...events.events].reverse().map((event) =>
          <li class={`diagnostic-event ${event.severity}`} key={event.sequence}>
            <span class="event-marker" aria-hidden="true" />
            <div>
              <div class="event-title"><strong>{eventLabels[event.event] ?? event.event}</strong><time>{eventAge(platform.uptime_ms, event.timestamp_ms)}</time></div>
              {eventContext(event, devices) && <small>{eventContext(event, devices)}</small>}
            </div>
          </li>)}</ol>}
      </article>
    </>}
  </section>;
}
