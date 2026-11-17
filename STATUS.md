# Project status

Last updated: 2026-11-16

Stage: phase 7 implementation

Active: `PRESENTATION-CLEANUP-01` complete; optimized image deployed and verified.

## Current result

- Presentation cleanup uses one history pass for all lines and compact GUI handles; redundant fields
  and unused display masks are removed. Six renderer fixtures remain byte-identical. Both the initial
  checked UI and final optimized image were flashed without clearing settings.
  [Implementation and target evidence](docs/archive/PRESENTATION_CLEANUP_2026-11-16.md).
- `UI-040` / `DEC-199` make Web/display render the shared catalogue-selected collection in gases,
  particles and microclimate groups, retaining independent HCHO and honest alternatives. Fixed metric
  memberships are removed; flat display arrays retain the 2 KiB view guard. Native scrolling handles
  overflow. [Implementation and checks](docs/archive/CATALOG_SUMMARY_RENDERING_2026-11-16.md).
- MQTT retains failure through asynchronous retries; Web clearly marks an unusable failed session.
  Weather now preserves native TLS code, certificate flags and socket errno in its existing result/API.
  [Investigation and checks](docs/archive/SERVICE_FAILURE_DIAGNOSTICS_2026-11-16.md).
  An owner-controlled network-path exclusion restored WeatherAPI HTTPS on the unchanged ordinary image.
  The observed incompatible ServerHello was associated with external handshake manipulation; no TLS
  workaround is needed. The exact packet strategy was not inspected. Verification followed a restart.
- Prior [Web Status polish](docs/archive/WEB_STATUS_POLISH_2026-11-11.md) and
  [summary/trend evidence](docs/archive/WEB_STATUS_GROUPS_2026-11-11.md) remain archived.
- [Shared icons](firmware/presentation/icons/README.md) retain their SVG sources and licences.
- Open-Meteo, WeatherAPI.com and Yandex share one worker and source-label format.
  [Contract and publication boundaries](docs/research/WEATHER_PROVIDER_CONTRACT.md).
- November Web, mDNS and IANA updates remain recorded in the
  [dependency review](docs/audits/DEPENDENCY_REVIEW_2026-11-10.md); manifests and locks own exact pins.
- `DEC-194`/`AQI-021` implement the fixed 30-minute HCHO Room-condition domain. The current
  configuration schema is 10 and requires clean project configuration on first target use.
  [HCHO implementation](docs/archive/HCHO_ASSESSMENT_2026-09-25.md).
- The [46-day SFA40/BME280 soak](docs/archive/SFA40_BME280_SOAK_46D_2026-11-10.md) closes transport/lifecycle
  observation only. Final assembly acceptance and physical display UI review remain separate.

## Validation

- `./tools/check.sh full --metrics` passed all 14 stages, including 38 normal/sanitized host suites,
  Clang-Tidy, reproducible assets and target/profile checks. Ordinary image: 1,787,328 bytes
  (-144 versus the initially flashed UI); compressed Web assets remain 92,456 bytes.
  Gate elapsed: 87.1 seconds; captured output: 1,987 bytes.
- Built Web fixtures passed at 1280/390 px: all eight readings, alternatives, source/device fault,
  sparse, empty and startup states; no horizontal overflow. Portrait simulator covers the same
  geometry and a 54-pixel native overflow scroll. Host view: 1,824 bytes; LVGL pool use about 33 KiB.
- Final running ELF digest matches the checked image. At 135.6 seconds all seven devices were operational,
  acquisition errors were zero, eight summary readings were present and weather returned HTTP 200.
  Internal heap free/minimum: 109,403/27,728 bytes; total arena gained 304 bytes. Latest station maximum
  pass/lateness: 11.967/14 ms. This is startup smoke evidence, not a controlled performance test or soak.
- Following the network-path control, WeatherAPI reports `ready`, HTTP 200, zero consecutive failures
  and zero TLS/certificate/socket error fields. Running ELF SHA still matches the ordinary image.
- Earlier weather/HCHO/provider evidence remains in
  [weather conformance](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md) and
  [per-domain acceptance](docs/archive/STATION_EVALUATOR_INPUTS_2026-11-10.md#per-domain-target-acceptance).

## Exact next action

Owner review of physical portrait readability/touch remains open; code cleanup and deployment are complete.
Verify MQTT recovery when the owner-controlled broker is available.

Discuss visual metric grouping and the proposed layouts before changing presentation structure.
Owner review of physical-display icon readability and later resource observation remain open.
Captive AP mDNS needs an unconfigured network profile or the future local recovery control.
[mDNS target evidence](docs/audits/MDNS_DEPENDENCY_PATCH_2026-11-10.md#target-acceptance).
Open-Meteo reachability and same-provider weather recovery remain open.
Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
