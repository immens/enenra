import { useCallback, useEffect, useMemo, useRef, useState } from 'preact/hooks';

import {
  fetchConfiguration, fetchDiagnosticEvents, fetchDiagnosticsOverview, fetchDriverInputDiagnostics,
  fetchHistory, fetchInventoryDiagnostics, fetchMaintenanceDiagnostics, fetchNetworkDiagnostics,
  fetchPlatformDiagnostics, fetchStation, fetchSystemHealth,
  fetchSystemTime, fetchTimeZoneCatalog, fetchWeather,
} from './api';
import { DiagnosticsView } from './DiagnosticsView';
import { HistoryChartFrame } from './HistoryChart';
import { historyMetricChoices } from './historyMetricChoices';
import { Icon } from './Icon';
import {
  attentionFactorLabel, conditionLevelLabel, metricLabel, systemHealthIssueLabel,
} from './presentation';
import { SettingsView } from './SettingsView';
import { WeatherPanel } from './WeatherPanel';
import { useWeatherClock, type ReceivedWeather } from './weatherClock';
import { StatusSummary } from './StatusSummary';
import type {
  ConditionLevel, ConfigurationResponse, DiagnosticEventsResponse, DiagnosticsOverviewResponse,
  DriverInputDiagnosticsResponse, HistoryResponse, InventoryDiagnosticsResponse,
  MaintenanceDiagnosticsResponse, PlatformDiagnosticsResponse, StationResponse,
  SystemHealthResponse, SystemTimeResponse, TimeZoneCatalogResponse,
} from './types';

