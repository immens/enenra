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

`UX-CONTRACT-01` is complete. SRS v0.51 now separates the ordinary room viewer from the technical
owner/maintainer, fixes five standalone user journeys and progressive disclosure, and requires consistent
meaning across human-facing outputs while allowing modality-specific rendering. Final display acceptance
must exercise those journeys full-scale on the selected physical panel; controller, layout, palette, icons,
typography, enclosure, and visual identity remain unselected.

`OUTPUT-RGB-01` is owner-accepted for the current PoC. Its fixed-table two-breath startup, direct base and
overlay transitions, calm recovery/fault cadence, GPIO48 mapping, and bounded transport remain subject to
continued observation; a concrete visual or correlated lifecycle defect may reopen a focused correction.

`ENG-CODE-STRUCTURE-01` is complete. `firmware/` now owns the self-contained ESP-IDF project, drivers,
components, profiles, and host tests while root workflow commands remain stable. Existing component
boundaries were retained; private application ownership is explicit under `main/station`, `main/platform`,
and `main/diagnostics`. The fixed target profile, ESP-IDF I2C adapter, and immutable RGB timing tables were
extracted from mixed-concern translation units without adding a task, allocation, virtual seam, or runtime
dependency. Empty future hardware/PCB/enclosure directories were deliberately not created before they own
maintained artifacts.

`HW-I2C-ROLES-01` is complete. The maintained target explicitly assigns I2C0 to the verified GPIO5/GPIO6
sensor bus and reserves equivalent controller I2C1 for a physically separate local-system bus. Endpoint
profiles own speed; I2C1 remains uninstantiated until selected hardware defines its GPIO and electrical
profile.

## Current verified baseline

- Canonical toolchain: native ESP-IDF v6.0.2, target `esp32s3`, C++20 without exceptions or RTTI.
- Reference controller: ESP32-S3-WROOM-1-N16R8 on the AI-S3/DevKitC-1-compatible carrier.
- Maintained sensors: SCD41, SCD30, BME280, SGP30, and SPS30 on the current GPIO5/GPIO6 bench bus.
- Host suite: sixteen CTest executables with normal and ASan/UBSan profiles.
- Target composition: five providers, five instances, six endpoints, 21 sources, and three driver inputs.
- Current physical-table RGB image: 276,032 bytes, 480 bytes smaller than the preceding fixed-point
  candidate; both 4 MiB app slots remain approximately 93% free. The preceding candidate's separate
  five-sensor/no-RGB attribution measured 25,968 bytes of linked closure, 539 bytes of static data/BSS,
  and 4,697 bytes of executable DIRAM; no new no-RGB variant was built merely to refresh that historical
  component-only comparison.
- Ordinary INFO, focused compile-time DEBUG tag sets, and the 576000 UART/monitor profile are verified.
- `./tools/check.sh quick` and `./tools/check.sh full` passed for the completed persistence slice.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on `Q-HW-005`/`Q-HW-008`; working endpoint profiles are evidence, not the
  final common electrical/timing/recovery contract.
- Display/input hardware and runtime remain unselected. The storage-recovery/rescan UI adapter therefore
  remains deferred even though its backend contracts exist.
- The exact enabled runtime-setting registry remains open under `Q-CFG-002`.
- RTC hardware/integration remains open under `Q-HW-014`; this task selects only its I2C controller role.
- Release still requires the accepted resource reserves, final actual-assembly checks, and 72-hour run.

## Current validation

- `OUTPUT-RGB-01`: GPIO48 probe, host projection tests, quick gate, clean default/no-sensors builds, flash,
  partition restoration, and serial observation pass. Physical removal of SGP30 demonstrated the intended
  cyan-recovery to double-magenta accepted-device-fault progression while retaining the amber base, but
  the former rapid repetition looked too urgent and 35% master scaling worsened the visible steps. The
  preceding two-breath curve, 1.2-second direct base transition, 400 ms direct overlay edges, 30-/60-second
  repeat periods, serialized timelines, and 100% profile were retained while temporal quantization was
  replaced. The new directly indexed physical-table candidate is flashed. UART confirmed
  `brightness_percent=100`, valid inventory generation 1, 5/5 devices present, and ordinary initialization
  without an acquisition/recovery error during the bounded observation.
- `./tools/check.sh full` passes all 16 normal and ASan/UBSan host executables, Clang-Tidy, formatting,
  embedded/integration/context policy, and freshly fingerprinted default/no-sensors target profiles. The
  current default image is 276,128 bytes. A second profile-gate run reused the matching no-sensors graph,
  built only default incrementally, and identified the paired attribution as cached.
- `ENG-CONTEXT-01`: the four live operating files total 2,967 words versus 21,697 words in their archived
  snapshots, an 86.3% reduction. `./tools/check-context.sh` passes its 5,000-word combined budget.
- `./tools/check.sh quick` passes all 16 host executables, the five-driver integration contract,
  formatting, embedded/context policy, shell syntax, and patch-whitespace checks.
- `UX-CONTRACT-01`: SRS/decision/open-question/architecture/memory consistency was reviewed; the quick gate
  and the 5,000-word live-context budget pass. This documentation-only slice changed no firmware or target
  composition and therefore did not require a target build or flash.
- `ENG-CODE-STRUCTURE-01`: `./tools/check.sh full` passes after the move, including all 16 normal and
  ASan/UBSan host executables, formatting, embedded/integration/context policy, Clang-Tidy, and fresh
  default/no-sensors target graphs. The derived default capacities remain 5 providers, 5 instances,
  6 endpoints, 21 sources, 3 inputs, and 5 accepted-inventory devices. The default image is 276,032 bytes;
  the no-sensors image is 134,368 bytes. The default INFO image was later flashed.
- Focused normal host tests pass after replacing the RGB quantizer. They verify monotonic/stable-zero
  startup samples, that one or two acquisition errors do not trigger cyan and only `degraded` lifecycle
  does, and that ten consecutive SPS30 `not_ready` polls leave the operational state and error count
  unchanged. The observed transient cyan was not captured with correlated logs, so its originating driver
  and trigger remain unknown rather than being attributed to SPS30 automatic cleaning.
- `HW-I2C-ROLES-01`: the full gate rebuilt both maintained profiles and passes. The 276,192-byte default
  image was flashed; startup reported sensor controller 0 on GPIO5/GPIO6, loaded inventory generation 1,
  reconciled 5/5 identities, and produced successful acquisition from every driver. BME280, SCD41,
  SGP30, and SPS30 reached `operational`; SCD30 remained in its expected 120-second initialization gate.
  No I2C, acquisition, recovery, inventory, watchdog, or reboot error occurred in about 41 seconds.

## Exact next action

Select the next bounded phase-7 item only after checking its normative SRS IDs and open questions. The
local-system I2C implementation remains blocked on concrete hardware choices under `Q-HW-014`; the final
sensor-bus electrical/recovery contract remains blocked on `Q-HW-005` and `Q-HW-008`.
