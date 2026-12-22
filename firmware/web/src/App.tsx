import { useCallback, useEffect, useLayoutEffect, useMemo, useRef, useState } from 'preact/hooks';

import {
  fetchConfiguration, fetchDiagnosticEvents, fetchDiagnosticsOverview, fetchDriverInputDiagnostics,
  fetchHistory, fetchInventoryDiagnostics, fetchMaintenanceDiagnostics, fetchNetworkDiagnostics,
  fetchPlatformDiagnostics, fetchStation, fetchSystemHealth,
  fetchSystemTime, fetchTimeZoneCatalog, fetchWeather,
} from './api';
import mark from '../../../brand/mark-reverse.svg?inline';
import logo from '../../../brand/horizontal-reverse.svg?inline';
import { DiagnosticsView } from './DiagnosticsView';
import { HistoryChartFrame } from './HistoryChart';
import { hasCurrentReading, historyMetricChoices } from './historyMetricChoices';
import { createOrderedPublication } from './orderedPublication';
import {
  attentionReasonLabel, conditionLevelLabel, metricLabel, systemHealthIssueLabel,
} from './presentation';
import { SettingsView, settingsSplitView } from './SettingsView';
import { startVisiblePoll } from './visiblePoll';
import { WeatherPanel } from './WeatherPanel';
import { useWeatherClock, type ReceivedWeather } from './weatherClock';
import { StatusSummary, useSummaryTrends } from './StatusSummary';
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
  const [connection, setConnection] = useState<'checking' | 'connected' | 'failed'>('checking');
  const stationReadFailed = connection === 'failed';
  const [configurationError, setConfigurationError] = useState<string>();
  const [settingsTimeError, setSettingsTimeError] = useState<string>();
  const [overviewError, setOverviewError] = useState<string>();
  const [overviewLoading, setOverviewLoading] = useState(true);
  const [overviewReadAt, setOverviewReadAt] = useState<Date>();
  const [detailsOpen, setDetailsOpen] = useState(false);
  const [detailsLoading, setDetailsLoading] = useState(false);
  const [detailsError, setDetailsError] = useState<string>();
  const [authorityRefresh, setAuthorityRefresh] = useState(0);
  const [configurationRefresh, setConfigurationRefresh] = useState(0);
  const [expert, setExpert] = useState(false);
  const [selectedMetricId, setSelectedMetricId] = useState<string>();
  const showsStation = page === 'status';
  const stationVisible = useRef(showsStation);
  const updateStationPolling = useRef<() => void>(undefined);
  stationVisible.current = showsStation;
  const stationEtag = useRef<string>(undefined);
  const historyCatalogEtag = useRef<string>(undefined);
  const historySeriesEtag = useRef<{ metric: string; tag?: string }>(undefined);
  const configurationEtag = useRef<string>(undefined);
  const systemHealthEtag = useRef<string>(undefined);
  const systemHealthPollDelay = useRef(30_000);
  const beginInventoryRead = useMemo(() => createOrderedPublication(setInventoryDiagnostics), []);
  const beginMaintenanceRead = useMemo(() => createOrderedPublication(setMaintenanceDiagnostics), []);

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
    let failures = 0;
    const poll = startVisiblePoll(async (signal) => {
      try {
        const update = await fetchStation(stationEtag.current, signal);
        if (signal.aborted) return;
        if (update.value) setStationSample({ value: update.value, receivedAt: new Date() });
        stationEtag.current = update.etag;
        failures = 0;
        setConnection('connected');
      } catch {
        if (signal.aborted) return;
        ++failures;
        setConnection('failed');
      }
      return Math.min(30_000, 1_000 * 2 ** Math.min(5, failures));
    }, {
      enabled: () => stationVisible.current,
      onVisible: () => { if (stationVisible.current) setConnection('checking'); },
    });
    updateStationPolling.current = poll.refresh;
    return () => {
      updateStationPolling.current = undefined;
      poll.stop();
    };
  }, []);

  useEffect(() => updateStationPolling.current?.(), [showsStation]);

  useEffect(() => startVisiblePoll(async (signal) => {
    try {
      const update = await fetchWeather(signal);
      if (signal.aborted) return;
      setWeatherReadFailed(false);
      if (update.value) setWeather({ value: update.value, receivedAt: performance.now() });
    } catch {
      if (signal.aborted) return;
      setWeatherReadFailed(true);
    }
    return 60_000;
  }).stop, [weatherRefresh]);

  useEffect(() => {
    if (page !== 'diagnostics') {
      setDetailsOpen(false);
      setOverviewLoading(true);
      setOverviewError(undefined);
      return;
    }
    let failures = 0;
    return startVisiblePoll(async (signal) => {
      const publishMaintenance = beginMaintenanceRead();
      try {
        const { value } = await fetchDiagnosticsOverview(signal);
        if (signal.aborted) return;
        if (value === undefined) throw new Error('Empty diagnostics overview');
        setOverview(value);
        setOverviewReadAt(new Date());
        publishMaintenance(value.maintenance ?? undefined);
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
        if (!signal.aborted) setOverviewLoading(false);
      }
      return 10_000 * (failures || 1);
    }).stop;
  }, [page, beginMaintenanceRead]);

  useEffect(() => {
    if (page !== 'diagnostics' || !detailsOpen || overviewLoading) {
      setDetailsLoading(false);
      return;
    }
    let failedCycles = 0;
    return startVisiblePoll(async (signal) => {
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
          setDetailsError(`${failures.join(' · ')}. Retrying automatically.`);
        }
      };
      setDetailsLoading(true);
      await read(fetchPlatformDiagnostics, setPlatformDiagnostics);
      await read(fetchInventoryDiagnostics, beginInventoryRead());
      await read(fetchDriverInputDiagnostics, setDriverInputDiagnostics);
      await read(fetchDiagnosticEvents, setDiagnosticEvents);
      if (signal.aborted) return;
      setDetailsLoading(false);
      if (!failures.length) setDetailsError(undefined);
      failedCycles = failures.length ? Math.min(failedCycles + 1, 2) : 0;
      return 10_000 * (1 + failedCycles);
    }, { abortWhenHidden: true }).stop;
  }, [page, overviewLoading, detailsOpen, beginInventoryRead]);

  useEffect(() => {
    let failures = 0;
    return startVisiblePoll(async (signal) => {
      try {
        const update = await fetchSystemHealth(systemHealthEtag.current, signal);
        if (signal.aborted) return;
        if (!update.unchanged && update.value) {
          setSystemHealth(update.value);
          // A physical recovery can reopen mutations on any visible page.
          const protectedAccess = update.value.subsystems.authentication.authority !== 'open';
          systemHealthPollDelay.current = update.value.status === 'starting' || protectedAccess ? 1_000 : 30_000;
        }
        systemHealthEtag.current = update.etag;
        failures = 0;
        return systemHealthPollDelay.current;
      } catch {
        if (signal.aborted) return;
        ++failures;
        return Math.min(30_000, 1_000 * 2 ** Math.min(5, failures));
      }
    }).stop;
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
  const currentHistoryReadings = station?.metrics?.filter(hasCurrentReading)
    .map((metric) => metric.id).join(',');

  useEffect(() => {
    if (page !== 'status' || station?.state !== 'ready') return;
    let retryDelayMs = 5_000;
    return startVisiblePoll(async (signal) => {
      try {
        const update = await fetchHistory(undefined, undefined, historyCatalogEtag.current, signal);
        if (signal.aborted) return;
        if (!update.unchanged && update.value) setHistoryCatalog(update.value);
        historyCatalogEtag.current = update.etag;
      } catch {
        if (signal.aborted) return;
        const delay = retryDelayMs;
        retryDelayMs = Math.min(60_000, retryDelayMs * 2);
        return delay;
      }
    }).stop;
  }, [page, station?.state, currentHistoryReadings]);

  useEffect(() => {
    setHistoryReadFailed(false);
    if (page !== 'status' || station?.state !== 'ready' || !selectedTrendId) {
      setHistoryLoading(false);
      return;
    }
    let firstLoad = true;
    let etag = historySeriesEtag.current?.metric === selectedTrendId ? historySeriesEtag.current.tag : undefined;
    return startVisiblePoll(async (signal) => {
      if (firstLoad) setHistoryLoading(true);
      try {
        const update = await fetchHistory(selectedTrendId, undefined, etag, signal);
        if (signal.aborted) return;
        setHistoryReadFailed(false);
        if (!update.unchanged && update.value) {
          setHistoryCatalog(update.value);
          setHistorySeries(update.value);
          historySeriesEtag.current = { metric: selectedTrendId, tag: update.etag };
        }
        etag = update.etag;
      } catch {
        if (signal.aborted) return;
        setHistoryReadFailed(true);
      } finally {
        if (!signal.aborted && firstLoad) {
          firstLoad = false;
          setHistoryLoading(false);
        }
      }
      return 300_000;
    }).stop;
  }, [page, selectedTrendId, station?.state, historyRetry]);

  const readyStation = station?.state === 'ready';
  const summaryTrends = useSummaryTrends(station, historyCatalog, showsStation && readyStation);
  const lastReceived = connection !== 'connected' && readyStation;
  const attention = station?.attention;
  const conditionAvailable = attention?.overall.available;
  const conditionLevel = conditionAvailable ? attention?.overall.level : null;
  const activeLevel = showsStation && readyStation && !lastReceived ? conditionLevel : null;
  const conditionReason = conditionAvailable && attention?.factor && attention.factor !== 'none'
    ? attentionReasonLabel(attention.factor) : undefined;
  const conditionTitle = lastReceived && conditionAvailable
    ? conditionReason ? `Last received · ${conditionReason}` : 'Last suggested action'
    : conditionReason;
  const conditionMessage = conditionAvailable ? attention?.action_text : lastReceived
    ? 'Room condition was unavailable in the last update.'
    : 'Room condition is unavailable for the participating factors.';
  const authorityOpen = systemHealth?.subsystems.authentication.authority === 'open';
  const reloadConfiguration = () => {
    configurationEtag.current = undefined;
    setConfigurationRefresh((value) => value + 1);
  };
  const [section, setSection] = useState<string>();
  const openPage = (destination: typeof page) => {
    setSection(undefined);
    if (destination === 'status' && !showsStation) setConnection('checking');
    setPage(destination);
    window.scrollTo(0, 0);
  };
  const openSection = (destination: 'diagnostics' | 'settings', id: string) => {
    setPage(destination);
    setSection(id);
  };
  useLayoutEffect(() => {
    if (!section) return;
    // The Wi-Fi form is inserted above Device password when configuration arrives.
    const clear = () => setSection(undefined);
    if (page === 'settings' && !configuration && !configurationError) {
      document.addEventListener('pointerdown', clear, true);
      document.addEventListener('focusin', clear, true);
      return () => {
        document.removeEventListener('pointerdown', clear, true);
        document.removeEventListener('focusin', clear, true);
      };
    }
    const target = document.getElementById(section);
    if (target?.parentElement instanceof HTMLDetailsElement && !target.parentElement.open) target.click();
    const anchor = settingsSplitView.matches ? target?.closest('.settings-layout') ?? target : target;
    anchor?.scrollIntoView({ block: 'start' });
    target?.focus({ preventScroll: true });
    clear();
  }, [section, configuration, configurationError, page]);
  const refreshInventoryDiagnostics = useCallback(async (signal?: AbortSignal) => {
    const publish = beginInventoryRead();
    try {
      const update = await fetchInventoryDiagnostics(signal);
      if (update.value && !signal?.aborted && publish(update.value)) return update.value;
    } catch {
      return undefined;
    }
  }, [beginInventoryRead]);
  const refreshMaintenanceDiagnostics = useCallback(async (signal: AbortSignal) => {
    const publish = beginMaintenanceRead();
    try {
      const update = await fetchMaintenanceDiagnostics(signal);
      if (update.value && !signal.aborted && publish(update.value)) return update.value;
    } catch {
      return undefined;
    }
  }, [beginMaintenanceRead]);

  return <>
    <div class="app-bar">
      <div class="app-width flex h-full items-center gap-2 sm:gap-14">
        <button type="button" class="-mx-2 flex h-full shrink-0 items-center px-2"
          aria-label="Enenra home" onClick={() => openPage('status')}>
          <picture>
            <source media="(min-width: 40rem)" srcSet={logo} />
            <img class="h-10 w-auto sm:h-12" src={mark} alt="Enenra" />
          </picture>
        </button>
        <nav aria-label="Primary">
          {(['status', 'diagnostics', 'settings'] as const).map((destination) =>
            <button key={destination} type="button" aria-current={page === destination ? 'page' : undefined}
              onClick={() => openPage(destination)}>
              {destination === 'status' ? 'Status' : destination === 'diagnostics' ? 'Diagnostics' : 'Settings'}
            </button>)}
        </nav>
      </div>
    </div>
    <main class="app-width pb-10 max-sm:pb-6">
    <header class={showsStation ? 'mt-4 mb-5 grid grid-cols-[1fr_auto] items-center gap-x-3 gap-y-1' : 'page-title'}>
      {showsStation ? <>
        <h1 class="text-sm font-normal text-base-content/70">
          {lastReceived ? 'Last received room condition' : 'Room condition'}
        </h1>
        <div role="status" class={stationReadFailed
          ? 'd-badge d-badge-soft d-badge-warning gap-2'
          : connection === 'connected' ? 'd-badge d-badge-soft d-badge-success gap-2' : 'd-badge d-badge-soft gap-2'}>
          {stationReadFailed ? 'Retrying connection' : connection === 'connected' ? 'Connected' : station ? 'Updating' : 'Connecting'}
        </div>
        {readyStation && <p data-condition={activeLevel} class={`col-span-full text-[clamp(2rem,7vw,4rem)] font-semibold leading-tight tracking-tight ${
          lastReceived ? 'text-base-content/70' : ''}`}>
          {conditionLevelLabel(conditionLevel, 'Unavailable')}
        </p>}
      </> : page === 'diagnostics' ? <>
        <h1>Diagnostics</h1>
        {overviewReadAt && <small>Updated <time dateTime={overviewReadAt.toISOString()}>
          {overviewReadAt.toLocaleTimeString()}</time></small>}
      </> : <>
        <h1>Settings</h1>
        <button type="button" role="switch" aria-checked={expert} class="expert-switch"
          onClick={() => setExpert(!expert)}>Expert<span aria-hidden="true" /></button>
      </>}
    </header>

    {authorityOpen && <section class="d-alert d-alert-soft d-alert-warning d-alert-vertical sm:d-alert-horizontal mb-5" role="alert">
      <div>
        <strong>Device changes are not password-protected</strong>
        <p>Set a device password before leaving Enenra on a shared local network.</p>
      </div>
      <button class="d-btn d-btn-soft min-h-11 max-sm:w-full" type="button"
        onClick={() => openSection('settings', 'owner-password')}>Set password</button>
    </section>}

    {page === 'status' ? <>
    {wifiSetupNeeded && <section class="d-alert d-alert-soft d-alert-info d-alert-vertical sm:d-alert-horizontal mb-5">
      <div><strong>Set up Wi-Fi</strong><p>Connect Enenra to the Wi-Fi network you want it to join.</p></div>
      <button class="d-btn d-btn-soft min-h-11 max-sm:w-full" type="button"
        onClick={() => openSection('settings', 'network-credentials-title')}>Open Wi-Fi settings</button>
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

    {readyStation && (!conditionAvailable || conditionReason || attention?.action !== 'none') &&
    <section data-condition={activeLevel} class={`d-alert d-alert-soft mt-3 mb-4 block py-2 ${lastReceived || activeLevel ? '' : 'd-alert-warning'}`}>
      {conditionTitle && <strong class="block text-[0.9375rem] leading-[1.35]">{conditionTitle}</strong>}
      {conditionMessage && <p class={`text-[0.8125rem] ${conditionTitle ? 'mt-0.5' : ''}`}>{conditionMessage}</p>}
    </section>}

    {readyStation && <StatusSummary station={station} catalog={historyCatalog} summary={summaryTrends} lastReceived={lastReceived}
      onOpenSensorDiagnostics={() => openSection('diagnostics', 'sensor-acquisition')} />}

    {weather && <WeatherPanel weather={weather} refreshFailed={weatherReadFailed} />}

    {readyStation && historyCatalog && <section class="mt-4" aria-labelledby="status-history-title">
      <div class="mb-3">
        <div class="flex flex-wrap items-baseline justify-between gap-x-3">
          <h2 id="status-history-title">Last 24 hours</h2>
          {historyChoices.length > 0 && <p class="text-xs text-base-content/70">5-minute means</p>}
        </div>
        {historyChoices.length > 0 && <p class="text-xs text-base-content/70">Select a point for details</p>}
      </div>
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
      onAuthorityChanged={() => setAuthorityRefresh((value) => value + 1)}
      onConfigurationChanged={reloadConfiguration}
      onNetworkConfigurationChanged={(change) => {
        reloadConfiguration();
        if (change === 'credentials') setWifiSetupNeeded(false);
      }}
      onWeatherConfigurationChanged={() => {
        configurationEtag.current = undefined;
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
      devices={overview?.devices ?? undefined}
      system={systemHealth}
      time={overview?.time ?? undefined}
      error={[overviewError, weatherReadFailed ? 'Weather status unavailable' : undefined]
        .filter(Boolean).join(' · ') || undefined}
      loading={overviewLoading}
      detailsOpen={detailsOpen}
      detailsLoading={detailsLoading}
      detailsError={detailsError}
      onDetailsChange={setDetailsOpen}
      onInventoryRefresh={refreshInventoryDiagnostics}
      onMaintenanceRefresh={refreshMaintenanceDiagnostics}
    />}
    </main>
  </>;
}
