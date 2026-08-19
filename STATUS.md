# Project status

Last updated: 2026-08-19

Stage: core-contract consolidation; requirements refinement is next

Active item: none

## Current focus

`CORE-REGISTRY-01` is complete. Prepare `REQ-ROUND-04`, beginning with the unresolved accepted-inventory
workflow and the persistence/reliability decisions needed before inventory reconciliation can be
implemented. Full bus discovery/recovery, new sensors, and a common multi-driver scheduler remain later
tasks.

## Completed foundation

- Consolidated the fragmented requirements into the PoC-only `docs/SRS.md` with stable IDs and separated post-PoC candidates into `docs/ROADMAP.md`.
- Recorded the open-source personal/DIY scope, standalone behavior, available sensor set, reference controller, native USB path, and one non-hot-plug I2C topology.
- Fixed the toolchain to native ESP-IDF v6.0.2 and created a buildable ESP32-S3 C++20 scaffold with a host smoke test, dependency lock, formatting, and project-owned static analysis.
- Verified the AI-S3 native ESP32-S3 USB connector for flashing, monitoring, and ROM recovery; CH343P remains optional.
- Selected a sensor-first headless implementation order (`DEC-041`). The active project has no display/input component or runtime dependency; future presentation hardware is deferred.
- Recorded the sensor I2C board-profile contacts as SDA GPIO5 and SCL GPIO6. Electrical limits and recovery policy remain open.
- Verified the populated bus and SCD41 hardware path. Six addresses acknowledged; only the SCD41 at `0x62` has been positively identified so far, with serial `<sensor-serial>` and plausible CO2/temperature/humidity samples.
- Fixed the sensor-extension seam as `ISensorDriverProvider` plus `ISensorDriver`: safe matching/creation, lifecycle, capabilities, common scheduling, bounded acquisition, health, diagnostics, maintenance, shutdown, injected services, and reusable conformance tests. Upper layers may not branch on sensor model.
- Accepted the initial SCD41 product state machine: one-second readiness checks, five-second periodic updates, 120-second degraded warm-up after the first accepted frame, 15-second freshness, bounded 1/5/30-second recovery, failed-state five-minute re-probe, and no initial calibration/compensation writes.
- Baselined 16 measured capability IDs, including all SPS30 float outputs and distinct SGP30 TVOC/eCO2 semantics; capability metadata is separate from source-specific validation, freshness, performance evidence, and priority.
- Restored the original fixed source policy: one compiled `uint16` priority per capability, strict ordering, coarse 10000-scale tiers with insertion headroom, highest-priority eligible source, immediate fallback/reselection, no averaging/dynamic scoring/user priority, and no cross-driver compensation.
- Fixed discovery scope to startup or explicit rescan. The accepted inventory survives power loss; missing/failed accepted hardware remains visibly faulty even when canonical data falls back to another sensor.
- Accepted `indoor_attention_v1`: independent CO2/PM/TVOC/comfort conditions use `good` through `very_poor`, overall attention is the worst current enabled domain, and a deterministic dominant factor selects a typed action. There is no numeric indoor AQI or safety/compliance score.
- Fixed exact condition bands, a 300-bucket five-minute PM mean, 30-second worsening and 120-second recovery dwell with margins, bounded reboot-reset evaluator state, and explicit missing/degraded/partial quality propagation.
- Replaced the temporary SCD41 probe with a conforming `ISensorDriverProvider`/`ISensorDriver` implementation. It positively identifies the variant and serial, publishes stable capability/source descriptors, runs the accepted non-blocking lifecycle, preserves the last accepted metrics across failures, and exposes bounded diagnostics without calibration or persistent writes.
- Added project-owned measured/canonical/derived metric contracts, fixed-capacity source aggregation with priority/fallback/failback/provenance, and a reusable evaluator DAG that validates ownership and dependencies before deterministic execution.
- Implemented the CO2 and comfort portions of `indoor_attention_v1` behind `IEvaluator`, including exact thresholds, quality/reason propagation, hysteresis, dominant factor, typed action ID/text, and a presentation-neutral station snapshot.
- Kept long-lived station state and evaluator graph scratch space in fixed static storage after target testing exposed the ESP-IDF main task's 3584-byte stack limit. The steady-state path uses bounded containers and no recurring heap allocation.
- Accepted and enforced the embedded coding contract: project-owned production code is allocation-free, recursion/dynamic RTOS creation are prohibited, production headers use `.h` with file-level API documentation, private driver files live together under `drivers/`, and target compilation rejects VLAs and frames above 1024 bytes.
- Added `CONFIG_AQI_DRIVER_SCD41`, ESP-IDF `SRC_DIRS`, host `CONFIGURE_DEPENDS`, and a no-sensors compile profile. The paired check performs clean builds, excludes all SCD41 production sources from the disabled target graph, and reports image/component/object resource attribution without creating a parallel dependency graph.
- Renamed the optional component from `drivers/aqi_scd4x` to `drivers/scd4x` and shortened the boot log tag. Global `aqi` C++ namespaces, include paths, mandatory core names, and Kconfig symbols remain unchanged for collision avoidance.
- Switched maintained clean target profiles from `-Og` to `-Os`, disabled unused runtime per-tag log-level mutation, bounded the evaluator workspace by the capability catalog, and removed the caller-owned duplicate derived-metric buffer. The clean enabled image is now `0x2a330` (172,848 bytes) versus `0x208a0` (133,280 bytes) without sensors: a 39,568-byte dependency-closure delta, not a driver-size claim.
- The linked `scd4x` component contributes 7,666 bytes of code, 628 bytes of linked read-only data, and 11,352 bytes of static RAM. Within it, the reusable wire protocol plus runtime driver contribute 4,034 bytes of linked code and at most 704 bytes of pre-link read-only constants; target-only station composition contributes 3,632 bytes of code, at most 1,569 bytes of read-only constants, and owns all 11,352 bytes of that static RAM. Removing duplicate pipeline capacity saved 2,952 bytes of static RAM.
- Added the fixed-capacity `SensorProviderRegistry`: eight ordered non-owning entries, explicit duplicate/full/sealed statuses, endpoint-filtered serialized matching, failure isolation, and creation only after a positive match. SCD41 is statically owned by its enabled driver component and target startup no longer owns or invokes its concrete provider directly.

