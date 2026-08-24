# Delivery plan

Last updated: 2026-08-24

Plan status: no implementation task is active.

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
| 6. Maintained sensors | `complete` | SCD41, SCD30, BME280, SGP30, and SPS30 integrated and observed |
| 7. Settings/presentation/connected foundation | `in_progress` | Inventory foundation complete; configuration, diagnostics, network, Web, and final local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Status | Outcome |
|---|---|---|
| NET-WEB-BRINGUP-01 | `ready` | Compose and target-verify captive/LAN Web in the ordinary plaintext development build |
| SYSTEM-DIAGNOSTICS-DETAIL-01 | `complete` | Read-only build/reset/on-demand resource details and a dedicated Web diagnostics view |
| SYSTEM-DIAGNOSTICS-STATE-01 | `complete` | Read-only system/startup diagnostics contract, Web route, and Status-page fault disclosure |
| NET-STANDARD-SERVICES-01 | `complete` | ESP-IDF captive option 114, pinned mDNS, and explicit/default SNTP policy without DHCP option 42 |
| ENG-CORE-CRC32-01 | `complete` | One shared allocation-free IEEE CRC32 implementation without changing persisted bytes |
| ENG-COMPONENT-ASSESSMENT-01 | `complete` | Require an existing-component assessment before implementing reusable infrastructure |
| SEC-PROTECTED-NVS-01 | `complete` | Build-selected fail-closed HMAC protection for the project NVS partition without implicit eFuse writes |
| NET-BOOTSTRAP-PRESENTATION-01 | `complete` | Bounded local projection of the volatile captive SSID/passphrase and bootstrap state |
| NET-RUNTIME-01 | `complete` | Bounded Wi-Fi coordinator and ESP-IDF station/captive radio/IP adapter |
| NET-CONFIG-01 | `complete` | Fixed-capacity variable values, one secret-safe station profile, and transactional codec/storage behavior |
| REQ-NETWORK-PROFILE-01 | `complete` | Exact DHCP/static, reconnect, DNS, and SNTP behavior before network implementation |
| REQ-WEB-BOOTSTRAP-01 | `complete` | Bounded first-slice Web stack, owner-authentication/PoP, and captive-AP contracts |
| WEB-STATUS-01 | `complete` | Optional read-only status/history HTTP routes and the reproducibly generated bundled status page |
| WEB-CONFIG-READ-01 | `complete` | Secret-redacted enabled-registry API and read-only ordinary/expert settings presentation |
| DATA-HISTORY-01 | `complete` | Fixed-capacity 24-hour volatile trend history over complete StationModel generations for Web and later display charts |
| CFG-REGISTRY-01 | `complete` | Fixed-capacity configuration registry and transactional persisted indicator-brightness setting |
| ENG-ENENRA-NAME-01 | `complete` | Adopted Enenra across public text and current technical project identifiers without rewriting historical requirement IDs |
| REQ-ENV-ASSESSMENT-01 | `complete` | Separate Room condition from formal AQI/IAQI and make GO IAQS/WHO AQG optional external references |
| REQ-CONNECTED-01 | `complete` | Promoted the connected standalone boundary, shared configuration ownership, full LAN/captive Web role, Wi-Fi/time policy, and secret-handling requirements into the active baseline |
| SYSTEM-CONTROL-01 | `complete` | Presentation-independent controlled rescan, inventory proposal acceptance/rejection, and confirmed project-storage factory-reset orchestration |
| OUTPUT-SSD1306-WIDTH-01 | `complete` | Physically accepted 25-column OLED projection with expanded right-aligned value fields |
| SPS30-RANGE-QUALITY-01 | `complete` | Preserve credible SPS30 values outside manufacturer-guaranteed ranges as explicitly degraded data without sensor recovery |
| OUTPUT-SSD1306-UX-02 | `complete` | Physically accepted fixed-column, evaluator-ranked OLED summary with separate environmental/device/data tokens |
| OUTPUT-SSD1306-01 | `complete` | Optional fixed 128x64 SSD1306 StationModel summary on local-system I2C1 |
| HW-SCD4X-VERIFY-01 | `complete` | Flashed the audited default image, re-enrolled the renamed inventory identities, and verified the complete physical sensor path |
| ENG-REFERENCE-AUDIT-01 | `complete` | Audited maintained drivers against pinned official implementations, made family naming precise, and extended the common SCD4x path to SCD40/SCD41/SCD42/SCD43 |
| ENG-CODE-STRUCTURE-01 | `complete` | Firmware-owned monorepo subtree and lower-context source organization |
| OUTPUT-RGB-01 | `complete` | Verified on-board RGB mapping and optional complete-model subscriber; later observations reopen defects only |
| HW-I2C-ROLES-01 | `complete` | Separate sensor and local-system I2C controller roles in the reference profile |
| HW-RTC-CONTRACT-01 | `complete` | DS3231/system-bus/wall-clock contract and physical arrival criteria |
| UX-CONTRACT-01 | `complete` | Role-oriented local presentation scenarios and cross-output semantic consistency |
| ENG-CONTEXT-01 | `complete` | Bounded human/AI documentation context with preserved history and traceability |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |
| PERSIST-INVENTORY-01 | `complete` | Transactional accepted inventory, reconciliation, partition profile, and target evidence |

