# WEATHER-DEW-POINT-01

Archived 2026-08-27.

Requirements: WTHR-002, WTHR-004, WTHR-007, WTHR-009, WTHR-011; WEB-001; TEST-007.

## Objective and scope

Add current outdoor dew point to the selected compact Open-Meteo profile, carry it through the bounded
allocation-free provider parser and private Web API/client, preserve existing weather freshness and
presentation-only ownership, and flash the ordinary connected target profile.

No hourly dew-point series, local derivation, station canonical metric, evaluator input, driver input,
recommendation, or persistence was added.

## Existing-component assessment

This is a small schema extension inside the already selected official Open-Meteo Forecast adapter. It adds
no reusable protocol, platform service, dependency, RTOS object, or project-owned allocation; adapting the
existing fixed provider codec is the proportionate implementation.

## Outcome and evidence

- The exact provider request now includes `dew_point_2m`; parsing requires a bounded temperature value and
  publishes it as `CurrentWeather::dew_point_c`.
- Fresh/stale Web snapshots expose `current.dew_point_c`; expired snapshots emit `null`, and the bundled Web
  weather panel labels the value as `Dew point`.
- Host codec/API tests, generated-Web type/build checks, and `./tools/check.sh full` passed. The full gate
  covered 25 normal/sanitized host executables, formatting/policy/portability gates, parallel Clang-Tidy,
  protected-storage, reproducible Web, and driver/OLED target profiles.
- Images are 1,265,712 bytes ordinary, 1,274,400 bytes protected-storage, and 1,192,912 bytes no-sensors.
  Ordinary and protected images are unchanged from the compact-profile baseline; no-sensors increased by
  16 bytes.
- The ordinary image flashed successfully. A short UART observation confirmed normal boot and system-time
  synchronization; the live local API then reported ready/fresh weather with a non-null dew-point value.
