# Delivery plan

Last updated: 2026-09-02

Plan status: `SHT4X-DRIVER-01` is complete; `SGP41-DRIVER-01` is the next active requirements/reference task.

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
| 6. Maintained sensors | `complete` | SCD41, SCD30, SHT4x, BME280, SGP30, and SPS30 integrated and observed |
| 7. Settings/presentation/connected foundation | `in_progress` | Inventory foundation complete; configuration, diagnostics, network, Web, and final local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Status | Outcome |
|---|---|---|
| SGP41-DRIVER-01 | `in_progress` | Define the accepted SGP41/Sensirion-algorithm contract and official dependency boundary, then promote the connected device with declared temperature/humidity inputs, lifecycle/conditioning and volatile algorithm-state semantics, explicit source capabilities, and a deliberate SGP30 replacement/coexistence decision |
| VEML7700-LIGHT-01 | `pending` | Add the connected VEML7700 as a build-selected local-system I2C1 peripheral with positive identity/communication evidence and bounded diagnostics; keep illuminance outside environmental inventory, canonical metrics, and assessment, then consume it only through an explicit presentation/automatic-brightness policy |
| CORE-AFFINITY-01 | `pending` | Explicitly place the lifetime station/main task on CPU1 while retaining the ESP-IDF Wi-Fi task on CPU0; add no project/per-sensor tasks, leave other ESP-IDF service affinities at their pinned upstream defaults unless evidence requires a change, and verify the connected target under representative concurrent load |
| CO2-ASC-POLICY-01 | `pending` | Define one fixed per-family ASC policy for SCD30 and SCD4x, retain readable ASC state in diagnostics, and verify initialization/restart behavior without adding FRC, a field-calibration wizard, owner calibration controls, or a metrological accuracy claim |
| FINAL-UI-DESIGN-TOKENS-01 | `pending` | Create the shared project-owned tokens and generated Web/Daisy/display outputs required by `DEC-164` |
| WEB-UI-TAILWIND-DAISY-01 | `pending` | After tokens, migrate Preact styling within `DEC-164`; use the repository Web UI/QA skills |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

## Active task packet: `SGP41-DRIVER-01`

Entry question: promote the connected SGP41 through `Q-SENS-FUT-001`. Existing common contracts include DRV-001
through DRV-037, DATA-001 through DATA-031, MEAS-001 through MEAS-013, and HW-010 through HW-015, but the
SGP41-family product contract is not yet normative.

First acceptance boundary: inspect the exact pinned ESP-IDF sources/examples, official Espressif Component Registry,
Sensirion SGP4x reference implementation, and official VOC/NOx Gas Index algorithms before production code. Resolve
family identity, raw-signal versus derived-index capabilities, conditioning/cadence, temperature/humidity input
semantics, volatile algorithm-state behavior, and SGP30 coexistence/replacement in the SRS/decision record. Only then
define bounded host, build-exclusion, target-identity, measurement, recovery, and downstream-presentation checks.

Existing-component assessment and MCU/dependency estimate: pending as the first bounded work in this task; no SGP41
production implementation is authorized until they and the normative behavior above are recorded.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