## Current blockers and boundaries

- The SRS is not baselined; remaining-sensor timing/maintenance/accuracy `Q-SENS-*` items block their own drivers or release evidence, not the completed SCD41 slice.
- Accepted-inventory persistence and the new/replaced-device acceptance workflow are not implemented; `Q-SENS-015` must be resolved before that behavior is completed.
- I2C pull-up ownership/effective resistance, final clock/timeout, and software recovery are not accepted yet (`Q-HW-005`, `Q-HW-008`).
- The fitted Bosch die has not been read by chip ID.
- Future display/input hardware and UI runtime are deliberately unselected.
- CI and a real-hardware acceptance matrix do not exist yet.

## Next actions

1. Start `REQ-ROUND-04` by resolving `Q-SENS-015` and the related configuration, persistence, and reliability questions.
2. Convert the accepted answers into a bounded inventory/reconciliation task packet before implementation.

## Validation record

- The clean host configure/build and CTest run passes 5/5 executables: core smoke, provider registry, aggregator/evaluator/attention pipeline, SCD4x wire protocol, and SCD41 provider/driver lifecycle.
- Tests cover empty/ordered/full/duplicate/sealed provider registration, endpoint filtering, serialized probe progress, failure/mismatch isolation, creation only after a positive match, real SCD41 registration, positive/mismatched device probing, CRC/range rejection, exact timing and recovery behavior, bounded outputs, unsupported maintenance, source priority/eligibility/provenance/fallback, evaluator DAG order/cycles/output ownership, exact CO2/comfort boundaries, quality propagation, hysteresis, dominant factor/action mapping, and reboot reset.
- `./tools/idf.sh build` passes on ESP-IDF v6.0.2; the current local build tree emits `0x2eb40` bytes with 82% free in the smallest app partition. The reproducible clean maintained profile is the smaller `0x2a6f0` measurement recorded below.
- `./tools/check-format.sh` and the full project-owned `./tools/check-static.sh` pass. Shell syntax and `git diff --check` are part of the final handoff check.
- The active source/dependency graph contains no display or touch component.
- The final firmware was flashed and verified through native USB `<serial-port>`. The ESP32-S3, 16 MiB flash, and 8 MiB PSRAM started normally.
- The corrected populated bus scanned successfully with ACKs at `0x3C`, `0x58`, `0x61`, `0x62`, `0x69`, and `0x76`. The owner reports that `0x3C` is a connected SSD1306-family or similar OLED module; its exact controller is not positively identified. Other address-only ACKs remain discovery hints, not positive identities.
- The final walking-skeleton run positively identified SCD41 serial `<sensor-serial>`, selected it as the canonical CO2/temperature/humidity source, and emitted repeated driver/aggregator/evaluator snapshots without reboot or communication error. At `127918 ms` the same uninterrupted stream changed from `quality=degraded`/`reason=warming_up` to `quality=valid`/`reason=none`; the derived attention quality changed from `degraded` to `valid` at the same point. This proves the selected lifecycle and pipeline behavior, not assembled-device accuracy or the remaining sensor matrix.
- `ENG-CONTRACT-01` passes clean paired ESP32-S3 profile builds: default (`0x30dc0`, 81% free) and SCD41-disabled (`0x25110`, 86% free). It also passes all four host executables, formatting, expanded clang-tidy analysis, the embedded-policy check, shell syntax, and `git diff --check`. The no-sensors build graph contains none of `scd41_driver.cpp`, `scd41_station.cpp`, or `scd4x_protocol.cpp`.
- The new 1024-byte frame gate initially rejected a 1536-byte frame in `run_scd41_station`; replacing a roughly 1 KiB aggregate `StationSnapshot` temporary with in-place writes removed the task-stack cost. No firmware was flashed for this engineering-only task.
- `ENG-SIZE-01` passes clean paired ESP32-S3 builds with `-Os`: enabled `0x2a330` (84% free) and no-sensors `0x208a0` (87% free). The check reports linked component/object sections, including pre-link read-only-data upper bounds so pooled string sections are not mistaken for driver code. Host CTest passes 4/4; target build, format, static analysis, embedded policy, shell syntax, and patch whitespace checks pass. No firmware was flashed for this engineering-only task.
- `CORE-REGISTRY-01` passes 5/5 host executables, the ESP-IDF v6.0.2 target build, formatting, static analysis, and embedded-policy checks. Clean profiles are enabled `0x2a6f0` (173,808 bytes, 83% free) and no-sensors `0x208a0` (133,280 bytes, 87% free); the 960-byte enabled-image increase and 160-byte static-RAM increase over `ENG-SIZE-01` are the measured registry/registration cost. The no-sensors target graph contains none of the SCD41 protocol, driver, target adapter, or registration code. No firmware was flashed for this host/architecture task.
