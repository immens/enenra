import { useCallback, useEffect, useMemo, useRef, useState } from 'preact/hooks';

import {
  fetchConfiguration, fetchDiagnosticEvents, fetchDriverInputDiagnostics, fetchHistory,
  fetchInventoryDiagnostics, fetchMaintenanceDiagnostics, fetchMqttDiagnostics,
  fetchAmbientLightDiagnostics, fetchAssessmentDiagnostics,
  fetchNetworkDiagnostics, fetchPlatformDiagnostics, fetchStation, fetchSystemHealth,
  fetchSystemTime, fetchTimeZoneCatalog, fetchWeather,
} from './api';
import { DiagnosticsView } from './DiagnosticsView';
import { Icon } from './Icon';
import { HistoryChartFrame } from './HistoryChart';
import { historyMetricChoices, selectedHistoryMetric } from './historyMetricChoices';
import {
  attentionFactorLabel, conditionLevelLabel, metricIconName, metricLabel, metricStatusLabel, qualityIconName,
  systemHealthIssueLabel, unitLabel,
} from './presentation';
import { SettingsView } from './SettingsView';
import { WeatherPanel } from './WeatherPanel';
import { metricCardClass } from './ui';
import type {
  AmbientLightDiagnosticsResponse, AssessmentDiagnosticsResponse,
  ConfigurationResponse, DiagnosticEventsResponse, DriverInputDiagnosticsResponse, HistoryResponse,
  InventoryDiagnosticsResponse, MqttDiagnosticsResponse, NetworkDiagnosticsResponse,
  MaintenanceDiagnosticsResponse, PlatformDiagnosticsResponse, StationMetric, StationResponse,
  SystemHealthResponse, SystemTimeResponse, TimeZoneCatalogResponse,
  WeatherResponse,
} from './types';

const metricOrder = [
  'carbon_dioxide', 'pm_mass_concentration_2_5', 'pm_mass_concentration_10',
  'nox_index', 'voc_index',
  'total_volatile_organic_compounds', 'temperature', 'relative_humidity',
  'atmospheric_pressure',
];

const metricRank = (id: string) => {
  const rank = metricOrder.indexOf(id);
  return rank < 0 ? metricOrder.length : rank;
};

const valueText = (metric: StationMetric) => {
  if (metric.value === null) return '—';
  if (typeof metric.value !== 'number') return metric.value;
  if (metric.id === 'temperature' || metric.id === 'relative_humidity') return metric.value.toFixed(1);
  return metric.value.toFixed(metric.value < 100 ? 1 : 0);
};

const settle = async <T,>(request: Promise<T>): Promise<PromiseSettledResult<T>> => {
  try {
    return { status: 'fulfilled', value: await request };
  } catch (reason) {
    return { status: 'rejected', reason };
  }
};

const systemIssueText = (health: SystemHealthResponse) => {
  switch (health.issue) {
    case 'project_storage_unavailable':
      return 'Persistent application storage is unavailable. Configuration and hardware inventory may not be reliable.';
    case 'configuration_unavailable':
      return 'Configuration could not be initialized. Review diagnostics before changing settings.';
    case 'configuration_safe_defaults': {
      const reason: Record<string, string> = {
        invalid: 'failed validation',
        corrupt: 'is corrupt',
        incompatible: 'uses an incompatible schema',
        storage_error: 'could not be read',
      };
      return `Saved configuration ${reason[health.subsystems.configuration.load] ?? 'was rejected'}; safe defaults are active.`;
    }
    case 'authentication_unavailable':
      return 'Device password verification is unavailable and state-changing operations are disabled.';
    case 'inventory_unavailable':
      return 'Accepted hardware inventory is unavailable. Sensor topology could not be trusted.';
    case 'inventory_mismatch': {
      const inventory = health.subsystems.inventory;
      return `Accepted hardware differs from discovery: ${inventory.missing} missing, ${inventory.replaced} replaced, ${inventory.additional} additional.`;
    }
    case 'station_unavailable':
      return 'Station initialization failed. Environmental data may be unavailable.';
    case 'none':
      return health.status === 'starting' ? 'System services are still starting.' : '';
  }
};

