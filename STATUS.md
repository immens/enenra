# Project status

Last updated: 2026-08-29

Stage: phase 7 implementation

Active item: none.

## Current outcome

- `DEC-154` supersedes `DEC-151`: the pinned ESP-IDF bootloader owns an internally pulled-up active-low GPIO8
  project-data reset with a continuous three-second hold and `enenra_data`-only erase. The obsolete runtime
  `SystemControl`/project-NVS erase path is removed; Web and diagnostics retain explanation-only authority.
- `DEC-152` permits only explicit slowly changed fixed sensor integration settings in project NVS. Measurements,
  filter state, learned baselines, algorithm state, and maintenance progress are never persisted; concrete
  per-family settings and operations remain `Q-MAINT-001`.
- The responsibility-oriented fixed-capacity product graph contains five sensor families, canonical evaluation,
  transactional configuration/inventory, volatile history/events, connected services, RGB, and optional SSD1306.
  Web/Weather share one allocation-free JSON codec; persistence retains corruption/version detection but no
  development migration or legacy aliases.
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

- The stabilization clarification passes the context audit and `./tools/check.sh quick`; no firmware change was required.
- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate
  system/project NVS.
- `./tools/check.sh full` passes: normal/sanitized host tests, formatting and policy gates, parallel Clang-Tidy,
  protected target, reproducible Web, and driver/OLED graph evidence. Images: ordinary 1,312,640 B;
  protected-storage 1,321,328 B; no-sensors 1,239,888 B. The embedded Web bundle remains 54,909 B.
- The verified ordinary image and its factory-reset-enabled bootloader are flashed. Exact generated settings retain
  GPIO8 active low, a three-second hold, `enenra_data` only, and disabled OTA-data erase. The owner confirmed the
  physical reset behavior on the target. SPS30 retains typed
  `accuracy_not_guaranteed` warnings for extreme readings.
- Configuration schema 6 intentionally has no development migration from schema 5. Owner-managed re-enrollment
  completed, and live MQTT verification against a temporary local broker passed: retained `online` and complete
  state were observed, the next non-retained periodic state arrived after approximately 60 seconds, and a
  controlled target reset produced Last Will `offline`, then `online`, then only current post-boot state. No
  offline snapshot backlog was replayed. Final diagnostics reported a usable connection, no active error, and no
  publication failures.
- Live JSON/browser inspection verified Weather/Network Diagnostics, explicit Refresh, current network evidence,
  human-readable presentation labels/units, and no visible underscore-delimited Diagnostics text.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and remaining setting/evaluator families require `Q-CFG-002`/`Q-CFG-005`;
  release HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Select the next phase 7 task. Sensor maintenance remains clarification work; `REQ-I2C-01` remains blocked.
