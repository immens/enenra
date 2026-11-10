# Project status

Last updated: 2026-10-23

Stage: phase 7 implementation

Active: no implementation task. `REQ-WEATHER-PROVIDERS-01` is complete; weather implementation is queued.
No firmware or target operation was performed; the HCHO verification boundary remains intact.

## Current result

- SRS v0.123 / `DEC-195` now specifies a normalized weather contract, owner-selected Open-Meteo,
  WeatherAPI.com and Yandex Smart Home adapters, partial capabilities, separate precipitation semantics,
  provider policy and isolated keys. Implementation remains queued. Evidence and slice acceptance are in
  [the provider contract note](docs/research/WEATHER_PROVIDER_CONTRACT.md).
- The local snapshot has no proxy, archive or redistribution service.
  Yandex retention/branding interpretation is a pre-public-distribution review, not an adapter-development
  blocker. Dependency review due 2026-10-05 is overdue and queued before weather production changes.
- `DEC-194`/`AQI-021` are implemented: HCHO is an independent fixed 30-minute Room-condition domain with
  40/80/100 ppb factory bands, 10 ppb recovery margin, common dwell, typed factor/action/order, producer-quality
  propagation, and expert thresholds/margin/participation. The completed packet is
  [`HCHO_ASSESSMENT_2026-09-25.md`](docs/archive/HCHO_ASSESSMENT_2026-09-25.md).
- Factory profile generation 3 uses a 197-byte codec and configuration schema 9. The incompatible development
  generation is deliberately not migrated; first target use requires clean project configuration.
- `DEC-192` is implemented: Web loads a compact history catalogue and lazily fetches only the selected
  full-day series; the ten-column 288-bucket PSRAM ring remains unchanged. Scope and evidence are archived
  in [`WEB_HISTORY_LAZY_PACKET_2026-09-24.md`](docs/archive/WEB_HISTORY_LAZY_PACKET_2026-09-24.md).
- History selection now retains chart geometry and scroll position while the replacement series loads;
  live measurements are archived in
  [`WEB_HISTORY_LAYOUT_STABILITY_2026-09-24.md`](docs/archive/WEB_HISTORY_LAYOUT_STABILITY_2026-09-24.md).
- Prior BME280/SCD30/weather corrections and their target boundary are archived in
  [`RUNTIME_FAULTS_PACKET_2026-09-24.md`](docs/archive/RUNTIME_FAULTS_PACKET_2026-09-24.md).
- SFA40 remains accepted/live as independent HCHO; its joint BME280 soak is pending. Final-display UI
  review remains paused with the hardware path verified.

## Validation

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

Activate `DEPENDENCY-REVIEW-02`, followed by `WEATHER-CONTRACT-01`
from the provider slice map. No weather production implementation is included in the documentation task.

Separately, on an explicit owner command, flash the ordinary image with clean project configuration, restore network/inventory
state, and observe the HCHO transition from immediate `degraded/warming_window` to a ready result after 30 minutes.
Until then, do not flash. Continue the external-power BME280/SFA40 soak independently; read volatile fault evidence
before any reset or flash.
Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
