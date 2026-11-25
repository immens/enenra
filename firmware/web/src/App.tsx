import { useCallback, useEffect, useMemo, useRef, useState } from 'preact/hooks';

import {
  fetchConfiguration, fetchDiagnosticEvents, fetchDiagnosticsOverview, fetchDriverInputDiagnostics,
  fetchHistory, fetchInventoryDiagnostics, fetchMaintenanceDiagnostics,
  fetchPlatformDiagnostics, fetchStation, fetchSystemHealth,
  fetchSystemTime, fetchTimeZoneCatalog, fetchWeather,
} from './api';
import { DiagnosticsView } from './DiagnosticsView';
import { HistoryChartFrame } from './HistoryChart';
import { historyMetricChoices, selectedHistoryMetric } from './historyMetricChoices';
import {
  attentionFactorLabel, conditionLevelLabel, metricLabel, systemHealthIssueLabel,
} from './presentation';
import { SettingsView } from './SettingsView';
import { WeatherPanel } from './WeatherPanel';
import { useWeatherClock, type ReceivedWeather } from './weatherClock';
import { StatusSummary } from './StatusSummary';
import type {
  ConfigurationResponse, DiagnosticEventsResponse, DiagnosticsOverviewResponse,
  DriverInputDiagnosticsResponse, HistoryResponse, InventoryDiagnosticsResponse,
  MaintenanceDiagnosticsResponse, PlatformDiagnosticsResponse, StationResponse,
  SystemHealthResponse, SystemTimeResponse, TimeZoneCatalogResponse,
} from './types';

const metricOrder = [
  'carbon_dioxide', 'pm_mass_concentration_2_5', 'pm_mass_concentration_10',
  'formaldehyde', 'nox_index', 'voc_index',
  'total_volatile_organic_compounds', 'temperature', 'relative_humidity',
  'atmospheric_pressure',
];

