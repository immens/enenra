# Delivery plan

Last updated: 2026-08-18

Plan status: requirements baseline in progress

Break a phase into tasks only after resolving blocking `Q-*` questions and meeting its entry criteria.

## Status vocabulary

- `in_progress` — the single current phase or task.
- `pending` — not started and not currently blocked by a known missing decision.
- `blocked` — cannot be safely started because a listed decision or dependency is missing.
- `complete` — deliverables and exit checks are satisfied.

## Phase plan

| Phase | Status | Outcome | Entry/exit gate |
|---|---|---|---|
| 0. PoC requirements baseline | `in_progress` | Approved PoC boundary, hardware assumptions, data/UI contracts, and measurable acceptance criteria | Close implementation-blocking P0 questions; update SRS/decisions; approve a versioned baseline |
| 1. Repository and toolchain skeleton | `blocked` | Pinned ESP-IDF v6.0.2 project, C++20 policy, component layout, board/profile configuration, dependency lock, and verified build/test commands | Resolve `Q-TOOL-001`; approve the sufficient PoC subset; clean reference build and documented commands |
| 2. Display/input confidence spike | `blocked` | ILI9488 and XPT2046 initialization, orientation/calibration path, touch events, and measured buffer/render behavior on the real module | GPIO/profile selections recorded; full-frame, strip-buffer, and dirty-region evidence reviewed |
| 3. SCD41 walking skeleton | `blocked` | Positive probe through acquisition, raw/canonical contracts, minimal evaluator result, diagnostics, and local presentation | Required SCD41 timing/quality and minimal screen contract approved; host and target checks pass |
| 4. Core-contract consolidation | `blocked` | Reusable capability, metric, quality, registry, aggregator, evaluator, configuration, and event contracts extracted from the working slice | Data/quality/source-selection contracts approved; deterministic host tests pass |
| 5. I2C discovery and recovery | `blocked` | Serialized I2C HAL, safe probing, inventory, mismatch reporting, and bounded recovery paths | Board bus topology and discovery/acceptance behavior approved; fake-bus and hardware tests pass |
| 6. Remaining sensor drivers | `blocked` | SCD30, SPS30, SGP30, and positively identified BME280/BMP280 support | Per-device contracts approved; driver conformance and selected hardware tests pass |
| 7. Evaluators and local UI completion | `blocked` | Baselined assessment rules, device/data states, domain cards, navigation, settings, and maintenance confirmations | Metric catalog and UI/AQI rules approved; deterministic and target interaction tests pass |
| 8. PoC system verification | `blocked` | Requirement traceability, hardware acceptance evidence, recovery checks, and reproducible PoC artifacts/documentation | All PoC-scoped requirements verified or explicitly waived; sign-off recorded |

Phases express dependency order, not a requirement to merge one enormous phase at a time. Post-PoC connectivity, external services, battery, and OTA candidates are intentionally absent and remain in `docs/ROADMAP.md` until promoted into a later SRS baseline.

## Current work queue

| ID | Status | Task | Output |
|---|---|---|---|
| REQ-ROUND-01 | `complete` | Confirm project model, PoC boundary, and sensor-support strategy | Open-source DIY scope and standalone PoC recorded in the current SRS and decision log |
| REQ-ROUND-02 | `complete` | Confirm board, temporary display/touch, I2C topology, USB, configuration surface, and enclosure assumptions | ESP32-S3-WROOM-1-N16R8 / IDF 6.0.2 / ILI9488 / XPT2046 reference and PoC hardware profile recorded |
| ENG-BASELINE-01 | `complete` | Accept a PoC-only SRS, separate roadmap, walking-skeleton delivery, host-testable core, bounded runtime state, and established GUI stack | Engineering direction recorded in `docs/ENGINEERING_BASELINE.md`; plan reordered around display/touch and SCD41 feedback |
| SENSOR-MATRIX-01 | `complete` | Record the physical sensor set | SCD41, SCD30, SPS30, SGP30, and a chip-ID-resolved BME280/BMP280-family breakout recorded in SRS and hardware profile |
| REQ-ROUND-03 | `in_progress` | Confirm sensor behaviors, capability catalog, quality model, and AQI/comfort semantics | Versioned data contract and testable evaluator rules |
| TOOL-DECISION-01 | `blocked` | Select the canonical native ESP-IDF or equivalent PlatformIO frontend | Owner answer to `Q-TOOL-001`; exact reproducible commands are proven during Phase 1 |
| REQ-ROUND-04 | `pending` | Confirm local UI, persistence, reliability, and PoC acceptance targets | Remaining PoC release and verification gates |
| PLAN-DETAIL-01 | `blocked` | Convert Phase 1 into reviewed local-model task packets | Requires sufficient P0 closure and an approved requirements baseline |

## Local-model task packet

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
- <specific files and sections to read>

## Constraints
- <hardware, memory, interface, and compatibility constraints>

## Acceptance checks
1. <observable or automated check>

## Expected handoff
- Changed files
- Commands/checks run and their results
- Assumptions or unresolved questions
- Risks and exact recommended next task
```

## Task completion rule

A coding task is complete only when its implementation, tests, requirement links, relevant documentation, and `STATUS.md` handoff agree. Passing compilation alone is not completion. If a local model makes an assumption that is not in the packet or normative docs, treat the output as incomplete until the assumption is approved or removed.
