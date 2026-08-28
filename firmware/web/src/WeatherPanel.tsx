import type { WeatherResponse } from './types';
import { weatherFreshnessLabel, weatherStateLabel } from './presentation';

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

  return <section class={`weather-panel ${stale ? 'stale' : ''}`} aria-label="Outdoor weather">
    <div class="panel-heading weather-heading">
      <div>
        <p class="eyebrow">Outdoor · {weather.location.label}</p>
        <h2>{currentVisible ? condition(current.weather_code) : weatherStateLabel(weather.state)}</h2>
      </div>
      <span class={`weather-freshness ${current.freshness}`}>
        {stale ? 'Stale data' : weatherFreshnessLabel(current.freshness)}
      </span>
    </div>

    {currentVisible ? <div class="weather-current">
      <div class="weather-temperature">{temperature(current.air_temperature_c)}</div>
      <dl>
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
    </div> : <p class="weather-unavailable">
      {weather.state === 'waiting_for_dependencies'
        ? 'Waiting for network and synchronized system time.'
        : 'No current weather data is available.'}
    </p>}

    {forecast.hourly.length !== 0 && <div class="hourly-forecast" aria-label="6-hour forecast">
      {forecast.hourly.map((hour) => <div class="forecast-hour" key={hour.utc_unix_seconds}>
        <time dateTime={new Date(hour.utc_unix_seconds * 1_000).toISOString()}>
          {localHour(hour.utc_unix_seconds, weather.location.time_zone)}
        </time>
        <strong>{temperature(hour.air_temperature_c)}</strong>
        <span>{condition(hour.weather_code)}</span>
        <small>{hour.precipitation_probability_percent}% rain</small>
      </div>)}
    </div>}

    <div class="weather-attribution">
      Updated {weather.acquisition.age_ms === null ? 'never' : `${Math.round(weather.acquisition.age_ms / 60_000)} min ago`}
      {' · '}<a href={weather.provider.attribution_url} target="_blank" rel="noreferrer">
        Weather data by {weather.provider.name}
      </a>
    </div>
  </section>;
}
