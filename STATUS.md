# Project status

Last updated: 2026-08-21

Stage: phase 7 implementation

Active item: none; `HW-SCD4X-VERIFY-01` completed the current target-verification slice.

## Current outcome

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

The established headless station path remains otherwise unchanged: fixed-capacity orchestration publishes
complete `StationModel` generations with canonical metrics, derived/input feedback, evaluator attention,
and independent accepted-device health. Display/input remains deferred under the existing hardware/UI
questions. RGB current-state output remains owner-accepted and reopens only for a correlated defect.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3 target, project C++20 without exceptions or RTTI.
- Reference controller: ESP32-S3-WROOM-1-N16R8 on the AI-S3/DevKitC-1-compatible carrier.
- Physically observed sensors: SCD41, SCD30, BME280, SGP30, and SPS30 on I2C0 GPIO5/GPIO6.
- Supported software families/products: SCD40/SCD41/SCD42/SCD43, SCD30, BME280/BMP280, SGP30, SPS30.
- Local-system I2C1 remains reserved on GPIO15/GPIO7 and uninstantiated pending RTC/display hardware.
- Maintained storage layout: separate system/project NVS, OTA metadata, coredump reserve, and two 4 MiB
  application slots.
- Default image: 277,280 bytes, up 1,088 bytes from the previous 276,192-byte baseline; 93% of each 4 MiB
  application slot remains free. No-sensors image: 134,368 bytes. The family extension adds no task, heap
  owner, runtime instance, or endpoint.
- Linked SCD4x component: 6,102 bytes code, 818 bytes read-only data, and 744 bytes static RAM. The whole
  enabled-sensor dependency-closure delta over no-sensors is 142,912 bytes.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on `Q-HW-005`/`Q-HW-008`; endpoint profiles are not the final populated-bus
  electrical/timing/recovery contract.
- RTC implementation remains blocked on physical `Q-HW-014` acceptance of the delivered module.
- Display/input hardware and runtime remain unselected.
- The exact enabled runtime-setting registry remains open under `Q-CFG-002`.
- Release still requires final actual-assembly evidence, resource reserves, and a 72-hour run.

## Current validation

- Normal host build and all 16 CTest executables pass, including all four official SCD4x variant IDs
  through positive discovery, exact identity/capability profiles, and the common periodic measurement path.
- `tools/check-driver-integration.py` passes for all five optional driver components.
- `./tools/check.sh quick` passes host tests, integration, formatting, embedded/context policy, shell
  syntax, and patch whitespace.
- `./tools/check.sh full` passes normal and sanitized host tests, Clang-Tidy, the default target build,
  fresh default/no-sensors profile checks, capacity derivation, and the resource report.
- Native-USB flash verification passes with the default image. Clean project-inventory enrollment commits
  five devices; controlled reset loads generation 1 and reconciles 5/5 exact matches. All five drivers
  publish in the bounded first run, and no acquisition/recovery/storage/watchdog/reboot fault is observed.

## Exact next action

Select the next bounded phase 7 implementation item from accepted requirements. RTC implementation still
awaits physical `Q-HW-014` acceptance of the delivered module, and display/input work remains deferred
until its hardware decision. SCD40/SCD42/SCD43 remain reference/host-verified until matching hardware is
present.
