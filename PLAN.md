# Delivery plan

Last updated: 2026-08-18

Plan status: requirements clarification in progress; repository scaffold complete

Break a phase into tasks only after resolving blocking `Q-*` questions and meeting its entry criteria.

## Status vocabulary

- `in_progress` — the current phase and, when decomposed, at most one current task inside it.
- `pending` — not started and not currently blocked by a known missing decision.
- `blocked` — cannot be safely started because a listed decision or dependency is missing.
- `complete` — deliverables and exit checks are satisfied.

## Phase plan

| Phase | Status | Outcome | Entry/exit gate |
|---|---|---|---|
| 0. Scaffold-enabling requirements baseline | `complete` | Approved PoC boundary, reference hardware, implementation policy, and decisions sufficient to create a non-hardware-specific scaffold | Toolchain, target, language, dependency, testability, and scope decisions recorded; remaining P0 questions gate affected feature tasks |
| 1. Repository and toolchain skeleton | `complete` | Pinned ESP-IDF v6.0.2 project, C++20 policy, component layout, board/profile configuration, dependency lock, and verified build/test commands | Native `idf.py` selected; clean reference build, host smoke test, formatting, static analysis, and documented commands verified |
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
| TOOL-DECISION-01 | `complete` | Select the canonical native ESP-IDF or equivalent PlatformIO frontend | Native ESP-IDF `idf.py` v6.0.2 selected; PlatformIO excluded from the first scaffold (`DEC-036`) |
| SCAFFOLD-01 | `complete` | Create and verify the native ESP-IDF project skeleton | ESP32-S3 target build, host smoke test, dependency manifest/lock, formatting/static checks, and exact commands documented; establishes foundations for `ARCH-003`, `ARCH-005`, `ARCH-010`, `ARCH-011`, `ARCH-013`, and `TEST-011` without claiming their product behavior is implemented |
| HW-CARRIER-01 | `complete` | Baseline the exact AI-S3/DevKitC-1-compatible carrier and identify safe GPIO/USB constraints | Carrier identity and source evidence recorded; proposed display/touch/I2C map documented without silently closing unresolved wiring choices |
| HW-DISPLAY-WIRING-01 | `complete` | Record a literal display-module-to-AI-S3 wiring table | Every ILI9488/XPT2046 module pin mapped to an AI-S3 header pin or an explicit no-connect instruction, with power caveats sourced |
| HW-BOARD-LABELS-01 | `complete` | Add the printed AI-S3 contact labels to the display wiring table | Each display connection identifies exactly which `3V3`, `5V`, `G`, or numeric contact marking to use; positional header numbering is excluded |
| REQ-ROUND-04 | `pending` | Confirm local UI, persistence, reliability, and PoC acceptance targets | Remaining PoC release and verification gates |
| PLAN-DETAIL-01 | `blocked` | Convert the next unblocked implementation phase into reviewed local-model task packets | Requires closure of the phase-specific P0 questions and an approved requirements baseline |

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
