import type { PlatformDiagnosticsResponse, SystemHealthResponse } from './types';

interface DiagnosticsViewProps {
  platform?: PlatformDiagnosticsResponse;
  system?: SystemHealthResponse;
  error?: string;
  loading: boolean;
  onRefresh: () => void;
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

const features = (platform: PlatformDiagnosticsResponse) => [
  ['Sensor station', platform.features.sensor_station],
  ['Network', platform.features.network],
  ['Trend history', platform.features.trend_history],
  ['Web status', platform.features.web_status],
  ['RGB output', platform.features.rgb_output],
  ['SSD1306 output', platform.features.ssd1306_output],
  ['Protected storage', platform.features.protected_storage],
] as const;

export function DiagnosticsView({
  platform, system, error, loading, onRefresh,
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

  return <section class="diagnostics-view">
    <div class="panel-heading diagnostics-heading">
      <div><p class="eyebrow">Read-only · request-time</p><h2>Diagnostics</h2></div>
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
    </>}
  </section>;
}
