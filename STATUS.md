# Project status

Last updated: 2026-11-10

Stage: phase 7 implementation

Next: `DEPENDENCY-MDNS-PATCH-01`. `WEATHER-CONFORMANCE-01` has host evidence and awaits target verification.

## Current result

- Open-Meteo, WeatherAPI.com and Yandex Smart Home share one `WeatherProvider` worker. Yandex uses
  a fixed GraphQL POST, a scoped header key and hourly request spacing. Web uses one linked source
  format with profile-specific credit text. Yandex retention/branding review remains a publication gate.
  [Weather slice map](docs/research/WEATHER_PROVIDER_CONTRACT.md).
- Web now pins Vite 8.2.6, Rolldown 1.2.18 and source-map-js 1.2.2. The updated lock had zero matches
  in the local npm OSV snapshot. mDNS, IANA and the tagged SDK follow-up remain queued.
  [Web patch evidence](docs/audits/WEB_DEPENDENCY_PATCH_2026-11-10.md).
- `DEC-194`/`AQI-021` implement the fixed 30-minute HCHO Room-condition domain. The current
  configuration schema is 10 and requires clean project configuration on first target use.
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

- Common host conformance and `./tools/check.sh full` passed for Open-Meteo, WeatherAPI.com and Yandex.
  Ordinary image: 1,840,000 bytes (+96). Weather PSRAM allocations are unchanged.
  [Conformance evidence and target procedure](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md).
- Three-provider Chromium source checks passed at 1280 and 390 px. The production decoder accepted
  an authenticated Yandex response on the host. [Yandex evidence](docs/archive/WEATHER_YANDEX_2026-11-10.md).
- Earlier provider, configuration, and Web gates are linked from the
  [weather slice map](docs/research/WEATHER_PROVIDER_CONTRACT.md).

## Exact next action

Start `DEPENDENCY-MDNS-PATCH-01`, then refresh the pinned time-zone catalogue. After those updates and
owner-authorized deployment, verify all three providers on the station and capture worker and heap headroom.

Deployment of schema 10 requires clean project configuration and restored network/inventory state.
Also observe the HCHO transition from `degraded/warming_window` to a ready result after 30 minutes.
Review any remaining volatile target evidence before deployment. Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
