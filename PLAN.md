# Delivery plan

Last updated: 2026-09-03

Plan status: `VEML7700-LIGHT-01` complete; `CORE-AFFINITY-01` next.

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

| ID | Status | Outcome |
|---|---|---|
| CORE-AFFINITY-01 | `pending` | Explicitly place the lifetime station/main task on CPU1 while retaining the ESP-IDF Wi-Fi task on CPU0; add no project/per-sensor tasks, leave other ESP-IDF service affinities at their pinned upstream defaults unless evidence requires a change, and verify the connected target under representative concurrent load |
| CO2-ASC-POLICY-01 | `pending` | Define one fixed per-family ASC policy for SCD30 and SCD4x, retain readable ASC state in diagnostics, and verify initialization/restart behavior without adding FRC, a field-calibration wizard, owner calibration controls, or a metrological accuracy claim |
| FINAL-UI-DESIGN-TOKENS-01 | `pending` | Create the shared project-owned tokens and generated Web/Daisy/display outputs required by `DEC-164` |
| WEB-UI-TAILWIND-DAISY-01 | `pending` | After tokens, migrate Preact styling within `DEC-164`; use the repository Web UI/QA skills |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

## Task transition

No task is in progress. Prepare the bounded `CORE-AFFINITY-01` packet before implementation.
The completed [VEML7700 packet](docs/archive/VEML7700_LIGHT_01_2026-09-03.md) and
[SGP41 packet](docs/archive/SGP41_DRIVER_01_2026-09-03.md) retain dependency decisions and acceptance evidence.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