Do not select a new implementation task merely because this queue is short. Check the relevant SRS IDs
and open `Q-*` items first.

## Active task

None. `NET-WEB-BRINGUP-01` is ready and is the next implementation item.

### Ready packet: `NET-WEB-BRINGUP-01`

Requirements: `NET-001`, `NET-002`, `NET-007` through `NET-011`, `WEB-001`, `WEB-004` through `WEB-006`,
`SEC-002` through `SEC-004`, `DIAG-003`, `TEST-005`; depends on `NET-RUNTIME-01`,
`NET-STANDARD-SERVICES-01`, `NET-BOOTSTRAP-PRESENTATION-01`, `WEB-STATUS-01`, and
`SYSTEM-DIAGNOSTICS-DETAIL-01`; blocked by none.

Objective: make the existing read-only connected slice observable on the reference target without HMAC
provisioning. Reuse the existing coordinator, ESP-IDF Wi-Fi/mDNS/SNTP/HTTP adapters, bootstrap projection,
history service, and generated Web assets; no new protocol or reusable infrastructure is justified.

Acceptance: the ordinary build enables the existing connected graph with plaintext project NVS and an
explicit no-protection status; an unconfigured target starts `Enenra-XXXXXX` with the volatile locally
displayed WPA2 passphrase; captive URI/direct address serves Status, Settings, and Diagnostics with live
station/history data; credentials never appear in logs or read APIs; local monitoring continues; focused
host checks, quick gate, target build/flash, and captive smoke test pass. Web mutations, HMAC provisioning,
RTC, MQTT, weather, and `DIAG-010` remain out of scope.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by owner acceptance of `Q-HW-005` and `Q-HW-008`. The eventual task must fix a common safe bus
timing/clock-stretch profile, 3.3 V pull-up responsibility, bounded ESP-IDF bus recovery, and proportionate
populated-bus evidence without treating one breadboard pull-up combination as a production constant.

## Local-model task packet template

Give a model exactly one packet at a time:

```markdown
# Task <stable ID>: <short outcome>

Status: ready
Requirements: <SRS IDs>
Depends on: <completed task IDs>
Blocked by: none

## Objective
<one observable outcome>

## In scope
- <bounded change>

## Out of scope
- <adjacent work that must not be added>

## Required context
- <specific files, sections, and requirement/question/decision IDs>

## Constraints
- <hardware, memory, interface, and compatibility constraints>

## Existing-component assessment
- <strongest candidates and exact reviewed sources/versions, or why this task is exempt>
- <use/adapt/reject result and material fitness reason>

## Acceptance checks
1. <observable or automated check>

## Expected handoff
- Changed files
- Commands/checks run and results
- Assumptions or unresolved questions
- Risks and exact recommended next task
```

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
