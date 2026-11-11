# Project status

Last updated: 2026-11-11

Stage: phase 7 implementation

Active: none. Status corrections are flashed and verified; visual metric grouping awaits discussion.

## Current result

- `WEB-STATUS-POLISH-01` fixes weather spacing, sparse-history axes and canvas resizing. Empty startup
  trends load when their source becomes current, while populated series retain five-minute deadlines.
  [Implementation and target verification](docs/archive/WEB_STATUS_POLISH_2026-11-11.md).
- `WEB-012` / `DEC-197` group Web Status like the display, retaining independent NOx/HCHO. Shared
  selection controls proxies; per-reading evaluator bands remain separate from source quality/faults.
  Three-hour pollutant sparklines reuse existing buckets; the selected 24-hour chart remains available.
  [Implementation and checks](docs/archive/WEB_STATUS_GROUPS_2026-11-11.md).
- `UI-039` / `DEC-196` share 41 semantic icon names backed by 34 pinned MDI/Weather SVGs.
  Web uses a generated local sprite; the display links four generated 24-pixel A8 masks.
  Original artwork, custom-source instructions, licences and deterministic generation are retained.
  [Icon guide](firmware/presentation/icons/README.md), [evidence](docs/archive/SHARED_ICONS_2026-11-11.md).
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
- The joint SFA40/BME280 external-power observation is complete: one power-on boot reached 46 days 14 hours with
  both devices operational and at zero boot-lifetime acquisition errors. This closes transport/lifecycle soak only;
  SFA40 accuracy, the unflashed generation-3 HCHO evaluator, final resources, and final assembly remain separate.
  Evidence is archived in
  [`SFA40_BME280_SOAK_46D_2026-11-10.md`](docs/archive/SFA40_BME280_SOAK_46D_2026-11-10.md).
  Final-display UI review remains paused with the hardware path verified.

## Validation

- `./tools/check.sh full --metrics` passed on the final source, including 38 normal/sanitized host
  suites, Clang-Tidy, reproducible assets and required target/profile gates.
  Ordinary app: 1,856,112 bytes (+320 since grouping); compressed Web assets: 92,027 bytes (+315).
- Synthetic browser cases passed at 1280, 390 and 320 px, including mixed bands, proxies, failed/stale
  data, empty selection and aligned graphs. Shared icon simulator/catalogue checks remain valid.
- The final application flash preserved settings and seven matched devices. At 136 seconds all
  seven sensors were operational with zero acquisition errors. Live VOC/NOx plots appeared after
  initialization without reload. Resizing through 1280/390/320 px had no document overflow.
  Internal heap free/minimum was 107,591/43,424 bytes; loop maximum pass/lateness was 11.934/12 ms.
- Earlier weather/HCHO/provider evidence remains in
  [weather conformance](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md) and
  [per-domain acceptance](docs/archive/STATION_EVALUATOR_INPUTS_2026-11-10.md#per-domain-target-acceptance).

## Exact next action

Discuss visual metric grouping and the proposed layouts before changing presentation structure.
Owner review of physical-display icon readability and later resource observation remain open.
Captive AP mDNS needs an unconfigured network profile or the future local recovery control.
[mDNS target evidence](docs/audits/MDNS_DEPENDENCY_PATCH_2026-11-10.md#target-acceptance).
Open-Meteo reachability and same-provider weather recovery remain open.
Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
