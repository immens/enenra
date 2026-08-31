# Delivery plan

Last updated: 2026-08-31

Plan status: no code task is active; the guarded SGP30 image is ready for independent owner-run observation.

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
| CORE-AFFINITY-01 | `pending` | Explicitly place the lifetime station/main task on CPU1 while retaining the ESP-IDF Wi-Fi task on CPU0; add no project/per-sensor tasks, leave other ESP-IDF service affinities at their pinned upstream defaults unless evidence requires a change, and verify the connected target under representative concurrent load |
| FINAL-UI-DESIGN-TOKENS-01 | `pending` | Create the shared project-owned tokens and generated Web/Daisy/display outputs required by `DEC-164` |
| WEB-UI-TAILWIND-DAISY-01 | `pending` | After tokens, migrate Preact styling within `DEC-164`; use the repository Web UI/QA skills |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

## Pending task summary: `CORE-AFFINITY-01`

Requirements: ARCH-008; DRV-018; NET-001; DIAG-015; NFR-009, NFR-013, NFR-015

The maintained ESP32-S3 profile shall make the existing concurrency intent explicit: the lifetime
station/main task runs on CPU1 and remains the sole project scheduler for sensor acquisition,
maintenance, aggregation, evaluation, driver inputs, and presentation publication, while the ESP-IDF
Wi-Fi task remains on CPU0. The task shall not introduce another project task, a task per driver, a
runtime affinity layer, or a claimed per-core utilization percentage. HTTP, lwIP, MQTT, event-loop,
timer, and other ESP-IDF-owned services retain their pinned upstream affinity/default unless the pinned
ESP-IDF source or measured target evidence identifies a concrete conflict.

Acceptance shall confirm dual-core operation and the intended generated affinities, pass the ordinary
repository/target gates, and exercise the complete connected composition with sensors, Web traffic,
MQTT, and weather activity. Compare station-loop maximum pass/lateness and station/Web stack reserves
with an equivalent pre-change window; investigate a material regression instead of inventing a new
CPU-utilization target. The official implementation source is the pinned ESP-IDF Kconfig/startup and
FreeRTOS affinity facility; no external component or custom scheduler applies.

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
