# Project status

Last updated: 2026-08-21

Stage: phase 7 implementation

Active item: none

## Current outcome

The five-sensor headless station path and accepted-inventory persistence are implemented. The reference
AI-S3 target positively identifies SCD41, SCD30, BME280, SGP30, and SPS30; fixed-capacity orchestration
publishes complete `StationModel` generations with canonical metrics, derived/input feedback, evaluator
attention, and independent accepted-device health.

`PERSIST-INVENTORY-01` is complete. The maintained N16R8 partition table provides separate system and
project NVS, OTA metadata, reserved coredump space, and two 4 MiB OTA app slots. On the reference assembly,
first boot stored all five identities as generation 1; a reset loaded the valid 834-byte generation without
re-enrollment and reconciled 5/5 devices without mismatch.

`ENG-CONTEXT-01` is complete. The previous long-form plan, status, memory, agent contract, and SRS audit
are preserved under `docs/archive/`. Live working files now have separate owners, task-specific reading
routes, and a checked word budget. The active design documents remain flat because their small count and
cohesive cross-references do not justify deeper directories. No product or firmware behavior changed.

## Current verified baseline

- Canonical toolchain: native ESP-IDF v6.0.2, target `esp32s3`, C++20 without exceptions or RTTI.
- Reference controller: ESP32-S3-WROOM-1-N16R8 on the AI-S3/DevKitC-1-compatible carrier.
- Maintained sensors: SCD41, SCD30, BME280, SGP30, and SPS30 on the current GPIO5/GPIO6 bench bus.
- Host suite: fifteen CTest executables with normal and ASan/UBSan profiles.
- Target composition: five providers, five instances, six endpoints, 21 sources, and three driver inputs.
- Ordinary image before this documentation-only task: 250,528 bytes; target-composition static RAM:
  26,904 bytes; both 4 MiB app slots remain approximately 94% free.
- Ordinary INFO, focused compile-time DEBUG tag sets, and the 576000 UART/monitor profile are verified.
- `./tools/check.sh quick` and `./tools/check.sh full` passed for the completed persistence slice.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on `Q-HW-005`/`Q-HW-008`; working endpoint profiles are evidence, not the
  final common electrical/timing/recovery contract.
- Display/input hardware and runtime remain unselected. The storage-recovery/rescan UI adapter therefore
  remains deferred even though its backend contracts exist.
- The exact enabled runtime-setting registry remains open under `Q-CFG-002`.
- RTC hardware/integration remains open under `Q-HW-014`; monotonic runtime behavior does not depend on it.
- The final RGB GPIO mapping remains open under `Q-HW-013`.
- Release still requires the accepted resource reserves, final actual-assembly checks, and 72-hour run.

## Current validation

- `ENG-CONTEXT-01`: the four live operating files total 2,967 words versus 21,697 words in their archived
  snapshots, an 86.3% reduction. `./tools/check-context.sh` passes its 5,000-word combined budget.
- `./tools/check.sh quick` passes all 15 host executables, the five-driver integration contract,
  formatting, embedded/context policy, shell syntax, and patch-whitespace checks.
- A repository-wide local Markdown-link check and direct `git diff --check` pass. No target build or flash
  was needed for this documentation/workflow-only task.
- Last firmware observation: inventory generation 1 loaded and reconciled 5/5 after reset; no storage or
  inventory error observed.

## Exact next action

Ask the owner to select the next bounded phase-7 item. Do not begin display, settings, RTC, or I2C-contract
work by assumption.
