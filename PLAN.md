# Delivery plan

Last updated: 2026-08-23

Plan status: the first runtime-configuration vertical slice is complete.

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

## Latest completion: `CFG-REGISTRY-01`

Status: complete

Requirements: ARCH-009, ARCH-023; CFG-001 through CFG-005, CFG-009, CFG-010, CFG-012;
STORE-002, STORE-003, STORE-006, STORE-008; UI-025, UI-031

Depends on: `OUTPUT-RGB-01`, `PERSIST-INVENTORY-01`, `REQ-CONNECTED-01`

Blocked by: none.

### Objective

Implement the first concrete presentation-independent runtime setting from registry descriptor through
validation, power-loss-tolerant project storage, live application, and RGB output.

### Acceptance checks

1. The enabled RGB component contributes one ordinary, non-secret, live setting named
   `indicator.brightness_level` with values `off`, `dim`, `normal`, `bright`; the bench default is
   `bright`, and disabling RGB removes the descriptor and capacity contribution.
2. Stored runtime values override the product-profile default; validation, explicit updates, failure
   rollback, version/CRC handling, and storage diagnostics are deterministic and host-tested.
3. RGB levels select calibrated physical palettes/curves before interpolation and quantize each emitted
   channel once; `bright` is physically identical to the accepted current 100-percent bench behavior.
4. Quick/full repository gates pass; any target-only acceptance boundary and exact resource delta are
   recorded without implementing Web, local settings UI, evaluator overrides, or network services.

Result: one fixed-capacity registry, validated service, versioned CRC codec, and project-NVS repository
now carry the optional RGB setting `indicator.brightness_level`. Its exact values are `off`, `dim`,
`normal`, and `bright`; each non-zero level selects a separately calibrated physical palette before
interpolation, so no percentage post-scaling or extra hot-loop quantization remains. Defaults persist on
first boot, stored values win on later boots, writes roll back on persistence failure, and corrupt or
incompatible storage yields explicit safe defaults without overwriting evidence. Host gates, paired build
profiles, and a two-boot target test pass; disabling RGB removes the setting and its dependency closure.

## Earlier completion: `SYSTEM-CONTROL-01`

Requirements: DISC-007, DISC-009 through DISC-019, LIFE-006, LIFE-007, CFG-006, STORE-002, STORE-003,
STORE-006 through STORE-008, TEST-014, TEST-021, TEST-022

Result: one allocation-free core control object owns a bounded RAM proposal and typed state/results while
the existing station task remains the only I2C/NVS/restart executor. Explicit rescan uses all compiled
providers, withholds authority until an A/B commit is accepted and verified, and restores a coherent
topology through restart after accept, reject, unchanged discovery, or failure. Typed confirmation gates
project-partition factory reset. No command UI, generic command bus, additional RTOS task, hot-plug scan,
or live topology-reconfiguration framework was added.

Acceptance evidence:

1. Rescan quiesces acquisition, exposes all compiled providers, retains a bounded proposal, and cannot
   change canonical authority before explicit acceptance.
2. Reject/abandon preserves the accepted inventory and restores the previous runtime topology; accept
   atomically commits the complete proposal before rebuilding the runtime topology.
3. Confirmed factory reset erases only the project-owned application domain and requests restart; an
   unconfirmed request performs no write, a failed inventory commit preserves the previous authority, and
   an erase failure is reported without claiming that storage was reset.
4. Deterministic host/fake tests, normal/sanitized suites, Clang-Tidy, quick/full gates, fresh default and
   no-sensors profiles, maintained build, flash, and normal-startup hardware smoke test pass. The fresh
   default image is 292,176 bytes (+3,200); no-sensors remains 134,368 bytes.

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
