# `REQ-TIME-WEATHER-PROFILE-01`

## Outcome

SRS version 0.76 defines one UTC MCU/RTC/exchange time basis, one project-owned system time zone, and one wall-clock
service that owns validity/source/synchronization. Location lookup may suggest an IANA zone but cannot apply it
without explicit confirmation. The exact bounded IANA-to-ESP-IDF/POSIX representation, default, and update data remain
open under `Q-CFG-002` and must pass the official-component assessment plus a flash/RAM estimate before implementation.

The connected product will compile one Open-Meteo adapter but keep it runtime-disabled by default. Browser-side
Geocoding is limited to configuration-time search and prepares editable coordinates, display label, and an optional
zone suggestion; manual entry remains available. Firmware alone owns runtime Forecast transport, parsing, bounded
retry, volatile cache, freshness, and one presentation-neutral snapshot. Weather is presentation-only and cannot
replace local canonical metrics or affect the Room condition/evaluator without a later explicit decision.

The initial Forecast fields, 15m/30m/1h/3h cadence choices, 1-hour default, retry schedule, current/forecast
fresh/stale/expired boundaries, dependency/provider-state separation, UTC/local-day handling, attribution, and free
non-commercial hosted-service boundary are normative. Public release must recheck current provider terms. The adapter
may be present in a source or development-binary release while default-disabled; commercial device/kit distribution
must not imply hosted free-service permission without a suitable provider arrangement.

## Verification

- `git diff --check` passed.
- `./tools/check.sh quick` passed host tests, formatting, embedded/context policy, tool portability, shell syntax, and
  patch whitespace.
