# Project status

Last updated: 2026-08-28

Stage: phase 7 implementation

Active item: none selected; `MQTT-TELEMETRY-01` is complete.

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
- `Q-MQTT-001` is resolved by `DEC-149`; `MQTT-TELEMETRY-01` is implemented and target-verified.
- The bounded MQTT slice is implemented end to end: six shared settings, a write-only broker secret,
  full-MAC identity/topics, exact complete-model JSON, cadence/material coalescing, a pinned official
  ESP-MQTT target adapter, retained availability/Last Will, reconnect-latest-only behavior, secret-free
  diagnostics, and the bundled Settings/Diagnostics UI.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate
  system/project NVS.
- `./tools/check.sh full --metrics` passes 13 stages: 27 normal/sanitized host executables, formatting and policy
  gates, parallel Clang-Tidy over 84 files, protected target, reproducible Web, and driver/OLED graph evidence.
  Images: ordinary 1,308,800 B; protected-storage 1,317,424 B; no-sensors 1,235,984 B.
- The verified ordinary image was flashed to the attached target. A bounded UART observation showed stable boot
  and active sensor acquisition without panic/reset loop. SPS30 continued to report its existing typed
  `accuracy_not_guaranteed` warnings for extreme readings.
- Configuration schema 6 intentionally has no development migration from schema 5. Owner-managed re-enrollment
  completed, and live MQTT verification against a temporary local broker passed: retained `online` and complete
  state were observed, the next non-retained periodic state arrived after approximately 60 seconds, and a
  controlled target reset produced Last Will `offline`, then `online`, then only current post-boot state. No
  offline snapshot backlog was replayed. Final diagnostics reported a usable connection, no active error, and no
  publication failures.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and remaining setting/evaluator families require `Q-CFG-002`/`Q-CFG-005`;
  release HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Select and packetize the next bounded phase-7 connected-service or presentation task; MQTT no longer blocks it.