const metricRank = (id: string) => {
  const rank = metricOrder.indexOf(id);
  return rank < 0 ? metricOrder.length : rank;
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
  const [weatherSample, setWeather] = useState<ReceivedWeather>();
  const [weatherReadFailed, setWeatherReadFailed] = useState(false);
  const weather = useWeatherClock(weatherSample);
  const [weatherRefresh, setWeatherRefresh] = useState(0);
  const [configuration, setConfiguration] = useState<ConfigurationResponse>();
  const [systemHealth, setSystemHealth] = useState<SystemHealthResponse>();
  const [platformDiagnostics, setPlatformDiagnostics] = useState<PlatformDiagnosticsResponse>();
  const [overview, setOverview] = useState<DiagnosticsOverviewResponse>();
  const [systemTime, setSystemTime] = useState<SystemTimeResponse>();
  const [timeZoneCatalog, setTimeZoneCatalog] = useState<TimeZoneCatalogResponse>();
  const [timeZoneCatalogError, setTimeZoneCatalogError] = useState<string>();
  const [timeZoneCatalogRequest, setTimeZoneCatalogRequest] = useState(0);
  const [diagnosticEvents, setDiagnosticEvents] = useState<DiagnosticEventsResponse>();
  const [driverInputDiagnostics, setDriverInputDiagnostics] =
    useState<DriverInputDiagnosticsResponse>();
  const [inventoryDiagnostics, setInventoryDiagnostics] = useState<InventoryDiagnosticsResponse>();
  const [maintenanceDiagnostics, setMaintenanceDiagnostics] =
    useState<MaintenanceDiagnosticsResponse>();
  const [error, setError] = useState<string>();
  const [configurationError, setConfigurationError] = useState<string>();
  const [settingsTimeError, setSettingsTimeError] = useState<string>();
  const [overviewError, setOverviewError] = useState<string>();
  const [overviewLoading, setOverviewLoading] = useState(true);
  const [overviewReadAt, setOverviewReadAt] = useState<Date>();
  const [detailsOpen, setDetailsOpen] = useState(false);
  const [detailsLoading, setDetailsLoading] = useState(false);
  const [detailsError, setDetailsError] = useState<string>();
  const [detailsRefresh, setDetailsRefresh] = useState(0);
  const [authorityRefresh, setAuthorityRefresh] = useState(0);
  const [configurationRefresh, setConfigurationRefresh] = useState(0);
  const [expert, setExpert] = useState(false);
  const [selectedMetricId, setSelectedMetricId] = useState<string>();
  const stationEtag = useRef<string>();
  const historyCatalogEtag = useRef<string>();
  const weatherEtag = useRef<string>();
  const configurationEtag = useRef<string>();
  const systemHealthEtag = useRef<string>();
  const maintenanceRead = useRef({ started: 0, published: 0 });
  const publishMaintenance = useCallback((read: number, snapshot?: MaintenanceDiagnosticsResponse) => {
    if (read < maintenanceRead.current.published) return;
    maintenanceRead.current.published = read;
    setMaintenanceDiagnostics(snapshot);
  }, []);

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
        setWeatherReadFailed(false);
        if (!update.unchanged && update.value) setWeather({ value: update.value, receivedAt: performance.now() });
        weatherEtag.current = update.etag;
      } catch {
        if (!stopped) setWeatherReadFailed(true);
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
    if (page !== 'diagnostics') {
      setDetailsOpen(false);
      setOverviewLoading(true);
      setOverviewError(undefined);
      return;
    }
    const controller = new AbortController();
    const { signal } = controller;
    let timer = 0;
    let failures = 0;
    let inFlight = false;
    const poll = async () => {
      if (signal.aborted || document.hidden || inFlight) return;
      inFlight = true;
      const read = ++maintenanceRead.current.started;
      try {
        const { value } = await fetchDiagnosticsOverview(signal);
        if (signal.aborted) return;
        if (value === undefined) throw new Error('Empty diagnostics overview');
        setOverview(value);
        setOverviewReadAt(new Date());
        publishMaintenance(read, value.maintenance ?? undefined);
        failures = 0;
        const missing = [
          ['room condition', value.assessment], ['maintenance', value.maintenance],
          ['network', value.network], ['MQTT', value.mqtt],
          ['ambient light', value.light], ['time', value.time],
        ].filter(([, section]) => section === null).map(([name]) => name);
        setOverviewError(missing.length ? `Diagnostics unavailable for ${missing.join(', ')}.` : undefined);
      } catch {
        if (signal.aborted) return;
        failures = Math.min(3, failures + 1);
        setOverviewError('Could not read the diagnostics overview. Retrying automatically.');
      } finally {
        inFlight = false;
        if (!signal.aborted) {
          setOverviewLoading(false);
          if (!document.hidden) {
            const delay = 10_000 * (failures || 1);
            timer = window.setTimeout(poll, delay);
          }
        }
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      void poll();
    };
    document.addEventListener('visibilitychange', visibility);
    void poll();
    return () => {
      controller.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    };
  }, [page, publishMaintenance]);

  useEffect(() => {
    if (page !== 'diagnostics' || !detailsOpen || overviewLoading) {
      setDetailsLoading(false);
      return;
    }
    const controller = new AbortController();
    const { signal } = controller;
    const failures: string[] = [];
    const read = async <T,>(
      fetchSnapshot: (signal: AbortSignal) => Promise<{ value?: T }>,
      publish: (value: T) => void,
    ) => {
      if (signal.aborted) return;
      try {
        const { value } = await fetchSnapshot(signal);
        if (!signal.aborted && value !== undefined) publish(value);
      } catch (reason) {
        if (signal.aborted) return;
        failures.push(reason instanceof Error ? reason.message : 'Diagnostics unavailable');
        setDetailsError(failures.join(' · '));
      }
    };
    const load = async () => {
      setDetailsLoading(true);
      setDetailsError(undefined);
      try {
        await read(fetchPlatformDiagnostics, setPlatformDiagnostics);
        await read(fetchInventoryDiagnostics, setInventoryDiagnostics);
        await read(fetchDriverInputDiagnostics, setDriverInputDiagnostics);
        await read(fetchDiagnosticEvents, setDiagnosticEvents);
      } finally {
        if (!signal.aborted) setDetailsLoading(false);
      }
    };
    void load();
    return () => controller.abort();
  }, [page, detailsRefresh, overviewLoading, detailsOpen]);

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
  }, [authorityRefresh]);

  useEffect(() => {
    if (page !== 'settings') return;
    const controller = new AbortController();
    const { signal } = controller;
    const load = async () => {
      try {
        const update = await fetchConfiguration(configurationEtag.current, signal);
        if (signal.aborted) return;
        if (!update.unchanged && update.value) setConfiguration(update.value);
        configurationEtag.current = update.etag;
        setConfigurationError(undefined);
      } catch (reason) {
        if (!signal.aborted) {
          setConfigurationError(
            reason instanceof Error ? reason.message : 'Configuration unavailable',
          );
        }
      }
    };
    void load();
    return () => controller.abort();
  }, [page, configurationRefresh]);

  useEffect(() => {
    if (page !== 'settings') return;
    const controller = new AbortController();
    const { signal } = controller;
    const load = async () => {
      try {
        const update = await fetchSystemTime(signal);
        if (signal.aborted) return;
        if (update.value) setSystemTime(update.value);
        setSettingsTimeError(undefined);
      } catch {
        if (signal.aborted) return;
        setSystemTime(undefined);
        setSettingsTimeError('Current station time could not be read.');
      }
    };
    void load();
    return () => controller.abort();
  }, [page, configurationRefresh]);

  useEffect(() => {
    if (page !== 'settings') {
      setTimeZoneCatalogRequest(0);
      setTimeZoneCatalogError(undefined);
      return;
    }
    if (timeZoneCatalogRequest === 0 || timeZoneCatalog !== undefined) return;
    const controller = new AbortController();
    const { signal } = controller;
    const load = async () => {
      try {
        const update = await fetchTimeZoneCatalog(signal);
        if (signal.aborted) return;
        if (update.value) setTimeZoneCatalog(update.value);
        setTimeZoneCatalogError(undefined);
      } catch (reason) {
        if (!signal.aborted) {
          setTimeZoneCatalogError(
            reason instanceof Error ? reason.message : 'Time-zone catalogue unavailable',
          );
        }
      }
    };
    void load();
    return () => controller.abort();
  }, [page, timeZoneCatalog, timeZoneCatalogRequest]);

  const historyChoices = useMemo(() => historyCatalog
    ? historyMetricChoices(historyCatalog, station?.metrics)
      .sort((left, right) => metricRank(left.id) - metricRank(right.id))
    : [], [historyCatalog, station]);
  const selectedTrend = selectedHistoryMetric(historyChoices, selectedMetricId);

  useEffect(() => {
    if (page !== 'status' || station?.state !== 'ready') return;
    let stopped = false;
    let timer = 0;
    let inFlight = false;
    let retryDelayMs = 5_000;
    const controller = new AbortController();
    const load = async () => {
      if (stopped || document.hidden || inFlight) return;
      inFlight = true;
      try {
        const update = await fetchHistory(undefined, undefined, historyCatalogEtag.current,
          controller.signal);
        if (stopped) return;
        if (!update.unchanged && update.value) setHistoryCatalog(update.value);
        historyCatalogEtag.current = update.etag;
        document.removeEventListener('visibilitychange', visibility);
      } catch {
        if (!stopped && !document.hidden) {
          timer = window.setTimeout(load, retryDelayMs);
          retryDelayMs = Math.min(60_000, retryDelayMs * 2);
        }
      } finally {
        inFlight = false;
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      void load();
    };
    document.addEventListener('visibilitychange', visibility);
    void load();
    return () => {
      stopped = true;
      controller.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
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
  const refreshMaintenanceDiagnostics = useCallback(async (signal: AbortSignal) => {
    const read = ++maintenanceRead.current.started;
    try {
      const update = await fetchMaintenanceDiagnostics(signal);
      if (!signal.aborted && update.value) publishMaintenance(read, update.value);
      return update.value;
    } catch {
      return undefined;
    }
  }, [publishMaintenance]);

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

    {station && <StatusSummary station={station} catalog={historyCatalog} />}

    {weather && <WeatherPanel weather={weather} refreshFailed={weatherReadFailed} />}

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
      timeZoneCatalogLoading={timeZoneCatalogRequest !== 0 && !timeZoneCatalog && !timeZoneCatalogError}
      onLoadTimeZones={() => {
        setTimeZoneCatalogError(undefined);
        setTimeZoneCatalogRequest((value) => value + 1);
      }}
      systemTime={systemTime}
      weatherProviders={weather?.providers}
      error={configurationError}
      timeError={settingsTimeError}
      onRetry={() => {
        setConfigurationError(undefined);
        setSettingsTimeError(undefined);
        setConfigurationRefresh((value) => value + 1);
      }}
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
        if (update.value) {
          setSystemTime(update.value);
          setSettingsTimeError(undefined);
        }
      }}
    /> : <DiagnosticsView
      platform={platformDiagnostics}
      assessment={overview?.assessment ?? undefined}
      mqtt={overview?.mqtt ?? undefined}
      light={overview?.light ?? undefined}
      network={overview?.network ?? undefined}
      weather={weather}
      events={diagnosticEvents}
      driverInputs={driverInputDiagnostics}
      inventory={inventoryDiagnostics}
      maintenance={maintenanceDiagnostics}
      devices={station?.devices}
      system={systemHealth}
      time={overview?.time ?? undefined}
      error={[overviewError, weatherReadFailed ? 'Weather status unavailable' : undefined]
        .filter(Boolean).join(' · ') || undefined}
      loading={overviewLoading}
      overviewReadAt={overviewReadAt}
      detailsOpen={detailsOpen}
      detailsLoading={detailsLoading}
      detailsError={detailsError}
      onDetailsChange={setDetailsOpen}
      onDetailsRefresh={() => setDetailsRefresh((value) => value + 1)}
      onInventoryRefresh={refreshInventoryDiagnostics}
      onMaintenanceRefresh={refreshMaintenanceDiagnostics}
    />}
  </main>;
}