const conditionHeadingClasses: Record<ConditionLevel, string> = {
  good: 'text-success',
  fair: 'text-warning',
  poor: 'text-error',
  very_poor: 'text-error',
};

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
  const [stationSample, setStationSample] = useState<{ value: StationResponse; receivedAt: Date }>();
  const station = stationSample?.value;
  const [historyCatalog, setHistoryCatalog] = useState<HistoryResponse>();
  const [historySeries, setHistorySeries] = useState<HistoryResponse>();
  const [historyLoading, setHistoryLoading] = useState(false);
  const [historyReadFailed, setHistoryReadFailed] = useState(false);
  const [historyRetry, setHistoryRetry] = useState(0);
  const [weatherSample, setWeather] = useState<ReceivedWeather>();
  const [weatherReadFailed, setWeatherReadFailed] = useState(false);
  const weather = useWeatherClock(weatherSample);
  const [weatherRefresh, setWeatherRefresh] = useState(0);
  const [configuration, setConfiguration] = useState<ConfigurationResponse>();
  const [wifiSetupNeeded, setWifiSetupNeeded] = useState<boolean>();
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
  const [stationReadFailed, setStationReadFailed] = useState(false);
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
  const showsStation = page !== 'settings';
  const stationVisible = useRef(showsStation);
  const updateStationPolling = useRef<() => void>();
  stationVisible.current = showsStation;
  const stationEtag = useRef<string>();
  const historyCatalogEtag = useRef<string>();
  const historySeriesEtag = useRef<{ metric: string; tag?: string }>();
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
    const controller = new AbortController();
    void fetchNetworkDiagnostics(controller.signal).then(({ value }) => {
      if (!controller.signal.aborted && value) {
        setWifiSetupNeeded((known) => known ?? (value.captive.active && !value.station.configured));
      }
    }).catch(() => {
      // Settings remains reachable if the optional setup hint is unavailable.
    });
    return () => controller.abort();
  }, []);

  useEffect(() => {
    let stopped = false;
    let timer = 0;
    let failures = 0;
    let inFlight = false;
    const lifetime = new AbortController();
    const poll = async () => {
      if (stopped || document.hidden || !stationVisible.current || inFlight) return;
      inFlight = true;
      try {
        const update = await fetchStation(stationEtag.current, lifetime.signal);
        if (stopped) return;
        if (update.value) setStationSample({ value: update.value, receivedAt: new Date() });
        stationEtag.current = update.etag;
        failures = 0;
        setStationReadFailed(false);
      } catch {
        if (!stopped) {
          ++failures;
          setStationReadFailed(true);
        }
      } finally {
        inFlight = false;
        if (!stopped && !document.hidden && stationVisible.current) {
          const delay = failures === 0 ? 1_000 : Math.min(30_000, 1_000 * 2 ** Math.min(5, failures));
          timer = window.setTimeout(poll, delay);
        }
      }
    };
    const visibility = () => {
      window.clearTimeout(timer);
      void poll();
    };
    updateStationPolling.current = visibility;
    document.addEventListener('visibilitychange', visibility);
    void poll();
    return () => {
      stopped = true;
      updateStationPolling.current = undefined;
      lifetime.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    };
  }, []);

  useEffect(() => updateStationPolling.current?.(), [showsStation]);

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
  const selectedTrendId = historyChoices.find((choice) => choice.id === selectedMetricId)?.id;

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
    if (!selectedTrendId) setSelectedMetricId(undefined);
  }, [selectedTrendId]);

  useEffect(() => {
    setHistoryReadFailed(false);
    if (page !== 'status' || station?.state !== 'ready' || !selectedTrendId) {
      setHistoryLoading(false);
      return;
    }
    let stopped = false;
    let timer = 0;
    let inFlight = false;
    let firstLoad = true;
    let etag = historySeriesEtag.current?.metric === selectedTrendId ? historySeriesEtag.current.tag : undefined;
    const controller = new AbortController();
    const poll = async () => {
      if (stopped || document.hidden || inFlight) return;
      inFlight = true;
      if (firstLoad) setHistoryLoading(true);
      try {
        const update = await fetchHistory(selectedTrendId, undefined, etag, controller.signal);
        if (stopped) return;
        setHistoryReadFailed(false);
        if (!update.unchanged && update.value) {
          setHistoryCatalog(update.value);
          setHistorySeries(update.value);
          historySeriesEtag.current = { metric: selectedTrendId, tag: update.etag };
        }
        etag = update.etag;
      } catch {
        if (!stopped) setHistoryReadFailed(true);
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
  }, [page, selectedTrendId, station?.state, historyRetry]);
  const readyStation = station?.state === 'ready';
  const lastReceived = stationReadFailed && readyStation;
  const attention = station?.attention;
  const conditionAvailable = attention?.overall.available;
  const conditionLevel = conditionAvailable ? attention?.overall.level : null;
  const conditionHeadingClass = lastReceived ? 'text-base-content/70'
    : conditionLevel ? conditionHeadingClasses[conditionLevel] : '';
  const authorityOpen = systemHealth?.subsystems.authentication.authority === 'open';
  const reloadConfiguration = () => {
    configurationEtag.current = undefined;
    setConfigurationRefresh((value) => value + 1);
  };
  const openPage = (destination: typeof page) => {
    setPage(destination);
    window.scrollTo(0, 0);
  };
  const openSection = (destination: 'diagnostics' | 'settings', id: string) => {
    setPage(destination);
    window.requestAnimationFrame(() => {
      window.requestAnimationFrame(() => {
        const target = document.getElementById(id);
        target?.scrollIntoView({ block: 'start' });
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

  return <main class="mx-auto w-full max-w-[1152px] px-4 pb-10 max-sm:px-2.5 max-sm:pb-6">
    <div class="sticky top-0 z-10 flex h-16 items-center bg-base-300">
      <nav class="d-tabs d-tabs-box grid w-full max-w-xs grid-cols-3 [&>button]:min-h-11 [&>button]:px-2" aria-label="Primary">
        <button class="d-tab" type="button" aria-current={page === 'status' ? 'page' : undefined} onClick={() => openPage('status')}>Status</button>
        <button class="d-tab" type="button" aria-current={page === 'diagnostics' ? 'page' : undefined} onClick={() => openPage('diagnostics')}>Diagnostics</button>
        <button class="d-tab" type="button" aria-current={page === 'settings' ? 'page' : undefined} onClick={() => openPage('settings')}>Settings</button>
      </nav>
    </div>
    <header class="mt-4 mb-5 flex flex-wrap items-start justify-between gap-x-5 gap-y-3">
      <div>
        <h1 class={`text-[clamp(2rem,7vw,4rem)] font-semibold leading-tight tracking-tight ${
          page === 'status' && readyStation ? conditionHeadingClass : ''}`}>
          {page === 'status' ? (readyStation
            ? conditionLevelLabel(conditionLevel, 'Unavailable')
            : 'Room condition') : page === 'diagnostics' ? 'Diagnostics' : 'Settings'}
        </h1>
        {page === 'status' && readyStation && <p class="mt-1 text-sm text-base-content/70">
          {lastReceived ? 'Last received room condition' : 'Room condition'}
        </p>}
      </div>
      {showsStation && <div role="status" class={stationReadFailed
        ? 'd-badge d-badge-soft d-badge-warning gap-2'
        : station ? 'd-badge d-badge-soft d-badge-success gap-2' : 'd-badge d-badge-soft gap-2'}>
        {stationReadFailed ? 'Retrying connection' : station ? 'Connected' : 'Connecting'}
      </div>}
    </header>


    {authorityOpen && <section class="d-alert d-alert-soft d-alert-warning mb-5" role="alert">
      <div>
        <strong>Device changes are not password-protected</strong>
        <p>Set a device password before leaving Enenra on a shared local network.</p>
      </div>
      <button class="d-btn d-btn-soft" type="button" onClick={() => openSection('settings', 'owner-password')}>Set password</button>
    </section>}

    {page === 'status' ? <>
    {wifiSetupNeeded && <section class="d-alert d-alert-soft d-alert-info mb-5">
      <div><strong>Set up Wi-Fi</strong><p>Connect Enenra to the Wi-Fi network you want it to join.</p></div>
      <button class="d-btn d-btn-soft" type="button"
        onClick={() => openSection('settings', 'settings-connectivity')}>Open Wi-Fi settings</button>
    </section>}
    {stationReadFailed && <section class="d-alert d-alert-soft d-alert-warning mb-5">
      <div>
        <strong>Station updates unavailable</strong>
        <p>{lastReceived && stationSample ? <>
          Showing the last snapshot received at{' '}
          <time dateTime={stationSample.receivedAt.toISOString()}>
            {stationSample.receivedAt.toLocaleString(undefined, { dateStyle: 'short', timeStyle: 'medium' })}
          </time>.
        </> : 'Waiting for the first complete station update.'} Retrying automatically.</p>
      </div>
    </section>}
    {!readyStation && !stationReadFailed &&
      <p class="my-5 text-base-content/70">Waiting for the first complete station update.</p>}
    {systemHealth && systemHealth.status !== 'healthy' &&
    <section class={systemHealth.status === 'failed'
      ? 'd-alert d-alert-soft d-alert-error my-5'
      : systemHealth.status === 'degraded'
        ? 'd-alert d-alert-soft d-alert-warning my-5'
        : 'd-alert d-alert-soft d-alert-info my-5'} role="alert">
      <div><p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">System health</p><strong>{systemHealthIssueLabel(systemHealth.issue)}</strong></div>
      <span>{systemIssueText(systemHealth)}</span>
    </section>}

    {readyStation && (!conditionAvailable || attention?.action !== 'none') &&
    <section class={lastReceived ? 'd-alert d-alert-soft my-6' : 'd-alert d-alert-soft d-alert-warning my-6'}>
      <div>
        {lastReceived && conditionAvailable && <strong>Last suggested action</strong>}
        <p>{conditionAvailable ? attention?.action_text : lastReceived
          ? 'Room condition was unavailable in the last update.'
          : 'Room condition is unavailable for the participating factors.'}</p>
      </div>
      <small>{attentionFactorLabel(attention?.factor)}</small>
    </section>}

    {readyStation && <StatusSummary station={station} catalog={historyCatalog} lastReceived={lastReceived}
      onOpenSensorDiagnostics={() => openSection('diagnostics', 'sensor-acquisition')} />}

    {weather && <WeatherPanel weather={weather} refreshFailed={weatherReadFailed} />}

    {readyStation && historyCatalog && <section class="mt-4" aria-labelledby="status-history-title">
      <h2 id="status-history-title" class="mb-3">Last 24 hours</h2>
      {historyChoices.length ? <div class="d-card d-card-border min-w-0 divide-y divide-base-300 bg-base-200">
        {historyChoices.map((choice) => {
          const open = choice.id === selectedTrendId;
          return <details key={choice.id} class="min-w-0 px-4 sm:px-5" open={open}>
            <summary class="cursor-pointer rounded-sm py-3 font-medium" onClick={(event) => {
              event.preventDefault();
              setHistoryReadFailed(false);
              setHistoryLoading(!open);
              setSelectedMetricId(open ? undefined : choice.id);
            }}>{metricLabel(choice.id)}</summary>
            {open && <div class="grid min-w-0 gap-3 pb-4">
              {!lastReceived && !choice.hasCurrentReading &&
                <p class="text-sm text-base-content/60">No current reading; showing retained history.</p>}
              <HistoryChartFrame history={historySeries} loading={historyLoading}
                selectedMetricId={choice.id} unit={choice.unit} readFailed={historyReadFailed}
                onRetry={() => setHistoryRetry((value) => value + 1)} />
            </div>}
          </details>;
        })}
      </div> : <p class="text-sm text-base-content/60">No measurements in the current history window yet.</p>}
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
      onConfigurationChanged={reloadConfiguration}
      onNetworkConfigurationChanged={(change) => {
        reloadConfiguration();
        if (change === 'credentials') setWifiSetupNeeded(false);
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
