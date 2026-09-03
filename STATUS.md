# Project status

Last updated: 2026-09-03

Stage: phase 7 implementation

Completed: `VEML7700-LIGHT-01`. Next: `CORE-AFFINITY-01`.

## Current outcome

- SRS 0.102 / `DEC-174`: VEML7700 is a build-selected local-system peripheral on I2C1, separate
  from environmental inventory, metrics, assessment, history, and MQTT. Automatic brightness remains off.
- The fixed-storage driver verifies identity/configuration, reads fractional lux once per second,
  distinguishes darkness/saturation/staleness/failure, and retains boot-lifetime error evidence with
  bounded device-local retries. It adds no task, heap, persistent state, or bus reset.
- `/api/diagnostics/light` and a separate Web diagnostic panel expose sample age, ID evidence,
  saturation, current error, and retained last failure/count. Existing Preact styling is retained.
- Local-system driver integration/exclusion checks do not consume environmental capacities:
  seven drivers/devices, ten endpoints, 25 sources, and five inputs remain unchanged.
- Existing SGP40/41 support, paired SHT4x compensation, VOC/NOx assessment, and nine-metric
  24-hour RAM-only history remain intact. Configuration schema 8 is unchanged.

## Validation

- Quick gate, normal/ASan/UBSan hosts (33 executables), Clang-Tidy (97 files), reproducible Web,
  fresh default/no-sensors graph checks, protected target, and context audit pass.
- Ordinary/protected images: 1,372,864 / 1,381,568 bytes. Ordinary growth is 3,168 bytes;
  VEML7700 driver archive code is 760 bytes. Embedded Web assets: 63,075 bytes (+409).
- Ordinary app-only flash completed without erasing NVS. Live platform evidence at 37 seconds uptime
  confirms build `Sep 3 2026 13:18:37`, ELF digest.
- VEML7700 reports ID `0xC481` and current readings around 118–122 lx; no light-driver errors
  through six minutes. Browser layout/refresh checks pass at 390/1280-pixel widths.
- Inventory generation 2 remains accepted/matched 7/7. All environmental drivers are operational.
  SGP41 recorded one measurement-response NACK at 288.35 seconds and resumed; all others had zero
  acquisition errors at the six-minute snapshot. This is not a long-duration stability pass.

Detailed [task evidence](docs/archive/VEML7700_LIGHT_01_2026-09-03.md) retains component choices,
requirement mapping, checks, and limits. Prior [SGP41 evidence](docs/archive/SGP41_DRIVER_01_2026-09-03.md)
retains family-specific acceptance.

## Limits and exact next action

Prepare `CORE-AFFINITY-01`: inspect the pinned ESP-IDF task-affinity controls, keep the lifetime station
task on CPU1 and Wi-Fi on CPU0 without new project tasks, then verify representative concurrent load.
Do not change the host network or erase saved settings.

Controlled dark/full-scale light behavior is host-tested only; calibrated accuracy, final optics, and
automatic-brightness/night policy remain open. SGP40 hardware, full-duration SGP41 learning/stability,
prior shared-bus incidents, `Q-HW-005`/`Q-HW-008`, RTC/final-display acceptance, release
provisioning, and the 72-hour run remain unverified or unresolved.
