# Delivery plan

Last updated: 2026-08-22

Plan status: phase 7 implementation is in progress; no implementation packet is active.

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

## Most recent completion: `OUTPUT-SSD1306-WIDTH-01`

Requirements: UI-034 through UI-036, TEST-021

Objective: use the 25 fixed-width cells of the pinned 5x7 font without changing upstream contracts or
information hierarchy.

Acceptance evidence:

1. Every row contains 25 ASCII characters (125 of 128 pixels); target initialization verifies the
   five-pixel font advance.
2. Header/device health and metric quality remain right-aligned; the row-2 static/marquee viewport expands
   to 25 characters while timing and all semantic meanings remain unchanged.
3. Focused host tests, quick gate, target build, flash, and physical startup/render observation pass.

## Previous completion: `SPS30-RANGE-QUALITY-01`

Requirements: DRV-003, DRV-019, DRV-024, DRV-036, SPS30-003 through SPS30-005, DATA-002,
DATA-006, DIAG-004, DIAG-016

Objective: distinguish SPS30 protocol/plausibility failures from finite non-negative values outside the
manufacturer-guaranteed measurement range, preserving the latter unchanged as degraded metrics without
entering acquisition recovery.

Result: the common contract now separates a capability's hard semantic domain from a producer's accuracy
qualification. SPS30 preserves finite non-negative output unchanged; mass values at or above 1000 ug/m3
and number values at or above 3000 #/cm3 become `degraded/accuracy_not_guaranteed`, produce a bounded
diagnostic warning, and do not trigger acquisition recovery. Hard protocol/plausibility failures retain
the previous rejection path. Aggregation preserves producer quality and evaluation still consumes the
numeric value. All 17 host tests, sanitizers, Clang-Tidy, quick/full gates, and fresh default/no-sensors
ESP32-S3 builds pass; no persistence, dynamic allocation, or sensor-specific upper-layer branch was added.
The 319,920-byte current bench image was then flashed through native USB. A bounded run observed real
SPS30 outputs above both thresholds being preserved with the new degraded reason while the driver remained
`operational`, `last_error=ok`, `consecutive_errors=0`, and recovery-free.

## Most recent completion: `HW-SCD4X-VERIFY-01`

Requirements: SCD4X-001 through SCD4X-003, LIFE-008, STORE-001 through STORE-004, TEST-002

Objective: flash the already gated default target, confirm the expected five-device physical composition,
erase only the project-owned `aqi_data` partition, enroll the renamed `scd4x`/`bme280_bmp280`
identities, and verify a subsequent valid reload/reconciliation plus successful measurement publication.

Acceptance evidence:

1. The native USB target flashes and boots without watchdog, storage, or bus-initialization failure.
2. Discovery positively identifies the physically expected SCD41, SCD30, BME280, SGP30, and SPS30 before
   an empty inventory is accepted.
3. Initial enrollment commits five devices; a controlled reset loads the committed generation and
   reconciles five matches with no missing, replaced, or new devices.
4. All five drivers reach their expected lifecycle path and publish measurements; no persistent
   acquisition/recovery loop occurs during the bounded observation.

Result: the 277,280-byte default image was flashed and verified through native USB. After erasing only
`aqi_data`, generation 1 enrolled SCD41, SCD30, BME280, SGP30, and SPS30 under their current identities.
A controlled reset loaded that generation and reconciled `matched=5`, `missing=0`, `replaced=0`, and
`additional=0`. All five drivers published during the greater-than-two-minute first run; the second run
again brought SCD41, BME280, SGP30, and SPS30 to `operational` within 46 seconds while SCD30 followed its
expected 120-second initialization path. Neither run produced an acquisition, recovery, storage,
watchdog, or reboot fault.

## Previous completion: `ENG-REFERENCE-AUDIT-01`

Requirements: ARCH-004, ARCH-006, ARCH-009, ARCH-011, SW-003, SW-006, TEST-002

All five maintained sensor drivers were compared with pinned official Sensirion/Bosch implementations;
no measurement-path mismatch was found. Every driver README now records the reviewed revision and scope,
and the integration analyzer requires that evidence. The vague `bosch_env` component is now the explicit
multi-product `bme280_bmp280` component. One allocation-free `scd4x` provider identifies
SCD40/SCD41/SCD42/SCD43 and selects exact identity, evidence, and source priority while retaining one
endpoint, driver instance, periodic state machine, and pressure-input path. SCD30 remains separate.

Acceptance evidence:

1. Each maintained driver has a recorded upstream repository/version or an explicit statement that no
   official implementation was found.
2. Command framing, CRC/compensation, ranges, timing, identity, status, and maintenance behavior are
   compared; every material difference is fixed or documented as intentional project policy.
3. `scd4x` positively identifies SCD40/SCD41/SCD42/SCD43, exposes the exact model and model-specific
   source profile through one common periodic state machine, and keeps unsupported model-only commands
   out of the current contract; the BME280/BMP280 component/provider name is unambiguous.
4. All 16 host tests, sanitizers, Clang-Tidy, integration/context checks, and both target profiles pass
   through `./tools/check.sh full`. The default image is 277,280 bytes; no-sensors is 134,368 bytes.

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
