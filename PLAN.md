# Delivery plan

Last updated: 2026-09-05

Plan status: implement the complete accepted audit correction batch sequentially, then run the combined gate and
flash once. ESP-IDF 6.0.3 already passes the clean gate; its target acceptance is deferred to that same image.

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
| 7. Settings/presentation/connected foundation | `in_progress` | Inventory foundation complete; configuration, diagnostics, network, Web, and final local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Priority | Status | Outcome |
|---|---|---|---|
| DEPENDENCY-PATCH-01 | P2 prerequisite | `verified: ordinary target` | SDK 6.0.3, clean profiles, final ELF/LAN/HTTPS identity confirmed |
| MQTT-FAULT-ISOLATION-01 | P1; includes P2 | `implemented: runtime pending` | Host checks pass; enabled broker-fault/concurrency acceptance still required |
| CONNECTED-FAULT-ISOLATION-01 | P2 | `implemented: fault fixtures pending` | Normal HTTPS/parser regressions pass; isolated transport faults remain |
| WEB-REQUEST-BOUNDS-01 | P2 | `verified: bounded target probes` | Progressing header/absent body bounded; rejected body not drained |
| WEB-HOST-BOUNDARY-01 | P2 | `verified: LAN; captive pending` | Dual-stack regression covered; canonical/foreign Host and redirects checked |
| WEB-POLL-RECOVERY-01 | P2 | `verified: host/browser` | Header/body abort tests and interrupted read/reload in real browser |
| TIME-SYNC-OBSERVATION-01 | P2 | `verified: host` | New same-UTC reanchor and exact duplicate idempotence regressions |
| CONNECTED-RUNTIME-ACCEPTANCE-01 | P2 gate | `in_progress` | Combined Web/MQTT/weather/network concurrency, recovery, timing and resource evidence |
| AUDIT-EVIDENCE-HYGIENE-01 | P3 publication gate | `queued: before sharing` | Sanitize imported environment identifiers/local paths in publication copies |
| RTC-DS3231-01 | Hardware gate | `blocked: hardware` | Bring up DS3231-family RTC without making monitoring depend on it |
| FINAL-DISPLAY-BRINGUP-01 | Hardware gate | `blocked: hardware` | Final panel/touch runtime, buffers and physical interaction |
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

### CONNECTED-RUNTIME-ACCEPTANCE-01 — in progress

- Requirements: `ARCH-028`, `MQTT-001/006/007/008`, `WTHR-013`, `WEB-006`, `SEC-001/008`,
  `TIME-002/004`, `DIAG-020`, `NFR-015/016`, `TEST-005/007`; implementation boundaries `DEC-182`.
- Scope: review and validate the whole corrected image, then flash without NVS erase. An intermediate flash
  requires separate approval for a concrete hardware uncertainty.
- Component assessment and requirement/test mapping: [correction evidence](docs/audits/AUDIT_CORRECTIONS_2026-09-05.md).
  Native MQTT/FreeRTOS, ESP-TLS/HTTP parser, HTTP server hooks and browser AbortController were assessed/used;
  no protocol replacement, framework, SDK patch or dependency change beyond the reviewed SDK update.
- Acceptance: combined full gate, exact image/version/resource attribution; desktop/mobile browser behavior;
  ordinary and failing MQTT/Weather/Web requests, retained availability and uninterrupted model/sensor cadence.
- Keep isolated fault tests bounded and secret-free. No host network management, calibration, NVS/eFuse changes,
  security scope expansion or arbitrary build-profile matrix. Document cases not actually exercised.
- Result: final full gate and ordinary flash pass; LAN, HTTPS, Host/bounds, browser and resource evidence recorded.
  MQTT is disabled; temporary enable/restore verification awaits owner confirmation. Combined reserve and
  broker-fault acceptance remain open; no release/long-run claim.
- Target acceptance found dual-stack IPv4-mapped authority handling (corrected and regression-tested) and a
  TLS-time internal-heap minimum below `NFR-009`. Assess native 6.0.3 `MBEDTLS_DYNAMIC_BUFFER` (`adapt`): release
  consumed record buffers without changing 16 KiB/4 KiB record limits, allocator placement or certificate policy.
  Observed heap minima improve from 19.6% to 25.3–28.6%; enabled-MQTT concurrency still needs measurement.
  No custom allocator, PSRAM secret placement or arbitrary TLS restriction is authorized.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
