# Project status

Last updated: 2026-08-29

Stage: phase 7 implementation

Active item: none.

## Current outcome

- `EVALUATOR-PROFILE-01` is complete. One 143-byte fixed-size expert setting owns all Room-condition thresholds,
  recovery margins, PM window, dwell, complete factor order, and compatible action mappings. It is validated and
  committed atomically, applies live, resets only evaluator transient state, persists across reboot, and restores the
  exact immutable `indoor_attention_v1` factory profile.
- The evaluator, configuration service, station diagnostics, private Web API, and one expert Web editor share the
  same profile generation/default identity. Unrelated configuration generations preserve pending evaluator state;
  physical metric provenance is unchanged. The general configuration apply/persist generation mismatch is fixed.
- The connected baseline remains: five sensor families, transactional configuration/inventory, SPS30 maintenance,
  volatile history/events, Weather, MQTT, network/time diagnostics, RGB, optional SSD1306, and GPIO8 bootloader-owned
  project-data reset. Automatically changing sensor/measurement/evaluator/maintenance state is never persisted.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate
  system/project NVS.
- `./tools/check.sh quick` and `./tools/check.sh full` pass: 27 normal/sanitized host executables, TypeScript,
  formatting/policy gates, Clang-Tidy over 89 files, protected target, reproducible Web, and target profile evidence.
  Images: ordinary 1,336,064 B; protected-storage 1,344,752 B; no-sensors 1,260,240 B.
- Generated compressed Web assets are 58,899 B. The fixed target Web state is 42,280 B against its 42 KiB guard.
- Configuration schema 7 intentionally has no development migration. This task was not flashed; the preceding live
  browser/hardware evidence therefore remains evidence for the earlier schema-6 image only.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and final-display brightness/night settings remain under `Q-CFG-002`; release
  HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Resolve the bounded manual wall-clock synchronization operation in `Q-CFG-002`, then create its implementation task
packet; final-display brightness/night settings remain blocked on selected hardware.
