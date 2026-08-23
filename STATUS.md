# Project status

Last updated: 2026-08-23

Stage: phase 7 implementation

Active item: none. `SYSTEM-CONTROL-01` is complete; the next bounded task is not selected.

## Current outcome

`SYSTEM-CONTROL-01` is complete. One fixed-capacity `SystemControl` contract holds a rescan proposal and
typed state/results without owning I2C, NVS, presentation, or scheduling. The station task quiesces the
pipeline, scans all compiled providers, keeps changed hardware non-authoritative until explicit verified
A/B acceptance, and uses restart to rebuild one coherent topology after accept/reject/unchanged/failure.
Confirmed factory reset closes and erases only project-owned `aqi_data`, then restarts. The command path is
dormant until a future local system/diagnostics input adapter invokes it.

`OUTPUT-SSD1306-WIDTH-01` is implemented and flashed. The pinned `5x7` font advances five pixels, so the
projector now uses 25 complete columns/125 pixels rather than 21. Metric attention and labels retain their
positions; the right-aligned numeric field grows from 7 to 11 characters, followed by shifted unit and
quality columns. Header health and the message/marquee also use the recovered right edge. The target
reported `columns=25 font_advance_pixels=5 row_pixels=125`, initialized OLED `0x3C` at 400 kHz, and
continued normal publication without display or bus errors. The owner visually accepted the result.

`SPS30-RANGE-QUALITY-01` is complete. The source contract now distinguishes a hard semantic domain from
manufacturer-guaranteed accuracy intervals. SPS30 retains finite non-negative values unchanged; mass
values at or above 1000 ug/m3 and number values at or above 3000 #/cm3 are published as
`degraded/accuracy_not_guaranteed`, generate a bounded diagnostic warning, and do not count as acquisition
failures or start recovery. Protocol, CRC, non-finite, negative, malformed, and inconsistent data retain
the hard rejection path. Aggregation preserves producer quality and evaluation still uses the numeric
particulate value. No history, persistence, allocation, or SPS30-specific upper-layer policy was added.
The current bench image was flashed and observed on hardware: SPS30 values above the number and mass
thresholds remained visible with the new reason while lifecycle stayed `operational`, `last_error=ok`,
`consecutive_errors=0`, and no recovery event occurred.

`OUTPUT-SSD1306-UX-02` remains complete. The optional diagnostic summary alternates overall/action,
retains accepted-device health and a higher-priority hardware message, ranks five metrics from evaluator
output, and keeps environmental `>`, metric quality, and header `!` independent. Its bounded timing and
formatting remain presentation-local without changing `StationModel` or adding runtime ownership.

`OUTPUT-SSD1306-01` remains complete as the underlying optional U8g2 page-buffer adapter and local-system
I2C integration. Missing display hardware remains non-fatal and the pre-model screen remains blank.

`HW-SCD4X-VERIFY-01` is complete. The audited 277,280-byte default image was flashed through the native
ESP32-S3 USB port. After erasing only the project-owned `aqi_data` partition, the firmware positively
identified and enrolled the expected SCD41, SCD30, BME280, SGP30, and SPS30 as generation 1. A controlled
reset loaded that generation and reconciled all five identities with no missing, replaced, or additional
device. All five drivers published measurements during the greater-than-two-minute first observation;
there was no acquisition, recovery, storage, watchdog, or reboot fault. The post-reset observation again
showed the expected lifecycle and no errors through 46 seconds.

All five maintained sensor implementations have been compared
with pinned official Sensirion or Bosch repositories alongside their product documentation. No existing
measurement-path protocol mismatch was found. Each driver component now records its reviewed upstream
revision, compared surface, result, and deliberate project differences; the integration analyzer requires
that record for future drivers.

