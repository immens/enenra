import type { WeatherCondition, WeatherCurrentField, WeatherProbabilityField, WeatherResponse } from './types';
import { weatherFreshnessLabel, weatherIconName, weatherStateLabel } from './presentation';
import { Icon } from './Icon';
import { freshnessBadgeClass } from './ui';

interface WeatherPanelProps {
  weather: WeatherResponse;
  refreshFailed: boolean;
}

const conditionLabels: Record<WeatherCondition, string> = {
  unknown: 'Condition not recognized',
  clear: 'Clear',
  partly_cloudy: 'Partly cloudy',
  cloudy: 'Cloudy',
  overcast: 'Overcast',
  fog: 'Fog',
  drizzle: 'Drizzle',
  rain: 'Rain',
  showers: 'Showers',
  snow: 'Snow',
  snow_showers: 'Snow showers',
  sleet: 'Sleet',
  freezing_rain: 'Freezing rain or drizzle',
  hail: 'Hail',
  thunderstorm: 'Thunderstorm',
  haze: 'Haze',
  dust: 'Dust',
  sandstorm: 'Sandstorm',
  smoke: 'Smoke',
  smog: 'Smog',
};

const condition = (value: WeatherCondition | null) =>
  value === null ? 'Conditions unavailable' : (conditionLabels[value] ?? conditionLabels.unknown);

const rounded = (value: number | null, unit: string) =>
  value === null ? 'Unavailable' : `${Math.round(value)}${unit}`;

const amount = (value: number | null) => value === null ? 'Unavailable' : `${value.toFixed(1)} mm`;

const windDirection = (value: number | null) => {
  if (value === null) return 'Unavailable';
  const points = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];
  const degrees = Math.round(value) % 360;
  return `${points[Math.round(degrees / 45) % points.length]} · ${degrees}°`;
};

const visibility = (value: number | null) => {
  if (value === null) return 'Unavailable';
  return value >= 1_000 ? `${(value / 1_000).toFixed(value >= 10_000 ? 0 : 1)} km` : `${Math.round(value)} m`;
};

const localHour = (utcUnixSeconds: number, timeZone: string) => {
  const instant = new Date(utcUnixSeconds * 1_000);
  try {
    return new Intl.DateTimeFormat(undefined, {
      hour: '2-digit', minute: '2-digit', hourCycle: 'h23', timeZone,
    }).format(instant);
  } catch {
    return instant.toISOString().slice(11, 16);
  }
};

const probabilityLabels: Record<WeatherProbabilityField, string> = {
  any_probability_percent: 'Precipitation chance',
  rain_probability_percent: 'Rain chance',
  snow_probability_percent: 'Snow chance',
};
const probabilityFields = Object.keys(probabilityLabels) as WeatherProbabilityField[];

