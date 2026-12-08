# Delivery plan

Last updated: 2026-12-08

## SDK and remaining dependency updates

1. `verified` `HW-002`/`DEC-217`: native ESP-IDF 6.1.1 and its EIM tools. The wrapper resolves
   the manifest pin. The fresh ordinary build and partition-table comparison passed.
2. `verified` Updated Sensirion and compatible Web transitive pins. Full checks and ten SDL scenarios
   passed. [Upstream and build evidence](docs/audits/DEPENDENCY_REVIEW_2026-12-08.md#sdk-and-remaining-pins-follow-up).
3. `verified` [Application-only deployment](docs/WORK_HISTORY.md#esp-idf-611-migration) preserved
   settings and inventory. LAN, sensors, SNTP and MQTT verified on the running image.

## History, dependencies and clean commissioning

`verified` [History and Web publication](docs/WORK_HISTORY.md#history-under-read-contention),
[dependency maintenance](docs/audits/DEPENDENCY_REVIEW_2026-12-08.md),
[clean commissioning](docs/WORK_HISTORY.md#clean-commissioning),
[graceful MQTT](docs/WORK_HISTORY.md#mqtt-commissioning), and
[MQTT broker power interruption](docs/WORK_HISTORY.md#mqtt-broker-power-interruption).

`queued` Keep the MQTT settings success message visible across the form's own revision refresh.

The [station loop](docs/WORK_HISTORY.md#station-loop-efficiency) and [panel](docs/WORK_HISTORY.md#panel-efficiency)
optimizations passed target verification.

## Follow-up audit `AUDIT-DOC-DRIFT-01`

`complete` Corrected current documentation and recorded [reproductions](docs/WORK_HISTORY.md#follow-up-audit-of-untouched-subsystems).
1. `verified` `WTHR-008` Preserve weather data and pacing for presentation and interval edits.
2. `simulator_verified` `UI-023` Protect active input and confirmations from the idle timeout.
3. `verified` `MQTT-006` Keep a single latest state handoff through transport.
4. `verified` `DRV-037` Share SCD30/SCD4x pressure-input validation and comparison.
5. `simulator_verified` `ARCH-017` Skip unchanged display chart updates.

All five fixes passed their checks. Full repository checks, USB app-flash and the
[target smoke](docs/WORK_HISTORY.md#follow-up-audit-remediation) passed.

## Architecture and simplification audit

`verified` [Seven architecture audit fixes](docs/WORK_HISTORY.md#architecture-and-simplification-batch)
cover publication, profile evidence, sensor composition, mutation admission, core and Web reuse,
and recovery after unreadable inventory verification.

See [previous Web and station refactor](docs/WORK_HISTORY.md#2026-12-06) and [Web API verification](docs/audits/WEB_API_AUDIT_2026-11-25.md).
Deployment permissions are local to each device. This record grants no authorization to flash hardware.

Product behavior comes from `docs/SRS.md`. Completed packets and delivery snapshots live in `docs/archive/`.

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
| BMP58X-01 | P1 sensors | `target smoke passed` | BMP58x enrolled at 0x47, canonical pressure active, SCD30 compensation applied |
| DISPLAY-FIXED-PAGES-01 | P1 local UI | `target smoke passed` | Owner verified the active Devices rows and disabled Previous on the panel. |
| DISPLAY-NAVIGATION-POLISH-01 | P1 local UI | `slide owner-verified` | Slide works; vertical scrolling nearly unchanged, tracked by the performance slice |
| DISPLAY-LIVE-PAGES-01 | P1 local UI | `deployed; owner verified` | Real data/transitions work; seven devices operational, zero errors, weather HTTP 200 |
| SERVICE-FAILURE-DIAGNOSTICS-01 | P1 fault visibility | `MQTT recovery verified` | Live broker power loss and recovery passed; weather recovery remains in its provider acceptance item |
| WEATHER-CONFORMANCE-01 | P1 weather acceptance | `target partial` | Provider-switch recovery verified. Open-Meteo success awaits reachability. Same-provider outage recovery remains pending |
| DEPENDENCY-MDNS-PATCH-01 | P1 network hardening | `verified` | Multicast A verified on LAN after reconnect and [directly on the captive AP](docs/WORK_HISTORY.md#captive-ap-mdns) |
| DEPENDENCY-SDK-SECURITY-01 | P1 SDK follow-up | `migration verified` | ESP-IDF 6.1.1 deployed; follow future Wi-Fi and crypto fixes in scheduled dependency reviews |
| RUNTIME-FAULTS-01 | P1 runtime correctness | `target partial; weather externally blocked` | BME280, Web history, and SCD30 passed the bounded target smoke test; weather failure handling passed but success awaits provider reachability |
| FINAL-DISPLAY-BRINGUP-01 | P1 hardware/UI gate | `verified: hardware; UI deferred` | LCD, touch, and read-only microSD pass; final rendering/runtime/resources remain future work |
| FINAL-DISPLAY-UI-01 | P1 local UI | `Status summary deployed` | Passive Status cards and one device-reading path (`DEC-207`). |
| DISPLAY-LOCAL-RECOVERY-01 | P1 local UI | `target verified` | [Phone portal and password withdrawal](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery). |
| AUDIT-EVIDENCE-HYGIENE-01 | P3 publication gate | `queued: before sharing` | Sanitize imported environment identifiers/local paths in publication copies |
| RTC-DS3231-01 | Hardware gate | `blocked: hardware` | Bring up DS3231-family RTC without making monitoring depend on it |
| REQ-I2C-01 | Hardware gate | `blocked: final populated buses` | Final electrical, timing and recovery contract for both buses |
| FINAL-ASSEMBLY-72H-01 | Acceptance gate | `blocked: final assembly` | Mandatory uninterrupted run on the exact completed hardware profile |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

The [audit disposition](docs/audits/AUDIT_TRIAGE_2026-09-05.md) owns prior finding-to-task mapping.
Release protections remain required under `SEC-003`/`Q-SEC-003`; review does not authorize blanket upgrades.

At task selection, check the [dependency checkpoint](docs/audits/README.md) (`DEC-180`).
The [25-hour soak](docs/archive/CURRENT_HARDWARE_SOAK_25H_2026-09-04.md) remains baseline evidence.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Task packet template

When activating a slice, replace its queue state and add one bounded packet with:

- ID, scope/non-goals, SRS IDs, dependencies and blocking questions.
- Exact source/component assessment with `use`/`adapt`/`reject` before infrastructure code.
- MCU cost estimate, ownership and affected contracts/files.
- Observable acceptance, focused checks and required handoff gate.
- Outcome, unresolved risks, evidence and exact next action; archive on completion.
