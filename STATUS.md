# Project status

Last updated: 2026-08-28

Stage: phase 7 implementation

Active item: none. `ENG-CODE-STRUCTURE-02` is complete.

## Current outcome

- Production ownership is visible in the source tree: domain contracts under `firmware/core`, narrow
  multi-owner infrastructure under `firmware/shared`, mandatory capabilities under `firmware/services`,
  output adapters under `firmware/presentation`, physical sensors and driver-only helpers under
  `firmware/drivers`, and target composition/adapters under `firmware/main`. Host tests mirror these groups.
- Web and Weather use one shared allocation-free complementary JSON codec. Private Web JSON forwarding
  headers are gone; public presentation contracts remain stable.
- Current persistence codecs retain corruption/unsupported-format detection but no development-data migration,
  fallback reader, legacy setting alias, or automatic rewrite. Incompatible development data requires explicit
  project-data reset/reinitialization.
- Default time-zone storage and the project NVS partition name each have one immutable definition rather than
  parallel text/byte or per-adapter copies.
- The fixed-capacity product graph still has five sensor families, canonical evaluation, transactional
  configuration/inventory, volatile history/events, network/captive Web, RGB, optional SSD1306, UTC/time-zone,
  shared location, and a default-disabled bounded Open-Meteo path. No runtime behavior, task, allocation, or
  dependency was added by the refactor.
- The accepted always-powered MQTT model remains one retained QoS-0 complete-state snapshot plus separate
  retained QoS-1 online/offline availability/LWT. Exact identity, schema, cadence, transport/trust, and credential
  bounds remain open under `Q-MQTT-001`.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate
  system/project NVS.
- `./tools/check.sh full --metrics` passes 13 stages: 26 normal/sanitized host executables, formatting and policy
  gates, parallel Clang-Tidy over 79 files, protected target, reproducible Web, and driver/OLED graph evidence.
  Images: ordinary 1,265,552 B; protected-storage 1,274,240 B; no-sensors 1,192,768 B.
- `<serial-port>` was fully erased and flashed with the verified ordinary image. A 26-second UART
  observation showed stable boot and active sensor acquisition without panic/reset loop. SPS30 continued to
  report its existing typed `accuracy_not_guaranteed` warnings for extreme readings.
- The erased target has clean project storage and requires ordinary owner/network setup. No network was joined or
  changed during verification. Ordinary WARN logging suppresses successful first-enrollment INFO details.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and remaining setting/evaluator families require `Q-CFG-002`/`Q-CFG-005`;
  release HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Resolve `Q-MQTT-001`, then open one bounded MQTT implementation task. Do not infer the remaining public and
security contracts from the accepted high-level publication model.
