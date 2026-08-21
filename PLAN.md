# Delivery plan

Last updated: 2026-08-21

Plan status: phase 7 implementation is in progress; no task is active.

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
| ENG-CODE-STRUCTURE-01 | `complete` | Firmware-owned monorepo subtree and lower-context source organization |
| OUTPUT-RGB-01 | `complete` | Verified on-board RGB mapping and optional complete-model subscriber; later observations reopen defects only |
| HW-I2C-ROLES-01 | `complete` | Separate sensor and local-system I2C controller roles in the reference profile |
| UX-CONTRACT-01 | `complete` | Role-oriented local presentation scenarios and cross-output semantic consistency |
| ENG-CONTEXT-01 | `complete` | Bounded human/AI documentation context with preserved history and traceability |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |
| PERSIST-INVENTORY-01 | `complete` | Transactional accepted inventory, reconciliation, partition profile, and target evidence |

Do not select a new implementation task merely because this queue is short. Check the relevant SRS IDs
and open `Q-*` items first.

## Most recent completion

`HW-I2C-ROLES-01` assigns the ESP32-S3's equivalent general-purpose I2C controllers by fault domain:
I2C0 owns the verified GPIO5/GPIO6 environmental-sensor bus, while I2C1 is reserved for a physically
separate local-system bus. Endpoint handles, not controller numbers, own clock rates. The target adapter
now receives an explicit fixed hardware profile; no empty I2C1 instance, GPIO assignment, storage, or
runtime work was added before selected local hardware requires it. Full gates and the populated target
observation passed.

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
