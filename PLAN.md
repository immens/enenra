# Delivery plan

Last updated: 2026-09-09

Plan status: the audit correction batch and connected evidence are complete. Waveshare 29318 LCD/touch/microSD
hardware bring-up is verified; define and implement its final UI/runtime next. Defer BME280 investigation until after
the display and soldered sensor-bus rework so breadboard evidence is not mistaken for device behavior.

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
| DEPENDENCY-PATCH-01 | P2 prerequisite | `verified: ordinary target` | SDK 6.0.3, clean profiles, final ELF/LAN/HTTPS identity confirmed |
| MQTT-FAULT-ISOLATION-01 | P1; includes P2 | `verified: target` | Exact session loss, isolation, reconnect and fresh publication passed |
| CONNECTED-FAULT-ISOLATION-01 | P2 | `implemented: fault fixtures pending` | Normal HTTPS/parser regressions pass; isolated transport faults remain |
| WEB-REQUEST-BOUNDS-01 | P2 | `verified: bounded target probes` | Progressing header/absent body bounded; rejected body not drained |
| WEB-HOST-BOUNDARY-01 | P2 | `verified: LAN; captive pending` | Dual-stack regression covered; canonical/foreign Host and redirects checked |
| WEB-POLL-RECOVERY-01 | P2 | `verified: host/browser` | Header/body abort tests and interrupted read/reload in real browser |
| TIME-SYNC-OBSERVATION-01 | P2 | `verified: host` | New same-UTC reanchor and exact duplicate idempotence regressions |
| CONNECTED-RUNTIME-ACCEPTANCE-01 | P2 gate | `verified: combined target` | Web/MQTT/Weather/sensor concurrency, recovery, timing and resources passed |
| FINAL-DISPLAY-BRINGUP-01 | P1 hardware/UI gate | `verified: hardware; UI deferred` | LCD, touch, and read-only microSD pass; final rendering/runtime/resources remain future work |
| FINAL-DISPLAY-UI-01 | P1 local UI | `flashed: Slice 2 physical review` | Validate portrait summary readability, touch, states, and sustained resources |
| BME280-NOT-READY-01 | P2 investigation | `deferred: after display and sensor-bus rework` | Reproduce raw sentinels on the soldered bus before changing driver behavior |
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

### FINAL-DISPLAY-UI-01 — active task packet

- Purpose: make the verified portrait 320x480 hardware the primary local presentation without moving UI state into
  `StationModel` or controller/GPIO details into screens.
- Requirements: `ARCH-017`, `ARCH-020`, `ARCH-021`, `ARCH-028`, `HW-020`--`HW-023`, `UI-009`--`UI-019`,
  `UI-021`--`UI-024`, `UI-026`--`UI-033`, `TEST-026`, `NFR-009`, `NFR-014`.
- Boundaries: exact layout/artwork/settings remain `Q-UI-001`/`003`/`006`; measured RAM/PSRAM placement remains
  `Q-HW-002`. Runtime selection does not resolve them.
- Component gate (`DEC-184`): use pinned `esp_lvgl_port` 2.9.0, LVGL 9.5.0 and controller adapters. Adapt SDL and
  touch interrupt pattern; reject `lvgl_port_add_touch()` because its allocation and fatal I2C read violate the
  bounded adapter. Reject browser/custom UI and LVGL Pro; EEZ stays optional. Use stock widgets and generated assets.
  Adapt the exact Waveshare reference through ST7796 vendor init: mode 3, active-low command D/C, and module panel/gamma
  values. Validate at 20 MHz, then the maintained 40 MHz clock.
- Slice 1 — verified: the exact SDL fixture and target share `DisplayUi`; physical rendering, RGB565 wire order,
  touch, CPU1 placement, bounded PSRAM/stack, and non-fatal absent-card behavior pass. `DEC-184` and `STATUS.md` retain
  the evidence. Cleaned vendor init, direct touch, and 40 MHz SPI pass physically. A dark-tone band reproduced outside
  LVGL is panel-uniformity evidence.
- Slice 2 — implemented, validation active: render the unbranded four-group main summary from coalesced complete
  `StationModel` generations and the latest 36 existing history buckets. Simulator fixtures cover valid, warm-up,
  degraded, stale, unavailable, fallback, and device-fault states before physical acceptance.
- Later: detail, diagnostics, maintenance, brightness/night mode, and navigation are explicit slices.
- Validate with focused simulator/tests, deterministic assets, narrow target build, `./tools/check.sh full`, resource
  evidence, and physical `TEST-026`. Do not flash during task definition.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
