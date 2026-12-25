import type { JSX } from 'preact';
import { useEffect, useState } from 'preact/hooks';
import type { WeatherCondition, WeatherCurrentField, WeatherProbabilityField, WeatherResponse } from './types';
import { weatherIconName, weatherStateLabel } from './presentation';
import { Icon } from './Icon';
import { useInlineDetails } from './ui';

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

const compass = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];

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
  any_probability_percent: 'Precipitation',
  rain_probability_percent: 'Rain',
  snow_probability_percent: 'Snow',
};
const probabilityFields = Object.keys(probabilityLabels) as WeatherProbabilityField[];

type WeatherTarget = 'current' | number;

function useWeatherPreview() {
  const [tip, setTip] = useState<{ target: WeatherTarget; left: number; top: number; above: boolean }>();
  const hide = () => setTip(undefined);
  useEffect(() => {
    if (!tip) return;
    const escape = (event: KeyboardEvent) => { if (event.key === 'Escape') hide(); };
    window.addEventListener('keydown', escape);
    window.addEventListener('resize', hide);
    return () => {
      window.removeEventListener('keydown', escape);
      window.removeEventListener('resize', hide);
    };
  }, [Boolean(tip)]);

  const trigger = (target: WeatherTarget): JSX.IntrinsicElements['button'] => {
    const dismiss = () => setTip((shown) => shown?.target === target ? undefined : shown);
    const show = (button: HTMLButtonElement) => {
      const above = button.getBoundingClientRect().top > (target === 'current' ? 300 : 180);
      setTip({ target, above, left: button.offsetLeft + button.offsetWidth / 2,
        top: above ? button.offsetTop - 8 : button.offsetTop + button.offsetHeight + 8 });
    };
    return {
      'aria-describedby': tip?.target === target ? (target === 'current' ? 'weather-details' : 'weather-period') : undefined,
      onPointerEnter: event => { if (event.pointerType === 'mouse') show(event.currentTarget); },
      onPointerLeave: dismiss, onBlur: dismiss,
      onFocus: event => show(event.currentTarget),
      onClick: event => show(event.currentTarget),
    };
  };
  const popup: JSX.IntrinsicElements['div'] = {
    role: 'tooltip',
    class: 'pointer-events-none absolute z-10 w-80 rounded-xl border border-base-content/30 bg-base-100 px-3 py-2 text-sm shadow-lg shadow-black/40',
    style: tip && { left: `clamp(0px, ${tip.left}px - 10rem, 100% - 20rem)`, top: `${tip.top}px`,
      transform: tip.above ? 'translateY(-100%)' : undefined },
  };
  return { target: tip?.target, trigger, popup };
}

