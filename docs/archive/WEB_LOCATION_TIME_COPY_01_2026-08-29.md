# Task `WEB-LOCATION-TIME-COPY-01`: precise location prerequisite and time-source labels

Status: complete

Requirements: LOC-001, TIME-002, WEB-003, WTHR-005, WTHR-006

Depends on: `SYSTEM-LOCATION-01`, `SYSTEM-TIME-01`, `WEATHER-OPEN-METEO-01`

Blocked by: none

## Outcome

- Device preferences now labels the shared display label as required for Weather and otherwise optional, preserving
  the accepted common-location contract rather than making it globally mandatory.
- Weather no longer claims that a location is absent when saved coordinates exist. With an empty label it states
  `Display label required for Weather` and keeps the saved coordinates visible.
- The wall-clock source uses the shared identifier mapper, so the typed `sntp` value is presented as `SNTP`.
- Configuration/API schemas, stored values, and server-side Weather validation are unchanged.

## Validation

- `./tools/check-web-assets.sh` passed with byte-identical double output and 60,224 embedded bytes.
- `./tools/check.sh quick` and `./tools/check.sh full` passed.
- Final images: ordinary 1,341,616 B, protected-storage 1,350,144 B, no-sensors 1,265,808 B.
- The ordinary image was flashed. Live Settings showed the conditional display-label explanation, the exact saved
  coordinates under the Weather prerequisite, and `Source: SNTP`; reported resource headroom remained healthy.
- Target application ELF digest was recorded.