export function WeatherPanel({ weather, refreshFailed }: WeatherPanelProps) {
  const { current, forecast, provider, state } = weather;
  if (state === 'disabled' || state === 'unconfigured' || provider === null) return null;

  const localTime = (utc: number) => localHour(utc, weather.location.time_zone);
  const periodLabel = (period: NonNullable<typeof current.period>) =>
    `${localTime(period.start_utc_seconds)}–${localTime(period.end_utc_seconds)}`;
  const currentVisible = current.utc_unix_seconds !== null;
  const stale = current.freshness === 'stale' || forecast.freshness === 'stale';
  const rows: Array<[WeatherCurrentField, string, string]> = [
    ['apparent_temperature_c', 'Feels like', rounded(current.apparent_temperature_c, '°')],
    ['relative_humidity_percent', 'Humidity', rounded(current.relative_humidity_percent, '%')],
    ['dew_point_c', 'Dew point', rounded(current.dew_point_c, '°')],
    ['wind_speed_kmh', 'Wind speed', rounded(current.wind_speed_kmh, ' km/h')],
    ['wind_direction_degrees', 'Wind from', windDirection(current.wind_direction_degrees)],
    ['wind_gusts_kmh', 'Gusts', rounded(current.wind_gusts_kmh, ' km/h')],
    ['visibility_m', 'Visibility', visibility(current.visibility_m)],
    ['precipitation_mm', 'Precipitation', amount(current.precipitation_mm)],
  ];
  const probabilities = probabilityFields.filter((field) => provider.forecast_fields.includes(field));
  const showForecastAmount = provider.forecast_fields.includes('precipitation_mm');
  const hasInteriorGap = forecast.records.some((record, index) =>
    index > 0 && record.resolution_seconds !== null &&
      record.utc_unix_seconds - forecast.records[index - 1].utc_unix_seconds > record.resolution_seconds,
  );

  return <section class={stale
    ? 'd-card d-card-border my-4 overflow-hidden border-t-warning bg-base-200 p-5'
    : 'd-card d-card-border my-4 overflow-hidden bg-base-200 p-5'} aria-label="Outdoor weather">
    {refreshFailed && <p role="status">Weather refresh unavailable.</p>}
    <div class="flex items-start justify-between gap-3">
      <div class="min-w-0">
        <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60 break-words">Outdoor · {weather.location.label}</p>
        <h2 class="flex items-center gap-2">
          {currentVisible && <Icon name={weatherIconName(current.condition)} class="size-10" />}
          {currentVisible ? condition(current.condition) : current.freshness === 'expired'
            ? weatherFreshnessLabel('expired') : weatherStateLabel(state)}
        </h2>
        {current.utc_unix_seconds !== null && <small class="text-base-content/60">
          {current.origin === 'model' ? 'Model time' : 'Valid at'} {localTime(current.utc_unix_seconds)}
        </small>}
      </div>
      {currentVisible && <span class={freshnessBadgeClass(current.freshness)}>
        {weatherFreshnessLabel(current.freshness)}
      </span>}
    </div>

    {currentVisible ? <div class="mt-5 grid grid-cols-1 items-start gap-5 sm:grid-cols-[auto_minmax(0,1fr)] sm:items-center">
      {current.air_temperature_c !== null &&
        <div class="text-7xl leading-none tracking-tighter tabular-nums">{rounded(current.air_temperature_c, '°')}</div>}
      <dl class="grid w-full max-w-2xl grid-cols-1 gap-x-8 gap-y-2 sm:grid-cols-2">
        {rows.filter(([field]) => provider.current_fields.includes(field)).map(([field, label, value]) =>
          <div key={field}><dt>{label}</dt><dd>{value}
            {current.period && value !== 'Unavailable' && (field === 'precipitation_mm' || field === 'wind_gusts_kmh') &&
              <small class="ml-1 text-base-content/60">{periodLabel(current.period)}</small>}
          </dd></div>)}
      </dl>
    </div> : <p class="mt-3 text-base-content/60">
      {state === 'waiting_for_dependencies'
        ? 'Waiting for network and synchronized system time.'
        : 'No current weather data is available.'}
    </p>}

    {forecast.records.length > 0 && <div class="mt-5">
      <div class="mb-2 flex items-center justify-between gap-3">
        <h3>Forecast</h3>
        <span class={freshnessBadgeClass(forecast.freshness)}>{weatherFreshnessLabel(forecast.freshness)}</span>
      </div>
      {hasInteriorGap && <p class="mb-2 text-xs text-base-content/60">Some forecast periods are unavailable.</p>}
      {forecast.records.length > 2 && <p class="mb-2 text-xs text-base-content/70 sm:hidden">Scroll for later hours</p>}
      <div class="grid auto-cols-[minmax(126px,1fr)] grid-flow-col gap-2 overflow-x-auto pb-2"
        tabIndex={0} role="region" aria-label="Forecast periods">
        {forecast.records.map((record) => <div class="d-card d-card-border grid gap-1 bg-base-300 p-3" key={record.utc_unix_seconds}>
          <time dateTime={new Date(record.utc_unix_seconds * 1_000).toISOString()}>{localTime(record.utc_unix_seconds)}</time>
          <strong>{rounded(record.air_temperature_c, '°')}</strong>
          <span class="flex items-start gap-1">
            <Icon name={weatherIconName(record.condition)} class="size-6" />
            <span>{condition(record.condition)}</span>
          </span>
          {record.period && <small class="text-base-content/60">{periodLabel(record.period)}</small>}
          {probabilities.map((field) => <small key={field}>{probabilityLabels[field]}: {rounded(record[field], '%')}</small>)}
          {showForecastAmount && <small>Amount: {amount(record.precipitation_mm)}</small>}
        </div>)}
      </div>
    </div>}
    {forecast.records.length === 0 && weather.acquisition.age_ms !== null &&
      <p class="mt-3 text-base-content/60">No future forecast periods are available.</p>}

    <footer class="mt-3 text-xs text-base-content/60">
      <p><a class="underline" href={provider.attribution_url} target="_blank" rel="noreferrer">Weather data by {provider.name}</a>
        {' · '}Updated {weather.acquisition.age_ms === null ? 'never' : `${Math.round(weather.acquisition.age_ms / 60_000)} min ago`}
      </p>
    </footer>
  </section>;
}
