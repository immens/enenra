# Project memory

Last updated: 2026-08-21

SRS baseline: draft v0.43, PoC-only, not approved

Use the SRS, architecture, decision log, plan and status to resolve discrepancies.

## Product and hardware

- This is an open-source/personal DIY indoor air-quality station, not a certified, medical, regulatory,
  commercial, or production instrument. It must remain locally useful without network integrations.
- The reference controller is ESP32-S3-WROOM-1-N16R8 on the owner-identified AI-S3 carrier with
  ESP32-S3-DevKitC-1-compatible headers. Native USB is the verified flash/monitor/recovery path.
- Current sensor hardware is SCD41 (`0x62`), SCD30 (`0x61`), BME280 (`0x76`), SGP30 (`0x58`), and SPS30
  (`0x69`) on the GPIO5/GPIO6 breadboard I2C bus. The device at `0x3C` is outside the active headless profile.
- Breakout modules are currently powered from 5 V through their own regulators while I2C logic is 3.3 V.
  Their changing parallel pull-ups are not a product constant. Final common bus electrical/timing/recovery
  behavior remains blocked by `Q-HW-005` and `Q-HW-008`.
- Display/input is deliberately unselected. RTC is required for final local civil-time behavior, but exact
  hardware and trust/synchronization policy remain `Q-HW-014`; monotonic runtime behavior is independent.

## Toolchain and implementation constraints

- Native `idf.py` through `./tools/idf.sh` with ESP-IDF v6.0.2 is the only canonical target build graph.
  PlatformIO and parallel dependency graphs are excluded.
- Project application/domain code is C++20 without exceptions or RTTI. Production ownership is bounded
  and allocation-free: no owning dynamic STL, recurring heap allocation, recursion, or private recurring
  driver tasks.
- Optional drivers/services use positive Kconfig flags and must disappear from the source graph when
  disabled. Sensor-path capacities derive from enabled-driver metadata rather than a global maximum.
- The ordinary image is INFO-only. `tools/idf-debug.sh <tag[,tag...]|all>` compiles selected project DEBUG
  call sites without runtime tag machinery or unrelated ESP-IDF DEBUG output. UART/monitor defaults are
  576000.
- Use `./tools/check.sh quick` while iterating and `./tools/check.sh full` before handoff. Do not commit,
  push, rewrite history, or discard unrelated changes without explicit owner direction.

## Durable architecture facts

- Drivers acquire and validate physical data. The aggregator selects one canonical source per capability
  by fixed driver-owned priority. Evaluators create derived/attention results. Presentation consumes only
  complete `StationModel` generations plus bounded startup/system state when no model can exist.
- `ISensorDriverProvider` owns positive model-specific probing/construction; `ISensorDriver` owns device
  lifecycle, capabilities, scheduling, acquisition, diagnostics, optional inputs, and maintenance. Common
  layers contain no concrete sensor branches.
- Cross-sensor compensation uses declared source-independent driver inputs resolved only from canonical or
  derived metrics. Drivers never call each other, consume another raw source directly, choose input
  provenance, or turn a runtime input into an implicit persistent write.
- The maintained input paths are canonical BME280 pressure to SCD41/SCD30 and derived absolute humidity
  from canonical temperature/RH to SGP30. Missing optional input never blocks acquisition.
- Missing/replaced/unsupported accepted hardware remains a device-health fault independently from
  canonical metric fallback or unavailability. Runtime hot-plug is absent.
- Measurements, trends, logs, and diagnostic events are volatile and never periodically persisted.
  Accepted inventory and future user configuration use separate versioned project-owned storage domains.
- Inventory uses two complete CRC/schema/length/generation records in the 32 KiB `aqi_data` NVS partition.
  Both at-most-834-byte records are read sequentially through one scratch blob; no active-slot marker is
  authoritative. First absence enrolls all positively identified compiled devices. Corrupt/incompatible/
  unreadable storage never silently re-enrolls.
- Current presentation contracts require main, per-domain detail, and system/diagnostics groups, but no
  renderer or display hardware exists. RGB/display/Web/MQTT are build-selected subscribers to complete
  model generations; only RGB is PoC-scoped today and its exact GPIO is unresolved.

## Current implementation snapshot

- SCD41, SCD30, BME280, SGP30, and SPS30 vertical slices are integrated and observed on the reference
  hardware. The host suite contains fifteen CTest executables.
- The ordinary profile builds one five-device, 16-capability current station view and persists the accepted
  five-device inventory. First enrollment and subsequent valid generation-1 reload/reconciliation were
  observed on target.
- The selected N16R8 layout keeps 32 KiB system NVS, 32 KiB project NVS, 8 KiB OTA metadata, 128 KiB
  reserved coredump space, and two 4 MiB OTA app slots without a factory app.
- `PERSIST-INVENTORY-01` is complete. Local UI invocation of controlled rescan/replacement, coordinated
  project-wide factory reset, and generic configuration persistence remain later work.

## Unresolved decisions worth checking first

- `Q-HW-005`, `Q-HW-008`: final populated-bus electrical/timing/recovery package.
- `Q-HW-013`: physical RGB mapping.
- `Q-HW-014`: RTC device, bus, backup, synchronization, and trust.
- `Q-CFG-002`: concrete enabled setting registry/defaults/ranges.
- `Q-NFR-006`: final adapter blocking/watchdog values.
- Display/input selection remains deferred; do not infer it from old mockups or research.

## Routing

- Current work and exact next action: `STATUS.md`
- Phase/task selection and packet template: `PLAN.md`
- Normative behavior: `docs/SRS.md`
- Accepted rationale and unresolved questions: `docs/DECISIONS.md`, `docs/OPEN_QUESTIONS.md`
- Implemented flow/ownership: `docs/ARCHITECTURE.md`
- Hardware profile: `docs/HARDWARE_POC.md`
- Build and contribution workflow: `README.md`, `CONTRIBUTING.md`

Update this file only when a durable non-obvious fact changes. Put temporary logs, detailed validation,
and completed-task narratives in status or archive/evidence files instead.
