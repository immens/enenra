# Delivery plan

Last updated: 2026-08-30

Plan status: `SGP30-TRANSIENT-NACK-01` is active; the station remains on the accepted overnight image
while the host-side protocol/timing fix is prepared.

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
| SGP30-TRANSIENT-NACK-01 | `in_progress` | Explain recurring SGP30 measurement NACKs and enforce every runtime-input command completion deadline |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |

## Active task: `SGP30-TRANSIENT-NACK-01`

Requirements: DRV-007, DRV-008, DRV-011, DRV-019; DRV-026 through DRV-034; SCD4X-002; SCD30-007;
SGP30-002, SGP30-005, SGP30-007; DIAG-019; TEST-018

Depends on: `DRIVER-INPUT-APPLICATION-01`; `SENSOR-AVAILABILITY-DIAGNOSTICS-01`

Objective: explain the 73 retained SGP30 measurement NACKs observed over 12 h 6 min and remove any project-owned
command-timing violation without hiding a remaining physical or transport failure.

Scope: preserve the running target unchanged; compare the pinned official SGP30/SCD4x/SCD30 command durations with
all three runtime-input paths; enforce required post-command quiet time through each driver's existing non-blocking
deadline; distinguish failed measurement command writes from response reads in retained common diagnostics; add fake-bus
regressions and update the driver contract; provide one read-only host capture/monitor/compare utility for the current
24-hour, post-fix, and final soak evidence. The utility receives its target URL, duration, interval, and output path
explicitly, stores no deployment identity, uses monotonic host scheduling and Python's standard library, and writes
crash-tolerant JSON lines: compact samples plus complete endpoint checkpoints at the
start, end, and device error/state changes. Routine terminal output remains bounded. Do not add retries, blocking target
sleeps, persistent target history, a private task, or another generic command-state framework. Do not flash until the
current 24-hour comparison snapshot is captured.

Existing-component assessment: use the already pinned Sensirion implementations as protocol/timing authority. The
Espressif Component Registry has no official Espressif SGP30 component; the visible `chiehmin/sgp30` and
`pedrominatel/sgp30` packages are third-party wrappers and do not replace the project contract or official upstream.
Keep ESP-IDF v6.0.2 `i2c_master` as the target transport; its `ESP_ERR_INVALID_RESPONSE` reports a transaction NACK but
cannot identify whether the project invoked a write or read unless that bounded operation is retained above the adapter.
The helper is project-only orchestration over private HTTP contracts; a network/data-analysis dependency would increase
its portability and maintenance cost.

Acceptance: SGP30 waits the official 10 ms after a physically applied humidity word before any measurement command;
SCD4x waits the official 1 ms after a physically applied pressure word before another command; SCD30's existing 10 ms
deadline remains covered; unchanged inputs add no delay; command-write and response-read transport failures remain
separately observable without increasing the fixed common error size; a host-only command captures the bounded station,
platform, driver-input, and significant-event endpoints, monitors at a bounded caller-selected cadence/duration without
retaining the target URL, survives interruption as valid JSON lines, and compares
independent boot-lifetime error rates without claiming two snapshots belong to the same boot; synthetic regressions cover
extraction, malformed input, monitoring records, and comparison; host regressions and the complete repository gate pass.
Target validation starts only after the current comparison run is recorded.

Host result: the deadline and I/O-operation contract is implemented, its fake-bus regressions pass, the Web enum has
explicit human labels, and the complete gate passes. The reproducible capture/monitor/compare helper, its Python
regressions, concise gate integration, and public issue-report flow are complete. Target validation remains deliberately
pending the 24-hour snapshot.

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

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
- Official Espressif check (mandatory for applicable ESP32 work): <Component Registry and pinned ESP-IDF
  candidates with exact reviewed sources/versions, or why no official facility applies>
- Other candidates: <manufacturer/upstream/third-party candidates when warranted>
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
