# Delivery plan

Last updated: 2026-10-23

Plan status: `REQ-WEATHER-PROVIDERS-01` is complete; weather implementation is queued below.
No implementation packet is active. Target operations require an explicit owner command.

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
| DEPENDENCY-REVIEW-02 | P1 prerequisite | `queued: overdue` | Review due 2026-10-05 under DEC-180 before weather production changes; retain/update/defer exact pins |
| WEATHER-CONTRACT-01 | P1 weather | `queued: after dependency review` | Normalize Open-Meteo records, capabilities, periods and all consumers |
| WEATHER-SELECTION-01 | P1 weather | `queued: after contract` | Provider/secret settings, shared worker, policy and atomic switching |
| WEATHER-WEATHERAPI-01 | P1 weather | `queued: after selection` | WeatherAPI.com adapter, partial fields, probability and retention mapping |
| WEATHER-YANDEX-01 | P1 weather | `queued: after selection` | Yandex Smart Home adapter, limited capabilities, key and request policy |
| WEATHER-CONFORMANCE-01 | P1 weather acceptance | `queued: after three adapters` | Common conformance, resource and separately recorded live/target evidence |
| RUNTIME-FAULTS-01 | P1 runtime correctness | `target partial; weather externally blocked` | BME280, Web history, and SCD30 passed the bounded target smoke test; weather failure handling passed but success awaits provider reachability |
| FINAL-DISPLAY-BRINGUP-01 | P1 hardware/UI gate | `verified: hardware; UI deferred` | LCD, touch, and read-only microSD pass; final rendering/runtime/resources remain future work |
| FINAL-DISPLAY-UI-01 | P1 local UI | `paused: physical review` | Validate portrait summary readability, touch, states, and sustained resources |
| SFA40-DRIVER-01 | P1 connected hardware | `target verified; soak pending` | CRC identity and live HCHO pass; observe SFA40 and BME280 together on external power |
| AUDIT-EVIDENCE-HYGIENE-01 | P3 publication gate | `queued: before sharing` | Sanitize imported environment identifiers/local paths in publication copies |
| RTC-DS3231-01 | Hardware gate | `blocked: hardware` | Bring up DS3231-family RTC without making monitoring depend on it |
| REQ-I2C-01 | Hardware gate | `blocked: final populated buses` | Final electrical, timing and recovery contract for both buses |
| FINAL-ASSEMBLY-72H-01 | Acceptance gate | `blocked: final assembly` | Mandatory uninterrupted run on the exact completed hardware profile |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

The [audit disposition](docs/audits/AUDIT_TRIAGE_2026-09-05.md) owns prior finding-to-task mapping.
Release protections remain required under `SEC-003`/`Q-SEC-003`; review does not authorize blanket upgrades.

At task selection, consult the [dependency checkpoint](docs/audits/README.md); `DEC-180` schedules routine review
and small update batches without network-dependent normal builds. The completed
[25-hour soak](docs/archive/CURRENT_HARDWARE_SOAK_25H_2026-09-04.md) remains baseline evidence, not a fault-bound proof.

## Current task transition

`REQ-WEATHER-PROVIDERS-01` is complete; scope, checks and handoff are in the
[completed packet](docs/archive/WEATHER_PROVIDER_REQUIREMENTS_2026-10-23.md). Next select
`DEPENDENCY-REVIEW-02`, then `WEATHER-CONTRACT-01`. Yandex operational-retention interpretation is a
publication review item under `WTHR-012`, not an adapter-development blocker.

`REQ-HCHO-ASSESSMENT-01` is complete and archived in
[`HCHO_ASSESSMENT_2026-09-25.md`](docs/archive/HCHO_ASSESSMENT_2026-09-25.md). Its target image has not been
flashed; target observation is a separate owner-commanded step because the deliberate configuration-schema break
requires clean project configuration and network setup.

The weather slice order, dependencies, SRS mapping and observable acceptance are in
[the provider contract note](docs/research/WEATHER_PROVIDER_CONTRACT.md). Activate only one bounded slice
at a time; protocol admission and component assessment precede implementation. Exact per-provider live
acceptance depends on owner-supplied credentials and target connectivity, not on host fixtures alone.

### SFA40-DRIVER-01 — target verified; soak pending

- Connected HCHO and inventory bring-up passed; long-run stability and accuracy remain unverified. Continue
  the joint external-power observation after the corrected runtime image is target-verified. Detailed scope, component
  assessment, resource estimate, checks, and target evidence are in the
  [archived packet](docs/archive/SFA40_DRIVER_PACKET_2026-09-16.md).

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

## Task packet template

When activating a slice, replace its queue state and add one bounded packet with:

- ID, scope/non-goals, SRS IDs, dependencies and blocking questions.
- Exact source/component assessment with `use`/`adapt`/`reject` before infrastructure code.
- MCU cost estimate, ownership and affected contracts/files.
- Observable acceptance, focused checks and required handoff gate.
- Outcome, unresolved risks, evidence and exact next action; archive on completion.