export function WeatherPanel({ weather, refreshFailed }: WeatherPanelProps) {
  const inline = useInlineDetails();
  const preview = useWeatherPreview();
  const [expanded, setExpanded] = useState(false);
  const details = inline ? expanded : preview.target === 'current';
  const [selectedHour, setSelectedHour] = useState<number>();
  const { current, forecast, provider, state } = weather;
  if (state === 'disabled' || provider === null) return null;

  const localTime = (utc: number) => localHour(utc, weather.location.time_zone);
  const periodLabel = (period: NonNullable<typeof current.period>) =>
    `${localTime(period.start_utc_seconds)}–${localTime(period.end_utc_seconds)}`;
  const fields = provider.current_fields;
  const degrees = current.wind_direction_degrees === null ? null : Math.round(current.wind_direction_degrees) % 360;
  const direction = degrees === null ? '' : compass[Math.round(degrees / 45) % compass.length];
  const rows: Array<[WeatherCurrentField, string, string]> = [
    ['dew_point_c', 'Dew point', rounded(current.dew_point_c, '°')],
    ['wind_direction_degrees', 'Wind from', degrees === null ? 'Unavailable' : `${direction} · ${degrees}°`],
    ['wind_gusts_kmh', 'Gusts', rounded(current.wind_gusts_kmh, ' km/h')],
    ['visibility_m', 'Visibility', visibility(current.visibility_m)],
    ['precipitation_mm', 'Precipitation', amount(current.precipitation_mm)],
  ];
  const selected = forecast.records.find((record) => record.utc_unix_seconds === (inline ? selectedHour : preview.target));
  // Some providers report precipitation for the hour ending at the forecast time.
  const preceding = selected?.period && selected.period.start_utc_seconds < selected.utc_unix_seconds;
  const precipitation = selected ? probabilityFields.filter(field => provider.forecast_fields.includes(field))
    .map(field => `${probabilityLabels[field]} ${rounded(selected[field], '%')}`) : [];
  if (selected && provider.forecast_fields.includes('precipitation_mm')) {
    precipitation.push(selected.precipitation_mm === null ? 'Amount unavailable' : amount(selected.precipitation_mm));
  }
  const hasInteriorGap = forecast.records.some((record, index) =>
    index > 0 && record.resolution_seconds !== null &&
      record.utc_unix_seconds - forecast.records[index - 1].utc_unix_seconds > record.resolution_seconds,
  );

  return <section class="my-4 tabular-nums" aria-label="Outdoor weather">
    <div class="mb-3 flex items-baseline justify-between gap-2">
      <h2>Outdoors</h2>
      <div class="flex flex-wrap items-baseline justify-end gap-x-3 text-right text-xs text-base-content/70">
        <a class="underline underline-offset-2 hover:text-primary" href={provider.attribution_url}
          target="_blank" rel="noreferrer">{provider.name}</a>
        {weather.acquisition.age_ms !== null && <span class="whitespace-nowrap">
          <span class="max-[380px]:sr-only">Updated </span>{Math.floor(weather.acquisition.age_ms / 60_000)} min ago
        </span>}
      </div>
    </div>
    {refreshFailed && <p role="status" class="mb-2 text-sm text-warning">Weather refresh unavailable</p>}
    <div class="relative grid items-start gap-4 rounded-2xl bg-base-200 p-4 max-[360px]:px-3 lg:grid-cols-[minmax(316px,36%)_1fr] lg:gap-8 lg:p-6">
      {current.utc_unix_seconds !== null ? <div>
        <button type="button" class="group -m-2 block w-[calc(100%+1rem)] cursor-pointer rounded-xl p-2 text-left hover:bg-base-content/5 focus-visible:outline-2 focus-visible:outline-primary"
          {...inline ? { 'aria-expanded': details, 'aria-controls': 'weather-details', onClick: () => setExpanded(!details) }
            : preview.trigger('current')}>
          <span class="sr-only">Current weather </span>
          {current.freshness === 'stale' && <span class="mb-2 block text-sm text-warning">Current weather is stale</span>}
          <span class="flex items-center gap-3 lg:gap-4">
            <Icon name={weatherIconName(current.condition)} class="size-13 max-[360px]:size-11 lg:size-16" />
            <span class="text-5xl leading-none font-semibold tracking-tight max-[360px]:text-[2.625rem] lg:text-[3.375rem]">
              {current.air_temperature_c === null ? '—' : rounded(current.air_temperature_c, '°')}
            </span>
            <span class="min-w-0">
              <strong class="font-semibold">{condition(current.condition)}</strong>
              {fields.includes('apparent_temperature_c') && <span class="block text-sm text-base-content/70">
                Feels like {current.apparent_temperature_c === null ? '—' : rounded(current.apparent_temperature_c, '°')}
              </span>}
            </span>
          </span>
          <span class="mt-4 flex flex-wrap items-center gap-x-4 text-sm sm:gap-x-6">
            {fields.includes('relative_humidity_percent') && <span class="text-base-content/70">
              Humidity <b class="font-semibold text-base-content max-sm:block">{rounded(current.relative_humidity_percent, '%')}</b>
            </span>}
            {fields.includes('wind_speed_kmh') && <span class="text-base-content/70">
              Wind <b class="font-semibold text-base-content max-sm:block">
                {current.wind_speed_kmh !== null && direction && direction + ' '}
                {rounded(current.wind_speed_kmh, ' km/h')}
              </b>
            </span>}
            {inline && <Icon name="navigation.next" class="ml-auto size-5 rotate-90 text-base-content/70 group-aria-expanded:-rotate-90" />}
          </span>
        </button>
        <div id="weather-details" hidden={!details}
          {...inline ? { class: 'mt-3 border-t border-base-content/10 pt-3' } : preview.popup}>
          <dl class="mt-0 text-sm">
            {rows.filter(([field]) => fields.includes(field)).map(([field, label, value]) =>
              <div key={field}><dt>{label}</dt><dd>{value}
                {current.period && value !== 'Unavailable' && (field === 'precipitation_mm' || field === 'wind_gusts_kmh') &&
                  <small class="ml-1 inline-block">{periodLabel(current.period)}</small>}
              </dd></div>)}
          </dl>
          <p class="mt-2 text-xs text-base-content/70">
            {current.origin === 'model' ? 'Model time' : 'Valid at'} {localTime(current.utc_unix_seconds)}
          </p>
        </div>
      </div> : <p class="text-sm text-base-content/70">
        {current.freshness === 'expired' ? 'Current weather expired'
          : state === 'ready' || state === 'stale' ? 'Current weather unavailable' : weatherStateLabel(state)}
      </p>}

      {forecast.records.length > 0 ? <div class="-mx-1.5 min-w-0 border-base-content/10 max-lg:border-t max-lg:pt-2 lg:mx-0 lg:border-l lg:pl-6"
        role="region" aria-label="Hourly forecast">
        {forecast.freshness === 'stale' && <p class="mb-2 text-sm text-warning">Forecast is stale</p>}
        {hasInteriorGap && <p class="mb-2 text-xs text-base-content/70">Some forecast periods are unavailable</p>}
        <div class="grid auto-cols-fr grid-flow-col">
          {forecast.records.map((record) => {
            const utc = record.utc_unix_seconds;
            const hour = localTime(utc);
            return <button key={utc} type="button" aria-expanded={selected === record}
              aria-label={`${hour}, ${condition(record.condition)}, ${rounded(record.air_temperature_c, '°')}`}
              {...inline ? { 'aria-controls': 'weather-period', onClick: () => setSelectedHour(selected === record ? undefined : utc) }
                : preview.trigger(utc)}
              class="group grid min-h-21 cursor-pointer place-items-center gap-1 rounded-xl py-1 hover:bg-base-content/5 focus-visible:outline-2 focus-visible:outline-primary aria-expanded:bg-primary/10 lg:min-h-24">
              <time class="text-[0.8125rem] text-base-content/70 group-aria-expanded:text-primary max-[360px]:text-xs lg:text-sm"
                dateTime={new Date(utc * 1_000).toISOString()}>{hour}</time>
              <Icon name={weatherIconName(record.condition)} class="size-7 group-aria-expanded:text-primary lg:size-8" />
              <strong class="font-semibold lg:text-lg">{record.air_temperature_c === null ? '—' : rounded(record.air_temperature_c, '°')}</strong>
            </button>;
          })}
        </div>
        <div id="weather-period" aria-live="polite">
          {selected && <div {...inline ? { class: 'mt-2 border-t border-base-content/10 pt-3 text-sm max-sm:mx-1.5' }
            : preview.popup}>
            <strong class="font-semibold">{selected.period && !preceding ? periodLabel(selected.period) : localTime(selected.utc_unix_seconds)}
              {' · '}{condition(selected.condition)}</strong>
            {precipitation.length > 0 && <p class="mt-1 text-base-content/70">
              {preceding && selected.period && periodLabel(selected.period) + ' · '}{precipitation.join(' · ')}
            </p>}
          </div>}
        </div>
      </div> : weather.acquisition.age_ms !== null && <p class="text-sm text-base-content/70">
        {forecast.freshness === 'expired' ? 'Forecast expired' : 'No future forecast periods available'}
      </p>}
    </div>
  </section>;
}
