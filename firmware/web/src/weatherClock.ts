import { useEffect, useState } from 'preact/hooks';
import type { WeatherFreshness, WeatherResponse } from './types';

export interface ReceivedWeather {
  value: WeatherResponse;
  receivedAt: number;
}

export function projectWeather(sample: ReceivedWeather, now: number) {
  const weather = sample.value;
  const elapsed = Math.max(0, Math.floor(now - sample.receivedAt));
  const deviceTime = weather.captured_ms + elapsed;
  const age = weather.acquisition.age_ms === null ? null : weather.acquisition.age_ms + elapsed;
  let nextUpdate = 60_000 - (age ?? 0) % 60_000;
  const freshness = (part: { freshness: WeatherFreshness; expiry_ms: number | null }, freshMs: number) => {
    if (part.expiry_ms === null || part.freshness === 'unavailable') return part.freshness;
    if (deviceTime > part.expiry_ms || part.freshness === 'expired') return 'expired';
    nextUpdate = Math.min(nextUpdate, part.expiry_ms + 1 - deviceTime);
    if (age === null || part.freshness === 'stale' || age > freshMs) return 'stale';
    nextUpdate = Math.min(nextUpdate, freshMs + 1 - age);
    return 'fresh';
  };
  const current = freshness(weather.current, 3 * 3_600_000);
  const forecast = freshness(weather.forecast, 24 * 3_600_000);
  const acquiredUtc = weather.acquisition.utc_unix_seconds;
  const records = forecast === 'expired' ? [] : weather.forecast.records.filter((record) => {
    if (acquiredUtc === null || age === null) return true;
    const end = Math.max(record.utc_unix_seconds, record.period?.end_utc_seconds ?? 0);
    const remaining = (end - acquiredUtc) * 1_000 - age;
    if (remaining <= 0) return false;
    nextUpdate = Math.min(nextUpdate, remaining);
    return true;
  });
  const value: WeatherResponse = {
    ...weather,
    state: weather.state === 'ready' && (current === 'stale' || forecast === 'stale' ||
      (current !== 'fresh' && forecast !== 'fresh')) ? 'stale' : weather.state,
    captured_ms: deviceTime,
    acquisition: { ...weather.acquisition, age_ms: age },
    current: { ...weather.current, freshness: current,
      utc_unix_seconds: current === 'expired' ? null : weather.current.utc_unix_seconds },
    forecast: { ...weather.forecast, freshness: forecast, records },
  };
  return { value, nextUpdate };
}

export function useWeatherClock(sample?: ReceivedWeather) {
  const [tick, setTick] = useState(0);
  const projected = sample && projectWeather(sample, performance.now());
  useEffect(() => {
    if (!sample || sample.value.acquisition.age_ms === null) return;
    const refresh = () => setTick((value) => value + 1);
    const timer = window.setTimeout(refresh, projectWeather(sample, performance.now()).nextUpdate);
    document.addEventListener('visibilitychange', refresh);
    return () => {
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', refresh);
    };
  }, [sample, tick]);
  return projected?.value;
}
