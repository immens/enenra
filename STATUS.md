# Project status

Last updated: 2026-11-10

Stage: phase 7 implementation

Active: none. `DEPENDENCY-WEB-PATCH-02` is complete.

## Current result

- SRS v0.123 / `DEC-195` specifies the Open-Meteo, WeatherAPI.com and Yandex Smart Home contract.
  Implementation is queued. Yandex retention/branding review is a publication gate.
  [Weather slice map](docs/research/WEATHER_PROVIDER_CONTRACT.md).
- Web now pins Vite 8.2.6, Rolldown 1.2.18 and source-map-js 1.2.2. The updated lock had zero matches
  in the local npm OSV snapshot. mDNS, IANA and the tagged SDK follow-up remain queued.
  [Web patch evidence](docs/audits/WEB_DEPENDENCY_PATCH_2026-11-10.md).
- `DEC-194`/`AQI-021` implement the fixed 30-minute HCHO Room-condition domain. Profile generation 3
  and configuration schema 9 require clean project configuration on first target use.
  [HCHO implementation](docs/archive/HCHO_ASSESSMENT_2026-09-25.md).
- Web fetches only the selected full-day history series and retains chart geometry and scroll position on switch.
  [Lazy history](docs/archive/WEB_HISTORY_LAZY_PACKET_2026-09-24.md),
  [layout verification](docs/archive/WEB_HISTORY_LAYOUT_STABILITY_2026-09-24.md).
- Prior BME280/SCD30/weather corrections and their target boundary are archived in
  [`RUNTIME_FAULTS_PACKET_2026-09-24.md`](docs/archive/RUNTIME_FAULTS_PACKET_2026-09-24.md).
- The joint SFA40/BME280 external-power observation is complete: one power-on boot reached 46 days 14 hours with
  both devices operational and at zero boot-lifetime acquisition errors. This closes transport/lifecycle soak only;
  SFA40 accuracy, the unflashed generation-3 HCHO evaluator, final resources, and final assembly remain separate.
  Evidence is archived in
  [`SFA40_BME280_SOAK_46D_2026-11-10.md`](docs/archive/SFA40_BME280_SOAK_46D_2026-11-10.md).
  Final-display UI review remains paused with the hardware path verified.

## Validation

- 2026-11-10 Web patch: full gate and synthetic Chromium Status smoke passed. Embedded Web assets
  are 74,160 bytes (+2); the ordinary ESP32-S3 image remains 1,819,232 bytes.
- 2026-11-10 dependency/soak records passed the context/link audit and whitespace check.
- Documentation slice: `./tools/check.sh quick` passed all 38 host tests and repository checks; the local
  socket test required narrow host permission. Context audit and whitespace checks passed. Scope and
  evidence are in the [completed packet](docs/archive/WEATHER_PROVIDER_REQUIREMENTS_2026-10-23.md).
- Prior implementation evidence (2026-09-25; not a multi-provider verification):
- `./tools/check.sh full` passes all 38 normal and sanitized host tests, formatting, embedded/context/tool policy,
  Python and shell checks, Clang-Tidy, deterministic 74,158-byte Web assets, and ordinary/protected-storage/
  driver-OLED target profiles. Images are 1,819,232 / 1,828,176 / 1,744,560 bytes respectively.
- `./tools/check-context.sh audit` and `git diff --check` pass.
- The ordinary image was flashed without NVS erase. Target catalogue/single-series/suffix/rejection and
  distinct-ETag checks passed. Live chart replacement retained the exact document/section height and
  scroll position throughout loading at 677 by 781 pixels.

## Exact next action

Activate `WEATHER-CONTRACT-01` from the provider slice map.

Separately, on an explicit owner command, flash the ordinary image with clean project configuration, restore network/inventory
state, and observe the HCHO transition from immediate `degraded/warming_window` to a ready result after 30 minutes.
Until then, do not flash. Preserve target state until any remaining volatile evidence has been reviewed.
Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