The vague `bosch_env` component, symbols, test owner, log tag, and persistent identity have been renamed
to the explicit combined-product name `bme280_bmp280`. Sensirion's manufacturer-defined `scd4x`
component now positively identifies SCD40/SCD41/SCD42/SCD43 and routes all four through one fixed-storage
standard-periodic state machine with exact model/provenance and model-specific source profiles. SCD30
remains a separate family and driver. SCD41 is physically verified; the other SCD4x variants are currently
host/reference verified only.

Both renamed persistent `driver_type` values intentionally invalidated the old accepted inventory. Active
initial development used a one-time project-partition erase and clean enrollment rather than retaining a
permanent alias or migration layer; the resulting current inventory now reloads normally.

The established station path remains otherwise unchanged: fixed-capacity orchestration publishes
complete `StationModel` generations with canonical metrics, derived/input feedback, evaluator attention,
and independent accepted-device health. Final display/input remains deferred under the existing hardware/UI
questions. RGB current-state output remains owner-accepted and reopens only for a correlated defect.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3 target, project C++20 without exceptions or RTTI.
- Reference controller: ESP32-S3-WROOM-1-N16R8 on the AI-S3/DevKitC-1-compatible carrier.
- Physically observed sensors: SCD41, SCD30, BME280, SGP30, and SPS30 on I2C0 GPIO5/GPIO6.
- Supported software families/products: SCD40/SCD41/SCD42/SCD43, SCD30, BME280/BMP280, SGP30, SPS30.
- Local-system I2C1 is active on GPIO15/GPIO7 at 400 kHz for the temporary OLED; RTC remains pending.
- Maintained storage layout: separate system/project NVS, OTA metadata, coredump reserve, and two 4 MiB
  application slots.
- Fresh default image: 292,176 bytes, up 3,200 bytes from the preceding 288,976-byte baseline; 93% of each
  4 MiB application slot remains free. No-sensors/OLED-off remains 134,368 bytes. The enabled
  dependency-closure delta is 157,808 bytes; disabled images contain no sensor-driver symbols.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on `Q-HW-005`/`Q-HW-008`; endpoint profiles are not the final populated-bus
  electrical/timing/recovery contract.
- RTC implementation remains blocked on physical `Q-HW-014` acceptance of the delivered module.
- Final display/input hardware and runtime remain unselected; the SSD1306 adapter is temporary.
- The exact enabled runtime-setting registry remains open under `Q-CFG-002`.
- Release still requires final actual-assembly evidence, resource reserves, and a 72-hour run.

## Current validation

- Normal host build and all 17 CTest executables pass, including exact SSD1306 layout, ranking, PM choice
  and fallback, independent quality, hardware override, bounded timing, and animation identity; all four
  official SCD4x variant IDs pass
  through positive discovery, exact identity/capability profiles, and the common periodic measurement path.
- `tools/check-driver-integration.py` passes for all five optional driver components.
- `./tools/check.sh quick` passes host tests, integration, formatting, embedded/context policy, shell
  syntax, and patch whitespace.
- `./tools/check.sh full` passes normal and sanitized host tests, Clang-Tidy, the default target build,
  fresh default/no-sensors profile checks, capacity derivation, and the resource report.
- SPS30 protocol/driver tests cover exact accuracy thresholds, unchanged value propagation, warning
  suppression and recurrence, absence of recovery for accepted degraded output, and retained recovery for
  hard failures. Aggregator/evaluator tests cover common-domain rejection and degraded numeric propagation.
- Native-USB flash verification passes with the current 323,120-byte bench image (+2,928 bytes).
  OLED `0x3C` initializes as 128x64 at 400 kHz with 25 columns/125 pixels; inventory
  generation 1 reconciles 5/5 exact matches. All five drivers publish, SPS30
  reaches `operational`, and an observed accuracy caveat preserves the original value without acquisition
  error or recovery. No display/storage/watchdog/reboot fault is observed.

## Exact next action

Select the next bounded phase-7 task. The system-control executor now waits for an accepted local
system/diagnostics input adapter; RTC work still waits for the delivered module.
