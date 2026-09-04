import type { WeatherResponse } from './types';
import { weatherFreshnessLabel, weatherStateLabel } from './presentation';
import { freshnessBadgeClass } from './ui';

interface WeatherPanelProps {
  weather: WeatherResponse;
}

const condition = (code: number | null) => {
  if (code === null) return 'Weather unavailable';
  if (code === 0) return 'Clear';
  if (code <= 3) return 'Cloudy';
  if (code === 45 || code === 48) return 'Fog';
  if (code <= 57) return 'Drizzle';
  if (code <= 67) return 'Rain';
  if (code <= 77) return 'Snow';
  if (code <= 82) return 'Rain showers';
  if (code <= 86) return 'Snow showers';
  return 'Thunderstorm';
};

const temperature = (value: number | null) => value === null ? '—' : `${Math.round(value)}°`;

const windDirection = (value: number | null) => {
  if (value === null) return '—';
  const points = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];
  const normalized = ((value % 360) + 360) % 360;
  return `${points[Math.round(normalized / 45) % points.length]} · ${Math.round(normalized)}°`;
};

const visibility = (value: number | null) => {
  if (value === null) return '—';
  return value >= 1_000 ? `${(value / 1_000).toFixed(value >= 10_000 ? 0 : 1)} km` : `${Math.round(value)} m`;
};

const localHour = (utcUnixSeconds: number, timeZone: string) => {
  try {
    return new Intl.DateTimeFormat(undefined, {
      hour: '2-digit', minute: '2-digit', hour12: false, timeZone,
    }).format(new Date(utcUnixSeconds * 1_000));
  } catch {
    return new Date(utcUnixSeconds * 1_000).toISOString().slice(11, 16);
  }
};

export function WeatherPanel({ weather }: WeatherPanelProps) {
  if (weather.state === 'disabled' || weather.state === 'unconfigured') return null;
  const current = weather.current;
  const forecast = weather.forecast;
  const currentVisible = current.air_temperature_c !== null;
  const stale = current.freshness === 'stale' || forecast.freshness === 'stale';

  return <section class={stale
    ? 'd-card d-card-border mb-4 overflow-hidden border-t-warning bg-base-200 p-5'
    : 'd-card d-card-border mb-4 overflow-hidden bg-base-200 p-5'} aria-label="Outdoor weather">
    <div class="flex items-center justify-between gap-5">
      <div>
        <p class="text-xs font-bold uppercase tracking-[.13em] text-base-content/60">Outdoor · {weather.location.label}</p>
        <h2>{currentVisible ? condition(current.weather_code) : weatherStateLabel(weather.state)}</h2>
      </div>
      <span class={freshnessBadgeClass(current.freshness)}>
        {stale ? 'Stale data' : weatherFreshnessLabel(current.freshness)}
      </span>
    </div>

    {currentVisible ? <div class="mt-5 grid grid-cols-1 items-start gap-7 sm:grid-cols-[auto_minmax(0,1fr)] sm:items-center">
      <div class="text-7xl leading-none tracking-tighter tabular-nums">{temperature(current.air_temperature_c)}</div>
      <dl class="grid w-full max-w-2xl grid-cols-1 gap-x-8 sm:grid-cols-2">
        <div><dt>Feels like</dt><dd>{temperature(current.apparent_temperature_c)}</dd></div>
        <div><dt>Humidity</dt><dd>{Math.round(current.relative_humidity_percent ?? 0)}%</dd></div>
        <div><dt>Dew point</dt><dd>{temperature(current.dew_point_c)}</dd></div>
        <div>
          <dt>Wind</dt>
          <dd>{Math.round(current.wind_speed_kmh ?? 0)} km/h · {windDirection(current.wind_direction_degrees)}</dd>
        </div>
        <div><dt>Gusts</dt><dd>{Math.round(current.wind_gusts_kmh ?? 0)} km/h</dd></div>
        <div><dt>Visibility</dt><dd>{visibility(current.visibility_m)}</dd></div>
        <div><dt>Rain</dt><dd>{(current.precipitation_mm ?? 0).toFixed(1)} mm</dd></div>
      </dl>
    </div> : <p class="mt-5 text-base-content/60">
      {weather.state === 'waiting_for_dependencies'
        ? 'Waiting for network and synchronized system time.'
        : 'No current weather data is available.'}
    </p>}

    {forecast.hourly.length !== 0 && <div class="mt-5 grid auto-cols-[minmax(88px,1fr)] grid-flow-col gap-2 overflow-x-auto pb-2" aria-label="6-hour forecast">
      {forecast.hourly.map((hour) => <div class="d-card d-card-border grid gap-1 bg-base-300 p-3" key={hour.utc_unix_seconds}>
        <time dateTime={new Date(hour.utc_unix_seconds * 1_000).toISOString()}>
          {localHour(hour.utc_unix_seconds, weather.location.time_zone)}
        </time>
        <strong>{temperature(hour.air_temperature_c)}</strong>
        <span>{condition(hour.weather_code)}</span>
        <small>{hour.precipitation_probability_percent}% rain</small>
      </div>)}
    </div>}

    <div class="mt-3 text-xs text-base-content/60">
      Updated {weather.acquisition.age_ms === null ? 'never' : `${Math.round(weather.acquisition.age_ms / 60_000)} min ago`}
      {' · '}<a href={weather.provider.attribution_url} target="_blank" rel="noreferrer">
        Weather data by {weather.provider.name}
      </a>
    </div>
  </section>;
}
