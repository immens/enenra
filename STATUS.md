# Project status

Last updated: 2026-08-28

Stage: phase 7 implementation

Active item: none.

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
- Diagnostics now presents the existing coherent Weather snapshot in a dedicated provider-health card with
  service state, current/forecast freshness, acquisition age, typed provider result, failure count, retry hint,
  and next action. Explicit Refresh reads the same `/api/weather` representation sequentially; no duplicate
  endpoint, provider request, state owner, task, allocation, or dependency was added.
- Network diagnostics now exposes one allocation-free, secret-free runtime snapshot through
  `/api/diagnostics/network` and a dedicated Web card. It reports station/captive state, accepted public identity,
  usable IPv4 context, reconnect/failure evidence, and dropped platform events without polling the radio or
  duplicating network transaction ownership.
- Web presentation now maps stable machine-facing weather/status/reason, metric, unit, and diagnostic identifiers
  to intentional human-readable labels. Metric cards prefer a specific caveat over a generic quality label, so an
  operational SPS30 value with `accuracy_not_guaranteed` reads `Accuracy limited`, not `Degraded`.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate
  system/project NVS.
- `./tools/check.sh full --metrics` passes 13 stages: 27 normal/sanitized host executables, formatting and policy
  gates, parallel Clang-Tidy, protected target, reproducible Web, and driver/OLED graph evidence. Images: ordinary
  1,313,024 B; protected-storage 1,321,712 B; no-sensors 1,240,288 B. The embedded Web bundle is 54,909 B.
- The verified ordinary image was flashed to the attached target. A bounded UART observation showed stable boot
  and active sensor acquisition without panic/reset loop. SPS30 continued to report its existing typed
  `accuracy_not_guaranteed` warnings for extreme readings.
- Configuration schema 6 intentionally has no development migration from schema 5. Owner-managed re-enrollment
  completed, and live MQTT verification against a temporary local broker passed: retained `online` and complete
  state were observed, the next non-retained periodic state arrived after approximately 60 seconds, and a
  controlled target reset produced Last Will `offline`, then `online`, then only current post-boot state. No
  offline snapshot backlog was replayed. Final diagnostics reported a usable connection, no active error, and no
  publication failures.
- Live JSON and browser inspection verified the Weather and Network Diagnostics cards, explicit Refresh, current
  station/address and captive/reconnect evidence. Device configuration was not changed during verification.
- Flashed ordinary image; live inspection verified human-readable Weather
  `Ready`/`Fresh`/`Success` labels, presentation units, and no underscore-delimited visible Diagnostics lines.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and remaining setting/evaluator families require `Q-CFG-002`/`Q-CFG-005`;
  release HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Select the next unblocked phase 7 slice from current SRS/open-question state. `REQ-I2C-01` remains blocked
independently.
