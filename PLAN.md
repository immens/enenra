# Delivery plan

Last updated: 2026-08-21

Plan status: phase 7 implementation is in progress; `OUTPUT-RGB-01` is active.

See `docs/SRS.md` for requirements and `docs/archive/` for completed work.

## Phase plan

| Phase | Status | Outcome or gate |
|---|---|---|
| 0. Requirements baseline | `complete` | PoC scope, controller, implementation policy, and initial decisions recorded |
| 1. Repository/toolchain | `complete` | Pinned ESP-IDF scaffold and reproducible build/test workflow |
| 2. Sensor confidence | `complete` | SCD41 identity and CRC-checked hardware path |
| 3. Walking skeleton | `complete` | Sensor-to-canonical-to-evaluator vertical slice |
| 4. Core contracts | `complete` | Fixed-capacity driver, data, aggregation, evaluation, and input seams |
| 5. Final common I2C contract | `blocked` | Requires accepted `Q-HW-005`/`Q-HW-008` electrical, timing, and recovery package |
| 6. Maintained sensors | `complete` | SCD41, SCD30, BME280, SGP30, and SPS30 integrated and observed |
| 7. Settings/local presentation | `in_progress` | Inventory persistence complete; display/input and configuration work remain |
| 8. PoC system verification | `blocked` | Requires remaining PoC implementation plus final assembly evidence |

## Current work queue

| ID | Status | Outcome |
|---|---|---|
| OUTPUT-RGB-01 | `in_progress` | Verified on-board RGB mapping and optional complete-model subscriber |
| UX-CONTRACT-01 | `complete` | Role-oriented local presentation scenarios and cross-output semantic consistency |
| ENG-CONTEXT-01 | `complete` | Bounded human/AI documentation context with preserved history and traceability |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |
| PERSIST-INVENTORY-01 | `complete` | Transactional accepted inventory, reconciliation, partition profile, and target evidence |

Do not select a new implementation task merely because this queue is short. Check the relevant SRS IDs
and open `Q-*` items first.

## Active task packet: `OUTPUT-RGB-01`

Status: in progress

Requirements: UI-018 through UI-020, UI-025, UI-030, UI-031, UI-033; TEST-021

Blocked by: none

### Objective

Positively identify the reference board's on-board WS2812B data GPIO, then implement one optional,
fixed-storage RGB subscriber that consumes only complete `StationModel` generations and provides a
human-perceptible bounded two-breath startup/state indication.

### In scope

- A target probe that makes GPIO47 and GPIO48 visually distinguishable without touching sensor pins.
- The accepted board mapping and electrical observation in the hardware/decision records.
- A host-tested, presentation-only model-to-RGB semantic projection with guaranteed perceptible startup
  dwell, a directly indexed physical 8-bit curve, stable zero endpoints, and eased environmental-base
  transitions.
- A bounded ESP-IDF WS2812B adapter and build-time feature flag; no private task or dynamic allocation.
- Target build, flash, observation, size evidence, and documentation/traceability updates.

### Out of scope

- Display, touch, runtime settings registry, RTC, scheduled night mode, Web/MQTT, or a generic subscriber
  framework without a second implemented consumer.

### Acceptance checks

1. The actual LED responds on exactly one documented GPIO and the other candidate does not produce the
   probe pattern.
2. Host tests cover startup, environmental base, recovery, device/inventory/storage fault overlays, the
   one/two/three-error lifecycle boundary, and SPS30 `not_ready` behavior during its cleaning-length gap.
3. Disabling the positive RGB option removes its adapter/composition from the target source graph.
4. The enabled target builds, flashes, and shows the expected startup/current-model behavior.
5. Quick/full repository gates pass; theoretical resource bounds precede any size-sensitive measurement,
   and the profile gate reuses alternate-build evidence only under an unchanged composition fingerprint.

## Most recent completion

`UX-CONTRACT-01` distinguishes ordinary room viewing from technical maintenance, defines five primary
standalone journeys and progressive disclosure, preserves shared semantics across human-facing outputs,
and requires full-scale validation on the selected physical panel. No display/artwork or firmware behavior
was selected.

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
