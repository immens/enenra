# Project status

Last updated: 2026-08-19

Stage: engineering quality and workflow consolidation

Active item: none

## Current focus

`ENG-QUALITY-02` is complete. The five existing CTest executable boundaries now contain 30 named doctest
cases with source-line and compared-value diagnostics. doctest is pinned offline as one host-only header
plus its MIT license and does not enter the ESP-IDF target graph. No new task is active.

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
- Structured host tests below `tests/host/core/` and `tests/host/drivers/<family>/`; nested CMake files own explicit test executables while the host root owns shared production libraries and build policy.
- Formalized MCU-appropriate SOLID rules in the SRS and coding standard. Stable hardware/provider/evaluator seams retain narrow substitutable interfaces and fixed non-owning polymorphism; cohesive state machines remain cohesive, composition is preferred, concrete polymorphic leaves are `final`, and speculative interfaces, deep implementation inheritance, RTTI dispatch, and heap-owned polymorphism are prohibited.
- Audited the current public seams against that contract. The provider/driver, bus, evaluator, and snapshot boundaries are justified variation points and require no additional hierarchy. Evaluator classification/tracking helpers that were exposed only for testing are now private; tests continue through public behavior. The fixed SCD41 target I2C adapter remains an explicitly incomplete walking-skeleton adapter rather than being misrepresented as the future common multi-device bus service.
- Established the engineering priority above named principles: correctness and accepted contracts first, clear/cohesive design with minimal accidental complexity second, and bounded measured MCU efficiency third. SOLID, patterns, analyzer output, and size reports are supporting evidence rather than deliverables; neither checkbox abstractions nor behavior-breaking micro-optimizations are accepted.
- Added normal and ASan/UBSan host-test profiles plus one staged repository validation entry point. The
  quick gate covers inexpensive iteration feedback; the full gate adds sanitizers, Clang-Tidy, and clean
  enabled/disabled target profiles without introducing a firmware dependency or parallel command graph.
- Replaced opaque boolean/exit-code host tests with pinned doctest v2.5.3 named cases and independent
  source/value assertions. One shared host main serves the existing five CTest executables; the framework
  remains offline, no-exceptions/no-RTTI, licensed, hash-recorded, and absent from target components.

## Current blockers and boundaries

- The SRS is not baselined; remaining-sensor timing/maintenance/accuracy `Q-SENS-*` items block their own drivers or release evidence, not the completed SCD41 slice.
- Accepted-inventory persistence and the new/replaced-device acceptance workflow are not implemented; `Q-SENS-015` must be resolved before that behavior is completed.
- I2C pull-up ownership/effective resistance, final clock/timeout, and software recovery are not accepted yet (`Q-HW-005`, `Q-HW-008`).
- The current target `EspI2cBus` adapter is deliberately fixed to the SCD41 walking-skeleton endpoint. General multi-device scheduling, discovery, and recovery have not been implemented and must follow the unresolved I2C decisions instead of being inferred from the present interface.
- The fitted Bosch die has not been read by chip ID.
- Future display/input hardware and UI runtime are deliberately unselected.
- CI and a real-hardware acceptance matrix do not exist yet.

## Next actions

1. Select a bounded requirements task to resolve `Q-HW-005` and `Q-HW-008` before implementing the common
   multi-device I2C service, discovery, and recovery slice.
2. After the bus contract is accepted, close the timing/maintenance questions for one remaining sensor
   and implement it through the established provider/driver conformance seam.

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
- `ENG-DESIGN-01` passes all 5 host executables, the ESP-IDF v6.0.2 target build, formatting, expanded static analysis, embedded-policy checks including RTTI-dispatch rejection, shell syntax, and patch-whitespace checks. Clean profiles are enabled `0x2a6a0` (173,728 bytes, 83% free) and no-sensors `0x208a0` (133,280 bytes, 87% free); moving evaluator helpers behind the public boundary reduced the enabled image by 80 bytes without changing behavior. The linked `scd4x` component accounts for 7,720 bytes of code, 628 bytes of linked read-only data, and 11,512 bytes of static RAM. No firmware was flashed for this engineering-only task.
- `ENG-DESIGN-02` changes documentation only. SRS v0.18, the engineering/coding contracts, contributor and agent guidance, decision log, plan, status, and durable memory agree on the same outcome order; `git diff --check` passes. No build, runtime behavior, or firmware image changed in this clarification.
- `ENG-QUALITY-01` passes the quick and full repository gates. Normal and AppleClang ASan/UBSan profiles
  each pass the same 5/5 CTest executables; sanitizer instrumentation includes debug line information,
  frame pointers, and non-recovering undefined-behavior failures. Clang-Tidy and embedded/format/shell
  policies pass. Clean target profiles remain enabled `0x2a6a0` (173,728 bytes, 83% free) and no-sensors
  `0x208a0` (133,280 bytes, 87% free), confirming no target-image change. No firmware was flashed.
- `ENG-QUALITY-02` compared doctest v2.5.3, GoogleTest v1.17.0, and Catch2 v3.15.0 with AppleClang 21,
  C++20, `-fno-exceptions -fno-rtti`, clean Debug build directories, and one build job. Configure/build/
  intentional-failure run times were doctest `0.84/1.74/<0.01 s`, GoogleTest `0.97/4.19/0.01 s`, and
  Catch2 `0.63/71.33/1.12 s`; representative binaries were 704,880 B, 1,395,120 B, and 3,519,104 B.
  Each showed the source and values; doctest was selected for the lowest ownership cost and its 362,930-byte
  single header. The migrated suite has 30 named cases across the same 5/5 CTest executables and passes
  both normal and ASan/UBSan profiles. `./tools/check.sh quick` and `./tools/check.sh full` pass, including
  formatting, embedded policy, shell syntax, whitespace, Clang-Tidy, and clean target profiles. Target
  images remain enabled `0x2a6a0` (173,728 bytes, 83% free) and no-sensors `0x208a0` (133,280 bytes, 87%
  free); target build metadata contains no doctest reference. No firmware was flashed.
