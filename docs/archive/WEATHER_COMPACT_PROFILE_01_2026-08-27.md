# WEATHER-COMPACT-PROFILE-01

Archived 2026-08-27.

Requirements: PROD-013, ARCH-024, WEB-001, WTHR-002 through WTHR-004, WTHR-007 through WTHR-011,
NFR-017, TEST-007.

## Objective and scope

Replace the initial broad 24-hour-plus-daily Open-Meteo projection with one bounded model-current
snapshot and six native-hourly records suitable for the primary glance-oriented display and its secondary
Web projection.

The update adds current wind direction, wind gusts, and visibility; removes daily provider state;
reduces the hourly cache to six records; and updates the allocation-free codec, weather service, private
Web API/client, tests, and live documentation. Sunrise/sunset is explicitly separate future local
astronomical derivation from coordinates and UTC date.

Fifteen-minute interpolated data, week/daily presentation, external air quality, evaluator input,
sunrise/sunset implementation, forecast-model selection/confidence, and final display layout remain out
of scope.

## Existing-component assessment

- Current official Open-Meteo Forecast and DWD ICON documentation was reviewed for field names, units,
  six-hour range controls, model-current semantics, and native/interpolated resolution.
- The existing bounded project codec was adapted. This is a fixed provider-schema transformation inside
  an already selected adapter; it adds no Espressif component, protocol implementation, dependency, task,
  or project-owned allocation.

## Outcome and evidence

- The exact URL requests current temperature/apparent temperature/humidity/precipitation/weather code,
  wind speed/direction/gusts, and visibility plus six hourly temperature/precipitation-probability/
  precipitation/weather-code records. It requests neither daily nor 15-minute data.
- A live read-only request to the official endpoint returned HTTP 200 with a 1,078-byte payload. The fixed
  provider payload capacity is 4 KiB, reduced from 8 KiB.
- Weather/provider external BSS is 5,248 bytes, reduced from 11,152 bytes. The contract retains fixed
  storage and unchanged freshness/retry/dependency behavior.
- `./tools/check.sh full` passed 25 normal/sanitized host executables, formatting/policy/portability gates,
  parallel Clang-Tidy, protected-storage, reproducible Web, and driver/OLED target profiles.
- Images are 1,265,712 bytes default, 1,274,400 bytes protected-storage, and 1,192,896 bytes no-sensors:
  respectively 1,008, 1,008, and 1,056 bytes smaller than the preceding broad-profile baseline.
- This task built but did not flash the compact image; the connected target retains the preceding
  live-weather image until a separate authorized flash/observation step.
