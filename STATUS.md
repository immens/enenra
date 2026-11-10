# Project status

Last updated: 2026-11-10

Stage: phase 7 implementation

Active: none. `ASSESSMENT-DIAGNOSTICS-01` passed on target.

## Current result

- Open-Meteo, WeatherAPI.com and Yandex Smart Home share one `WeatherProvider` worker. Yandex uses
  a fixed GraphQL POST, a scoped header key and hourly request spacing. Web uses one linked source
format. Provider attribution, notices and retention remain part of publication review.
  [Weather slice map](docs/research/WEATHER_PROVIDER_CONTRACT.md).
- Web now pins Vite 8.2.6, Rolldown 1.2.18 and source-map-js 1.2.2. The updated lock had zero matches
  in the local npm OSV snapshot.
  [Web patch evidence](docs/audits/WEB_DEPENDENCY_PATCH_2026-11-10.md).
- mDNS 1.15.1 provides hostname response with console and continuous browse disabled.
  [mDNS update](docs/audits/MDNS_DEPENDENCY_PATCH_2026-11-10.md).
- IANA 2026f keeps all 597 accepted names and refreshes four Canadian POSIX rules.
  Havana's one-off winter change is outside the recurring POSIX footer's representation.
  [Catalogue evidence](docs/audits/TZDATA_DEPENDENCY_PATCH_2026-11-10.md).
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

- The 48 KiB ordinary app is on target. STA and inventory survived reboot, and all seven sensors
  became operational with zero acquisition errors. WeatherAPI.com returned HTTP 200 with current
  conditions and six hourly records. Weather stack minimum free was 2,340 of 6,144 bytes.
  [WeatherAPI.com target evidence](docs/archive/WEATHER_WEATHERAPI_2026-11-10.md#full-two-date-response).
- Common host conformance and `./tools/check.sh full` passed for Open-Meteo, WeatherAPI.com and Yandex.
  [Conformance evidence and target procedure](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md).
- Three-provider Chromium source checks passed at 1280 and 390 px. The production decoder accepted
  an authenticated Yandex response on the host. [Yandex evidence](docs/archive/WEATHER_YANDEX_2026-11-10.md).
- The station cleared the WeatherAPI.com snapshot on selection of Open-Meteo and reported a timeout.
  Web and seven sensors remained operational. Switching to Yandex restored current conditions
  and six hourly records, with the next request scheduled after one hour.
  [Switch and cadence evidence](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance).
- The condition update was flashed with hash verification. Configuration loaded, inventory matched
  seven of seven, and WeatherAPI.com returned HTTP 200. Chromium showed `Smog` in current weather
  and three forecast cards. [Condition evidence](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#condition-catalogue-audit).
- The provider layout and name-based credit build passed the full gate and was flashed with hash
  verification. WeatherAPI.com returned current conditions and six hourly records. Inventory matched
  seven of seven. [Layout and attribution evidence](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#provider-source-layout-and-web-attribution).

## Exact next action

The controlled STA reconnect returned LAN Web and multicast mDNS on the same boot. Captive AP
mDNS needs an unconfigured network profile or the future local recovery control.
[mDNS target evidence](docs/audits/MDNS_DEPENDENCY_PATCH_2026-11-10.md#target-acceptance).
Web Diagnostics exposes six Room-condition domains. HCHO changed from `warming_window` to
`valid/none` after 30 minutes of source coverage on the flashed image, with zero SFA40 acquisition errors.
[HCHO acceptance](docs/archive/STATION_EVALUATOR_INPUTS_2026-11-10.md#per-domain-target-acceptance).
Next is display-aligned Web Status grouping with per-reading profile-band indicators.
Open-Meteo reachability and same-provider weather recovery remain open.
Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
