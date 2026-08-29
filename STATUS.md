# Project status

Last updated: 2026-08-29

Stage: phase 7 implementation

Active item: none; `WEB-PRESENTATION-STATES-01` is complete.

## Current outcome

- `WEB-PRESENTATION-STATES-01` is complete. System, Network, MQTT, and Weather diagnostics use one exhaustive
  frontend-owned neutral/healthy/progress/warning/failure tone map. Equivalent disabled services now render the
  same neutral state while explicit text remains the primary meaning.
- `REQ-SENSOR-MAINTENANCE-01` is complete. SPS30 now advertises only typed
  `fan_cleaning`, issues command `0x5607` once in Measurement-Mode, excludes acquisition for ten seconds, and
  succeeds only after a fresh validated frame. A 15-second total deadline enters ordinary recovery; command failure
  resumes acquisition without blind retry. Metrics age naturally and the operation neither persists state nor
  changes RGB/SSD1306 behavior.
- Generic fixed-capacity maintenance routing targets one concrete live instance without family branches. Station
  orchestration serializes one request, publishes compact capabilities/current driver state, and records volatile
  significant events. Web Diagnostics adds a confirmed, system-password-authorized action with correlated terminal
  feedback. Other families and SPS30 operations remain unavailable under `Q-MAINT-001`.
- The previous connected baseline remains: five sensor families, transactional configuration/inventory, volatile
  history/events, Weather, MQTT, network/time diagnostics, RGB, and optional SSD1306. GPIO8 boot-time factory reset
  erases only `enenra_data`; automatically changing sensor/measurement/maintenance state is never persisted.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate
  system/project NVS.
- `./tools/check.sh quick` and `./tools/check.sh full` pass: 27 normal/sanitized host executables, TypeScript,
  formatting/policy gates, Clang-Tidy over 87 files, protected target, reproducible Web, and target profile evidence.
  Images: ordinary 1,324,624 B; protected-storage 1,333,520 B; no-sensors 1,249,008 B.
- Live browser inspection confirms identical neutral class and computed color for disabled MQTT and Weather while
  inventory mismatch and unavailable expected PM capabilities remain explicit.
- Configuration schema 6 intentionally has no development migration. Live MQTT, Weather/Network Diagnostics,
  factory reset, and human-readable presentation evidence remain valid for the preceding flashed baseline.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and remaining setting/evaluator families require `Q-CFG-002`/`Q-CFG-005`;
  release HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Select the next phase-7 task.