export function App() {
  const [page, setPage] = useState<'status' | 'diagnostics' | 'settings'>('status');
  const [station, setStation] = useState<StationResponse>();
  const [historyCatalog, setHistoryCatalog] = useState<HistoryResponse>();
  const [historySeries, setHistorySeries] = useState<HistoryResponse>();
  const [historyLoading, setHistoryLoading] = useState(false);
  const [weather, setWeather] = useState<WeatherResponse>();
  const [weatherRefresh, setWeatherRefresh] = useState(0);
  const [configuration, setConfiguration] = useState<ConfigurationResponse>();
  const [systemHealth, setSystemHealth] = useState<SystemHealthResponse>();
  const [platformDiagnostics, setPlatformDiagnostics] = useState<PlatformDiagnosticsResponse>();
  const [assessmentDiagnostics, setAssessmentDiagnostics] = useState<AssessmentDiagnosticsResponse>();
  const [mqttDiagnostics, setMqttDiagnostics] = useState<MqttDiagnosticsResponse>();
  const [lightDiagnostics, setLightDiagnostics] = useState<AmbientLightDiagnosticsResponse>();
  const [networkDiagnostics, setNetworkDiagnostics] = useState<NetworkDiagnosticsResponse>();
  const [systemTime, setSystemTime] = useState<SystemTimeResponse>();
  const [timeZoneCatalog, setTimeZoneCatalog] = useState<TimeZoneCatalogResponse>();
  const [timeZoneCatalogError, setTimeZoneCatalogError] = useState<string>();
  const [diagnosticEvents, setDiagnosticEvents] = useState<DiagnosticEventsResponse>();
  const [driverInputDiagnostics, setDriverInputDiagnostics] =
    useState<DriverInputDiagnosticsResponse>();
  const [inventoryDiagnostics, setInventoryDiagnostics] = useState<InventoryDiagnosticsResponse>();
  const [maintenanceDiagnostics, setMaintenanceDiagnostics] =
    useState<MaintenanceDiagnosticsResponse>();
  const [error, setError] = useState<string>();
  const [configurationError, setConfigurationError] = useState<string>();
  const [platformError, setPlatformError] = useState<string>();
  const [platformLoading, setPlatformLoading] = useState(false);
  const [diagnosticRefresh, setDiagnosticRefresh] = useState(0);
  const [authorityRefresh, setAuthorityRefresh] = useState(0);
  const [configurationRefresh, setConfigurationRefresh] = useState(0);
  const [expert, setExpert] = useState(false);
  const [selectedMetricId, setSelectedMetricId] = useState<string>();
  const stationEtag = useRef<string>();
  const historyCatalogEtag = useRef<string>();
  const weatherEtag = useRef<string>();
  const configurationEtag = useRef<string>();
  const systemHealthEtag = useRef<string>();

  useEffect(() => {
    let stopped = false;
    let timer = 0;
    let failures = 0;
    let inFlight = false;
    const lifetime = new AbortController();
    const poll = async () => {
      if (stopped || document.hidden || inFlight) return;
      inFlight = true;
      try {
        const update = await fetchStation(stationEtag.current, lifetime.signal);
        if (stopped) return;
        if (!update.unchanged && update.value) setStation(update.value);
        stationEtag.current = update.etag;
        failures = 0;
        setError(undefined);
      } catch (reason) {
        if (!stopped) {
          ++failures;
          setError(reason instanceof Error ? reason.message : 'Status unavailable');
        }
      } finally {
        inFlight = false;
        if (!stopped && !document.hidden) {
          const delay = failures === 0 ? 1_000 : Math.min(30_000, 1_000 * 2 ** Math.min(5, failures));
          timer = window.setTimeout(poll, delay);
        }
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      if (!document.hidden && !inFlight) void poll();
    };
    document.addEventListener('visibilitychange', visibility);
    void poll();
    return () => {
      stopped = true;
      lifetime.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    };
  }, []);

  useEffect(() => {
    let stopped = false;
    let timer = 0;
    let inFlight = false;
    const lifetime = new AbortController();
    const poll = async () => {
      if (stopped || document.hidden || inFlight) return;
      inFlight = true;
      try {
        const update = await fetchWeather(weatherEtag.current, lifetime.signal);
        if (stopped) return;
        if (!update.unchanged && update.value) setWeather(update.value);
        weatherEtag.current = update.etag;
      } catch {
        // Indoor status remains useful when external weather is temporarily unavailable.
      } finally {
        inFlight = false;
        if (!stopped && !document.hidden) timer = window.setTimeout(poll, 60_000);
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      if (!document.hidden && !inFlight) void poll();
    };
    document.addEventListener('visibilitychange', visibility);
    void poll();
    return () => {
      stopped = true;
      lifetime.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    };
  }, [weatherRefresh]);

  useEffect(() => {
    if (page !== 'diagnostics') return;
    let stopped = false;
    const load = async () => {
      setPlatformLoading(true);
      try {
        // ESP-IDF dispatches all handlers on one synchronous HTTP task. Sequential requests avoid
        // consuming the complete six-socket browser budget without increasing response latency.
        const assessmentResult = await settle(fetchAssessmentDiagnostics());
        if (stopped) return;
        setAssessmentDiagnostics(assessmentResult.status === 'fulfilled'
          ? assessmentResult.value.value : undefined);
        const platformResult = await settle(fetchPlatformDiagnostics());
        if (stopped) return;
        const mqttResult = await settle(fetchMqttDiagnostics());
        if (stopped) return;
        const lightResult = await settle(fetchAmbientLightDiagnostics());
        if (stopped) return;
        const networkResult = await settle(fetchNetworkDiagnostics());
        if (stopped) return;
        const weatherResult = await settle(fetchWeather());
        if (stopped) return;
        const timeResult = await settle(fetchSystemTime());
        if (stopped) return;
        const eventResult = await settle(fetchDiagnosticEvents());
        if (stopped) return;
        const inputResult = await settle(fetchDriverInputDiagnostics());
        if (stopped) return;
        const inventoryResult = await settle(fetchInventoryDiagnostics());
        if (stopped) return;
        const maintenanceResult = await settle(fetchMaintenanceDiagnostics());
        if (stopped) return;
        if (platformResult.status === 'fulfilled' && platformResult.value.value) {
          setPlatformDiagnostics(platformResult.value.value);
        }
        if (mqttResult.status === 'fulfilled' && mqttResult.value.value) {
          setMqttDiagnostics(mqttResult.value.value);
        }
        if (lightResult.status === 'fulfilled' && lightResult.value.value) {
          setLightDiagnostics(lightResult.value.value);
        } else {
          setLightDiagnostics(undefined);
        }
        if (networkResult.status === 'fulfilled' && networkResult.value.value) {
          setNetworkDiagnostics(networkResult.value.value);
        }
        if (weatherResult.status === 'fulfilled' && weatherResult.value.value) {
          setWeather(weatherResult.value.value);
          weatherEtag.current = weatherResult.value.etag;
        }
        if (timeResult.status === 'fulfilled' && timeResult.value.value) {
          setSystemTime(timeResult.value.value);
        }
        if (eventResult.status === 'fulfilled' && eventResult.value.value) {
          setDiagnosticEvents(eventResult.value.value);
        }
        if (inputResult.status === 'fulfilled' && inputResult.value.value) {
          setDriverInputDiagnostics(inputResult.value.value);
        }
        if (inventoryResult.status === 'fulfilled' && inventoryResult.value.value) {
          setInventoryDiagnostics(inventoryResult.value.value);
        }
        if (maintenanceResult.status === 'fulfilled' && maintenanceResult.value.value) {
          setMaintenanceDiagnostics(maintenanceResult.value.value);
        }
        const failures = [assessmentResult, platformResult, mqttResult, lightResult, networkResult, weatherResult, timeResult,
          eventResult, inputResult, inventoryResult, maintenanceResult]
          .filter((result) => result.status === 'rejected')
          .map((result) => result.status === 'rejected' && result.reason instanceof Error
            ? result.reason.message : 'Diagnostics unavailable');
        setPlatformError(failures.length ? failures.join(' · ') : undefined);
      } finally {
        if (!stopped) setPlatformLoading(false);
      }
    };
    void load();
    return () => {
      stopped = true;
    };
  }, [page, diagnosticRefresh]);

  useEffect(() => {
    let stopped = false;
    let timer = 0;
    let failures = 0;
    let inFlight = false;
    const poll = async () => {
      if (stopped || document.hidden || inFlight) return;
      inFlight = true;
      let nextDelay = 30_000;
      try {
        const update = await fetchSystemHealth(systemHealthEtag.current);
        if (stopped) return;
        if (!update.unchanged && update.value) {
          setSystemHealth(update.value);
          nextDelay = update.value.status === 'starting' ? 1_000 : 30_000;
        }
        systemHealthEtag.current = update.etag;
        failures = 0;
      } catch {
        if (!stopped) ++failures;
        nextDelay = Math.min(30_000, 1_000 * 2 ** Math.min(5, failures));
      } finally {
        inFlight = false;
        if (!stopped && !document.hidden) timer = window.setTimeout(poll, nextDelay);
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      if (!document.hidden && !inFlight) void poll();
    };
    document.addEventListener('visibilitychange', visibility);
    void poll();
    return () => {
      stopped = true;
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    };
  }, [diagnosticRefresh, authorityRefresh]);

  useEffect(() => {
    if (page !== 'settings') return;
    let stopped = false;
    const load = async () => {
      try {
        const update = await fetchConfiguration(configurationEtag.current);
        if (stopped) return;
        if (!update.unchanged && update.value) setConfiguration(update.value);
        configurationEtag.current = update.etag;
        setConfigurationError(undefined);
      } catch (reason) {
        if (!stopped) {
          setConfigurationError(
            reason instanceof Error ? reason.message : 'Configuration unavailable',
          );
        }
      }
    };
    void load();
    return () => {
      stopped = true;
    };
  }, [page, configurationRefresh]);

  useEffect(() => {
    if (page !== 'settings') return;
    let stopped = false;
    const load = async () => {
      try {
        const update = await fetchSystemTime();
        if (!stopped && update.value) setSystemTime(update.value);
      } catch {
        if (!stopped) setSystemTime(undefined);
      }
    };
    void load();
    return () => {
      stopped = true;
    };
  }, [page]);

  useEffect(() => {
    if (page !== 'settings' || timeZoneCatalog !== undefined) return;
    let stopped = false;
    const load = async () => {
      try {
        const update = await fetchTimeZoneCatalog();
        if (stopped) return;
        if (update.value) setTimeZoneCatalog(update.value);
        setTimeZoneCatalogError(undefined);
      } catch (reason) {
        if (!stopped) {
          setTimeZoneCatalogError(
            reason instanceof Error ? reason.message : 'Time-zone catalogue unavailable',
          );
        }
      }
    };
    void load();
    return () => {
      stopped = true;
    };
  }, [page, timeZoneCatalog]);

  const metrics = useMemo(() => [...(station?.metrics ?? [])]
    .sort((left, right) => metricRank(left.id) - metricRank(right.id)), [station]);
  const historyChoices = useMemo(() => historyCatalog
    ? historyMetricChoices(historyCatalog, station?.metrics)
      .sort((left, right) => metricRank(left.id) - metricRank(right.id))
    : [], [historyCatalog, station]);
  const selectedTrend = selectedHistoryMetric(historyChoices, selectedMetricId);

  useEffect(() => {
    if (page !== 'status' || station?.state !== 'ready') return;
    let stopped = false;
    const controller = new AbortController();
    const load = async () => {
      try {
        const update = await fetchHistory(undefined, undefined, historyCatalogEtag.current,
          controller.signal);
        if (stopped) return;
        if (!update.unchanged && update.value) setHistoryCatalog(update.value);
        historyCatalogEtag.current = update.etag;
      } catch {
        // Current status remains useful when the trend catalogue is temporarily unavailable.
      }
    };
    void load();
    return () => {
      stopped = true;
      controller.abort();
    };
  }, [page, station?.state]);

  useEffect(() => {
    if (selectedTrend?.id !== selectedMetricId) {
      setHistoryLoading(selectedTrend !== undefined);
      setSelectedMetricId(selectedTrend?.id);
    }
  }, [selectedMetricId, selectedTrend?.id]);

  useEffect(() => {
    if (page !== 'status' || station?.state !== 'ready' || !selectedMetricId) {
      setHistorySeries(undefined);
      setHistoryLoading(false);
      return;
    }
    let stopped = false;
    let timer = 0;
    let inFlight = false;
    let firstLoad = true;
    let etag: string | undefined;
    const controller = new AbortController();
    const poll = async () => {
      if (stopped || document.hidden || inFlight) return;
      inFlight = true;
      if (firstLoad) setHistoryLoading(true);
      try {
        const update = await fetchHistory(selectedMetricId, undefined, etag, controller.signal);
        if (stopped) return;
        if (!update.unchanged && update.value) {
          setHistoryCatalog(update.value);
          setHistorySeries(update.value);
        }
        etag = update.etag;
      } catch {
        // Current status remains useful when trend export is temporarily unavailable.
      } finally {
        inFlight = false;
        if (!stopped) {
          if (firstLoad) {
            firstLoad = false;
            setHistoryLoading(false);
          }
          if (!document.hidden) timer = window.setTimeout(poll, 300_000);
        }
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      if (!document.hidden && !inFlight) void poll();
    };
    document.addEventListener('visibilitychange', visibility);
    void poll();
    return () => {
      stopped = true;
      controller.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    };
  }, [page, selectedMetricId, station?.state]);
  const condition = station?.attention?.overall.level;
  const authorityOpen = systemHealth?.subsystems.authentication.authority === 'open';
  const showOwnerPassword = () => {
    setPage('settings');
    window.requestAnimationFrame(() => {
      window.requestAnimationFrame(() => {
        const target = document.querySelector<HTMLElement>('#owner-password');
        target?.scrollIntoView({ behavior: 'smooth', block: 'start' });
        target?.focus({ preventScroll: true });
      });
    });
  };
  const refreshInventoryDiagnostics = useCallback(async () => {
    try {
      const update = await fetchInventoryDiagnostics();
      if (update.value) setInventoryDiagnostics(update.value);
      return update.value;
    } catch {
      return undefined;
    }
  }, []);
  const refreshMaintenanceDiagnostics = useCallback(async () => {
    try {
      const update = await fetchMaintenanceDiagnostics();
      if (update.value) setMaintenanceDiagnostics(update.value);
      return update.value;
    } catch {
      return undefined;
    }
  }, []);

  return <main class="mx-auto w-full max-w-[1152px] px-4 py-10 max-sm:px-2.5 max-sm:py-6">
    <header class="flex items-center justify-between gap-5 max-sm:items-start">
      <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Enenra · indoor environment</p><h1 class="mt-1 text-[clamp(2.5rem,9vw,5.5rem)] font-bold leading-[.92] tracking-[-.055em] uppercase">{conditionLevelLabel(condition)}</h1></div>
      <div class={error
        ? 'd-badge d-badge-soft d-badge-error gap-2'
        : 'd-badge d-badge-soft d-badge-success gap-2'}>
        <span class={error ? 'd-status d-status-error' : 'd-status d-status-success'} aria-hidden="true" />
        {error ? 'Disconnected' : station ? 'Live' : 'Connecting'}
      </div>
    </header>

    <nav class="d-tabs d-tabs-box my-5 w-fit" aria-label="Primary">
      <button class={page === 'status' ? 'd-tab d-tab-active' : 'd-tab'} type="button" aria-current={page === 'status' ? 'page' : undefined} onClick={() => setPage('status')}>Status</button>
      <button class={page === 'diagnostics' ? 'd-tab d-tab-active' : 'd-tab'} type="button" aria-current={page === 'diagnostics' ? 'page' : undefined} onClick={() => setPage('diagnostics')}>Diagnostics</button>
      <button class={page === 'settings' ? 'd-tab d-tab-active' : 'd-tab'} type="button" aria-current={page === 'settings' ? 'page' : undefined} onClick={() => setPage('settings')}>Settings</button>
    </nav>

    {authorityOpen && <section class="d-alert d-alert-soft d-alert-warning mb-5" role="alert">
      <div>
        <strong>Device changes are not password-protected</strong>
        <span>Set a device password before leaving Enenra on a shared local network.</span>
      </div>
      <button class="d-btn d-btn-soft" type="button" onClick={showOwnerPassword}>Set password</button>
    </section>}

    {page === 'status' ? <>{systemHealth && systemHealth.status !== 'healthy' &&
    <section class={systemHealth.status === 'failed'
      ? 'd-alert d-alert-soft d-alert-error my-5'
      : systemHealth.status === 'degraded'
        ? 'd-alert d-alert-soft d-alert-warning my-5'
        : 'd-alert d-alert-soft d-alert-info my-5'} role="alert">
      <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">System health</p><strong>{systemHealthIssueLabel(systemHealth.issue)}</strong></div>
      <span>{systemIssueText(systemHealth)}</span>
    </section>}

    {(!station?.attention || !station.attention.overall.available || station.attention.action !== 'none') &&
    <section class="d-alert d-alert-soft d-alert-warning my-6">
      <span>{!station?.attention ? 'Waiting for the first complete station model.'
        : station.attention.overall.available ? station.attention.action_text
        : 'Room condition is unavailable for the participating factors.'}</span>
      <small>{attentionFactorLabel(station?.attention?.factor)}</small>
    </section>}

    {weather && <WeatherPanel weather={weather} />}

    <section class="grid grid-cols-[repeat(auto-fit,minmax(min(100%,280px),1fr))] gap-3" aria-label="Current measurements">
      {metrics.map((metric) => {
        const metricIcon = metricIconName(metric.id);
        const qualityIcon = qualityIconName(metric.quality, metric.reason);
        return <article class={metricCardClass(metric.quality)} key={metric.id}>
        <div class="d-stat-title flex items-start justify-between gap-3">
          <span class="inline-flex items-center gap-2">{metricIcon && <Icon name={metricIcon} />}{metricLabel(metric.id)}</span>
          <span class="inline-flex items-center gap-1 text-right text-xs">
            {qualityIcon && <Icon name={qualityIcon} class="size-4" />}
            {metricStatusLabel(metric.quality, metric.reason)}
          </span></div>
        <div class="d-stat-value mt-4 flex flex-wrap items-baseline gap-x-2 leading-tight tabular-nums">
          {valueText(metric)} <small>{unitLabel(metric.unit)}</small>
        </div>
        <div class="d-stat-desc mt-2 flex justify-between gap-3">{metric.age_ms === null ? 'unknown age' : `${Math.round(metric.age_ms / 1000)} s ago`}</div>
      </article>; })}
      {metrics.length === 0 && <article class="d-stat rounded-box border border-base-300 bg-base-200 text-base-content/60">Waiting for sensor data…</article>}
    </section>

    {historyCatalog && historyCatalog.bucket_count > 0 && <section class="d-card d-card-border mt-4 bg-base-200 p-5">
      <div class="flex items-center justify-between gap-5 max-sm:flex-col max-sm:items-stretch">
        <div class="shrink-0"><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Volatile history</p><h2>Last 24 hours</h2></div>
        {selectedTrend && <select class="d-select w-full sm:max-w-sm" aria-label="Trend metric" value={selectedTrend.id}
          onChange={(event) => {
            setHistoryLoading(true);
            setSelectedMetricId(event.currentTarget.value);
          }}>
          {historyChoices.map((choice) => <option value={choice.id} key={choice.id}>{metricLabel(choice.id)}</option>)}
        </select>}
      </div>
      {selectedTrend ? <>
        {station?.state === 'ready' && !selectedTrend.hasCurrentReading &&
          <p class="mt-3 text-sm text-base-content/60">No current reading; showing retained history.</p>}
        <HistoryChartFrame history={historySeries} loading={historyLoading}
          selectedMetricId={selectedTrend.id} selectedHasHistory={selectedTrend.hasHistory} />
      </> : <p class="mt-3 text-sm text-base-content/60">No measurements in the current history window yet.</p>}
    </section>}

    </> : page === 'settings' ? <SettingsView
      configuration={configuration}
      timeZoneCatalog={timeZoneCatalog}
      timeZoneCatalogError={timeZoneCatalogError}
      systemTime={systemTime}
      weatherProviders={weather?.providers}
      error={configurationError}
      expert={expert}
      authority={systemHealth?.subsystems.authentication.authority}
      onExpertChange={setExpert}
      onAuthorityChanged={() => setAuthorityRefresh((value) => value + 1)}
      onConfigurationChanged={() => {
        configurationEtag.current = undefined;
        setConfigurationRefresh((value) => value + 1);
      }}
      onWeatherConfigurationChanged={() => {
        configurationEtag.current = undefined;
        weatherEtag.current = undefined;
        setWeather(undefined);
        setWeatherRefresh((value) => value + 1);
        setConfigurationRefresh((value) => value + 1);
      }}
      onSystemTimeChanged={async () => {
        const update = await fetchSystemTime();
        if (update.value) setSystemTime(update.value);
      }}
    /> : <DiagnosticsView
      platform={platformDiagnostics}
      assessment={assessmentDiagnostics}
      mqtt={mqttDiagnostics}
      light={lightDiagnostics}
      network={networkDiagnostics}
      weather={weather}
      events={diagnosticEvents}
      driverInputs={driverInputDiagnostics}
      inventory={inventoryDiagnostics}
      maintenance={maintenanceDiagnostics}
      devices={station?.devices}
      system={systemHealth}
      time={systemTime}
      error={platformError}
      loading={platformLoading}
      onRefresh={() => setDiagnosticRefresh((value) => value + 1)}
      onInventoryRefresh={refreshInventoryDiagnostics}
      onMaintenanceRefresh={refreshMaintenanceDiagnostics}
    />}
  </main>;
}
