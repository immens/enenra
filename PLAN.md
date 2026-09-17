# Delivery plan

Last updated: 2026-09-17

Plan status: BME280 trace target-verified; joint SFA40/BME280 observation next;
display-UI review paused.

See `docs/SRS.md` for requirements and `docs/archive/` for completed work.

## Phase plan

| Phase | Status | Outcome or gate |
|---|---|---|
| 0. Requirements baseline | `complete` | Foundational scope, controller, implementation policy, and initial decisions recorded |
| 1. Repository/toolchain | `complete` | Pinned ESP-IDF scaffold and reproducible build/test workflow |
| 2. Sensor confidence | `complete` | SCD41 identity and CRC-checked hardware path |
| 3. Walking skeleton | `complete` | Sensor-to-canonical-to-evaluator vertical slice |
| 4. Core contracts | `complete` | Fixed-capacity driver, data, aggregation, evaluation, and input seams |
| 5. Final common I2C contract | `blocked` | Requires accepted `Q-HW-005`/`Q-HW-008` electrical, timing, and recovery package |
| 6. Maintained sensors | `complete` | SCD41, SCD30, SHT4x, BME280, SGP30, SGP41, and SPS30 integrated and observed |
| 7. Settings/presentation/connected foundation | `in_progress` | Connected foundation and local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Priority | Status | Outcome |
|---|---|---|---|
| FINAL-DISPLAY-BRINGUP-01 | P1 hardware/UI gate | `verified: hardware; UI deferred` | LCD, touch, and read-only microSD pass; final rendering/runtime/resources remain future work |
| FINAL-DISPLAY-UI-01 | P1 local UI | `paused: physical review` | Validate portrait summary readability, touch, states, and sustained resources |
| BME280-NOT-READY-01 | P2 investigation | `target verified; soak pending` | Captured temperature sentinel despite enabled x1 measurement; compare bounded repeat evidence across failures |
| SFA40-DRIVER-01 | P1 connected hardware | `target verified; soak pending` | CRC identity and live HCHO pass; observe SFA40 and BME280 together on external power |
| AUDIT-EVIDENCE-HYGIENE-01 | P3 publication gate | `queued: before sharing` | Sanitize imported environment identifiers/local paths in publication copies |
| RTC-DS3231-01 | Hardware gate | `blocked: hardware` | Bring up DS3231-family RTC without making monitoring depend on it |
| REQ-I2C-01 | Hardware gate | `blocked: final populated buses` | Final electrical, timing and recovery contract for both buses |
| FINAL-ASSEMBLY-72H-01 | Acceptance gate | `blocked: final assembly` | Mandatory uninterrupted run on the exact completed hardware profile |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

The [audit disposition](docs/audits/AUDIT_TRIAGE_2026-09-05.md) owns finding-to-task mapping, deduplication,
requirement links and acceptance details. Rows are execution order; the P2 SDK patch precedes P1 MQTT to avoid
adapting against already superseded network code. If it becomes a migration project, do not let it block MQTT.
Do not add TLS/PKI, KDF-cost escalation, blanket refactoring, or encrypted development storage from audit suggestions.
Release protections remain required under `SEC-003`/`Q-SEC-003`.

At task selection, consult the [dependency checkpoint](docs/audits/README.md); `DEC-180` schedules routine review
and small update batches without network-dependent normal builds. The completed
[25-hour soak](docs/archive/CURRENT_HARDWARE_SOAK_25H_2026-09-04.md) remains baseline evidence, not a fault-bound proof.

## Current task transition

### SFA40-DRIVER-01 — target verified; soak pending

- Connected HCHO and inventory bring-up passed; long-run stability and accuracy remain unverified. Continue
  the joint external-power observation after the BME280 diagnostic expansion. Detailed scope, component
  assessment, resource estimate, checks, and target evidence are in the
  [archived packet](docs/archive/SFA40_DRIVER_PACKET_2026-09-16.md).

### BME280-NOT-READY-01 — fault-trace target verified; soak pending

- The first spontaneous capture showed temperature raw `0x80000` 18 ms after forced trigger, while
  `ctrl_hum/status/ctrl_meas` read back as `0x01/0x00/0x24`; six acquisition errors occurred in the boot.
  That snapshot does not establish whether later faults shared the same signature or whether the raw read
  was transiently corrupted. No physical cause is yet established.
- Component gate: the existing pinned ESP-IDF I2C master and `II2cBus` are **use**; Bosch SensorAPI 3.5.1
  and the BME280 datasheet are **reference** for burst/shadow/status semantics. No official Espressif
  component replaces this driver-specific, fixed-storage diagnostic latch; this is local fault capture,
  not a new protocol or reusable platform service.
- Implement `BOSCH-007`/`DEC-188` expansion: preserve detailed first and latest raw-unavailable cases,
  compact recent-eight signatures and saturating counters. On each raw sentinel, retain the first raw
  burst, one best-effort adjacent configuration/status read and one immediate repeat raw burst before
  ordinary error handling; capture previous accepted raw frame for comparison. Repeat success must never
  turn the original `not_ready` into an accepted metric. No ordinary-path I2C overhead, new task,
  persistence, or change to the three-error recovery policy.
- Resource result: one extra fault-only four-register read and one raw burst per anomaly; no ordinary
  path I2C overhead. The driver-owned trace is 392 bytes with a compile-time 512-byte cap, plus two
  fixed Web projection copies; it is not multiplied across `StationModel` device slots. The initial
  all-device snapshot approach exceeded the Web adapter's 24 KiB PSRAM bound and was discarded.
- Acceptance: BME/BMP host tests cover multiple and overflowing failures, repeat changed/unchanged/read
  failure, register-read failure, previous-good evidence, reset/recovery preservation and unchanged
  lifecycle. Web API mapping, quick and full gates pass. The ordinary image was flashed without NVS erase;
  its SHA matches target, `/api/station` is ready, and the BME280 trace is present with zero events so far.
  Long-run fault capture remains unverified. Prior first-capture validation is in the
  [paused packet archive](docs/archive/PAUSED_TASK_PACKETS_2026-09-16.md).

### FINAL-DISPLAY-UI-01 — paused packet

- Physical review remains paused with display defects unchanged. Resume using `DEC-184`/`DEC-185`, the
  [paused packet archive](docs/archive/PAUSED_TASK_PACKETS_2026-09-16.md), and `Q-UI-001`/`003`/`006`.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
