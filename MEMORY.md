# Project memory

Last updated: 2026-08-20

SRS baseline: draft v0.31, PoC-only, not approved

See `docs/SRS.md` for requirements and `docs/DECISIONS.md` for the reasons behind them.

## Current state

- `DIAG-SENSOR-ERROR-01` is complete. Sensor failures use a fixed-size common status/context/detail contract;
  every maintained driver maps known errors specifically, logs symbolic fields, and retains typed lifecycle
  evidence. Safe manufacturer device-status reads are capability-specific: SPS30 reads its CRC-protected
  status register when recovery starts, while disruptive or production self-tests are never implicit.
  Before that first read, its snapshot reports the facility as supported but unavailable with
  `last_error=not_ready`; unsupported facilities remain distinguishable.

- The original fragmented requirements draft is consolidated into one normative PoC-only SRS; future candidates live in `docs/ROADMAP.md`.
- A native ESP-IDF v6.0.2 scaffold builds for `esp32s3`. It includes a project-owned C++20 core seam, host smoke test, dependency lock, formatting/static checks, and exact commands in `AGENTS.md` and `README.md`.
- Checked-in target and host workflows request parallel scheduling by default: the ESP-IDF wrapper selects
  Ninja unless explicitly overridden, and host CMake/CTest use native parallel modes without a stored
  machine-specific worker count.
- The active reference profile is sensor-first and headless. It has no display/input component or dependency; bounded USB/UART output is the temporary hardware-development surface.
- Sensor-path fixed storage is derived from five hidden metadata contributions owned by every enabled
  driver family: providers, possible instances, board endpoints, sources, and inputs. The maintained
  five-driver profile resolves to 5/5/6/21/3 respectively; the no-sensors profile resolves to zero. This
  profile sizes registry, endpoint/runtime composition, input graph, aggregator, and station devices
  without an unrelated global maximum. After typed sensor diagnostics, the ordinary image is 219,888
  bytes and target-composition static RAM is 23,112 bytes.
- `docs/ARCHITECTURE.md` is the descriptive source map for startup discovery, recurring raw/canonical/
  derived flow, driver-input feedback, interface inheritance, static/non-owning ownership, and current
  station-view assembly. The target rebuilds the complete bounded `StationSnapshot` after each successful
  evaluator cycle; periodic snapshot diagnostics consume that same object.
- `CORE-INPUT-01`, `BOSCH-ENV-01`, `SGP30-01`, `SPS30-01`, `SCD30-01`, `DIAG-LOG-01`, `DIAG-LOG-02`, and
  `DATA-UNIT-01`, and `CORE-STATION-VIEW-01` are complete. The current
  ordinary INFO target, including the transactional five-device/16-capability station view, has been
  flashed on the reference AI-S3 and positively identified SCD41 serial
  `<sensor-serial>` at `0x62`, BME280 chip ID `0x60` at `0x76`, and SGP30 serial `<sensor-serial>` at
  `0x58`, SPS30 product `00080000` and serial `<sensor-serial>` at `0x69`, and SCD30 text serial
  `<sensor-serial>`, firmware `3.66`, and instance `<sensor-instance>` at `0x61`. It schedules
  all five through fixed-capacity orchestration, selects SCD30 for CO2 after its warm-up and BME280
  for temperature/humidity/pressure, applies canonical pressure to SCD41, derives absolute humidity from
  canonical temperature/RH for SGP30, selects all ten SPS30 particulate outputs, and evaluates
  CO2/PM/TVOC/comfort attention. `SCD30-01` is complete under the accepted `DEC-073` profile.
  `REQ-I2C-01` remains blocked until the final populated-bus timing/electrical/recovery contract is
  accepted; the working per-endpoint bench profiles do not close that package.

## Stable product facts

- Product: an autonomous indoor air-quality station for controlled indoor spaces, plus a reusable firmware platform for compile-time product profiles.
- Audience and project model: open-source personal/DIY use by home enthusiasts. Commercialization, serial production, certification, and medical/regulatory claims are not planned.
- Current milestone: standalone PoC iteration 1 focused first on conforming sensor drivers, acquisition/assessment algorithms, settings, and a presentation-neutral model. External integrations and display/input selection are deferred.
- Controller: ESP32-S3-WROOM-1-N16R8 with 16 MiB flash and 8 MiB PSRAM, ESP-IDF v6.0.2, on the owner-identified AI-S3 carrier with ESP32-S3-DevKitC-1-compatible headers.
- The station must remain locally useful without Internet, MQTT, Home Assistant, or weather data.
- Environmental sensors use one fixed I2C bus, currently assigned to SDA GPIO5 and SCL GPIO6. Sensors
  are connected while powered off; PoC requires neither hot-plug nor multiple instances of one model.
  Current breakout modules are supplied from 5 V through their own regulators while SDA/SCL remain a
  3.3 V logic bus. Their interchangeable local pull-ups are not a fixed BOM and one temporary equivalent
  resistance shall not be frozen as a product constant.
- A populated-bus scan returned ACKs at `0x3C`, `0x58`, `0x61`, `0x62`, `0x69`, and `0x76`. The owner reports `0x3C` as an SSD1306-family or similar OLED module, but its exact controller is unverified and display work remains deferred. SGP30 at `0x58`, SCD30 at `0x61`, SCD41 at `0x62`, SPS30 at `0x69`, and BME280 at `0x76` are positively identified.
- Available development/test hardware: SCD41, SCD30, SPS30, SGP30, and a positively identified BME280 breakout. Future Bosch-family modules still require chip-ID matching and expose humidity only when identified as BME280. This is not a production BOM.
- Mechanics: open breadboard bench with stationary USB power and sensor-specific rated supplies.
- Initial future UI hierarchy remains summary attention plus dominant factor, CO2/PM/VOC/comfort cards, separate diagnostics, and evaluator-produced action text. No display or input hardware/runtime is selected now.
- MQTT, Home Assistant, web configuration, weather, network OTA distribution, battery support, trends, and presentation-hardware selection are non-normative roadmap candidates.
- Native ESP32-S3 USB is the verified flashing, monitoring, and ROM-recovery path. The CH343P connector is optional.

## Stable architecture decisions

- An I2C response at an address is not identification. A provider performs a safe positive probe before a physical device instance is created or admitted to the runtime inventory.
- Manufacturer serial identity is allocation-free but lossless: the common self-contained discriminated value preserves complete numeric or up-to-32-byte text serials. A deterministic 64-bit `instance_id` may hash that value for runtime correlation but cannot replace it as persistent identity evidence.
- Sensor support uses a statically registered `ISensorDriverProvider` for safe matching/creation and one project-owned `ISensorDriver` runtime interface for identity, lifecycle, capabilities, scheduling, bounded acquisition, health, diagnostics, maintenance, and shutdown. Dependencies are injected through common interfaces; upper layers contain no model-specific branches and every driver passes a reusable conformance suite.
- The common sensor-provider registry is allocation-free, keeps the configured profile's non-owning
  provider references in registration order, rejects duplicate/full registration, filters by declared
  endpoint, continues after a provider failure or negative match, and creates a driver only after a
  positive match. Provider and returned-driver storage remain statically owned by the enabled driver
  component.
- The implemented SCD41/Bosch/SGP30/SPS30 slice includes fixed-capacity metric, source-aggregation, input-dependency,
  evaluator-DAG, and station-snapshot contracts. Long-lived runtime state and graph/evaluator construction
  scratch space use fixed static storage so the ESP-IDF main-task stack is not consumed by large bounded
  objects; steady-state containers remain bounded and recurring heap allocation is absent.
- The accepted sensor inventory is persisted across power loss and compared with positive startup discovery. Missing/new/replaced devices do not silently overwrite it. Runtime hot-plug discovery is absent; explicit rescan handles topology changes, while a driver may recover communication with the same identity.
- Capability, raw metric, canonical metric, derived metric, aggregator, and evaluator are separate contracts.
- Canonical units are static capability metadata shared by raw, canonical, and derived metrics. Numeric
  diagnostic/presentation output resolves that metadata when rendering a value; runtime `Metric` storage
  does not duplicate a unit field.
- Drivers declare one fixed `uint16` build-profile priority per capability, unique among enabled sources; `0` and `65535` are reserved and values are compared only within the same capability. Initial maintained priorities use coarse tiers from 10000 through 50000 with at least 9999 unused values between adjacent tiers, so future sensors can be inserted without renumbering. The aggregator selects the highest-priority eligible source; `degraded` remains eligible, fallback/failback occurs on the next eligible metric, and PoC has no averaging, dynamic scoring, or user priority override.
- The initial measured catalog contains true CO2, temperature, relative humidity, atmospheric pressure, all SPS30 float-output mass/number bins plus typical particle size, SGP30 TVOC in ppb, and distinct SGP30 equivalent CO2. Canonical type/unit/semantic validation belongs to the capability; range, freshness, priority, and datasheet evidence belong to the source descriptor.
- Drivers may consume manufacturer-supported external context only through immutable declared input
  descriptors and common fixed-capacity orchestration. Inputs resolve from canonical/derived capabilities,
  never directly from another driver or raw source; source priority/fallback remains aggregator-owned.
  Initial runtime inputs are optional and non-blocking, are checked for quality/age/domain and paced by
  descriptor policy, never cause implicit persistent writes, and expose application state/provenance in
  diagnostics. The bounded acyclic graph is built after startup discovery or controlled rescan and orders
  ready work without forcing one synchronous sensor polling round.
- Canonical pressure to SCD41 is implemented: only valid 700–1200 hPa values no older than three seconds
  are eligible; new values coalesce and the latest rounded whole-hPa value is applied with provenance no
  more often than once per 60 seconds. Acquisition remains independent of input failure and the command
  is not persistent. Derived `absolute_humidity_sensirion_v1` is also implemented: it combines current
  canonical temperature and RH with complete bounded provenance and feeds valid values no older than
  three seconds to SGP30 in unsigned 8.8 form no more often than once per 60 seconds. Canonical pressure
  to SCD30 is implemented at 700–1400 hPa, at most three seconds old and at most once per 60 seconds under
  `DEC-073`; the target run applied canonical BME280 pressure and selected SCD30 as canonical CO2 after
  its 120-second warm-up. External temperature used to determine an SCD41
  offset is a calibration reference, not a live temperature feed.
- SCD41, SCD30, Bosch, SGP30, and SPS30 compose one fixed-storage `DriverLifecycle` policy value for error counting, recovery
  delays, and failed re-probe pacing. Their device-specific command phases remain concrete; there is no
  lifecycle base-class hierarchy or second scheduler.
- The accepted SPS30 profile uses positive product/hex-serial identity at `0x69`, float output, one-second
  data-ready polling, all ten catalog outputs, a maximum 30-second `degraded/warming_up` initialization
  gate, three-second freshness, and shared bounded recovery with device-specific stop/start commands.
  Its complete sample uses a driver-owned lifetime-bounded metric view so the scheduler neither copies a
  greater-than-1 KiB result nor publishes one physical frame across unrelated cycles. Fan-cleaning
  configuration and manual maintenance remain outside this slice.
- Missing or failed accepted hardware remains a visible device-health fault even when a lower-priority source supplies the canonical metric. Environmental quality, capability availability, source fallback, and inventory/device health are separate states.
- Aggregated metrics are immutable. Evaluators append traceable outputs according to a dependency DAG.
- Evaluators own thresholds and recommendations; presentation metadata owns color, icon, formatting, and visual priority.
- PoC uses the fixed versioned evaluator profile `indoor_attention_v1`. It exposes independent CO2, particulate, TVOC-signal, and comfort conditions on `good`/`fair`/`poor`/`very_poor`; `overall_attention` is the worst current enabled domain with a deterministic dominant factor. It does not produce a numeric indoor AQI, health/safety score, or compliance result.
- PM2.5/PM10 assessment uses at most 300 one-second buckets for a trailing five-minute mean and reports window warm-up as degraded. Other domain assessments use the current canonical value. Environmental worsening requires 30 seconds; recovery requires 120 seconds plus a quantity-specific margin. Evaluator state is bounded, monotonic, and reset on reboot.
- Missing/degraded evaluator inputs propagate through metric quality and reason without being relabeled as bad air. Typed action output is selected from the dominant factor; ventilation text retains the caveat that outdoor conditions must allow it. Environmental attention and hardware/inventory health remain separate.
- The mono-repository uses statically linked, build-time-selected drivers and optional components. Runtime executable plugins are prohibited.
- Project-owned production firmware is allocation-free by contract: fixed-capacity storage, no owning dynamic STL, recursion, or dynamically created recurring RTOS objects. Target builds reject VLAs and frames above the current 1024-byte guardrail; numeric flash/RAM/CPU/stack budgets remain open.
- Fixed-capacity intermediate data has one owner where lifetime permits; the evaluator pipeline exposes its owned derived metrics as a bounded view instead of requiring a duplicate maximum-capacity caller buffer.
- Public cross-component API keeps a real `include/` boundary; private sensor-family headers and sources live together under concise top-level names such as `drivers/scd4x` and `drivers/bosch_env`. Headers use `.h`, ESP-IDF source directories are discovered with `SRC_DIRS`, and optional implementations use positive subsystem-scoped Kconfig flags. Every sensor-driver flag selects hidden `AQI_SENSOR_STATION`; a static analyzer enforces the full registration/profile/test/documentation checklist. Default-all plus no-sensors target builds and per-driver host suites replace an exponential flag matrix. The `aqi` prefix remains in global code/configuration namespaces, but is not repeated in driver component names or log tags.
- Maintained target profiles compile with `-Os` while retaining ELF debug information. The ordinary image
  is INFO-only and omits ESP-IDF runtime per-tag mutation plus raw DEBUG call sites. Stable owner tags
  (`station`, `aggregator`, `evaluator`, `driver_input`, and static driver-family IDs) support an isolated
  `tools/idf-debug.sh <tag[,tag...]|all>` profile that compiles detail for one selected owner, a related
  owner set, or all project-owned call sites while unselected modules and ESP-IDF subsystems remain at
  the ordinary level. Repeated records share a zero-padded cycle ID and fixed-width phase column so raw,
  canonical, input, evaluation, and snapshot stages group without separator-only records. Paired clean
  profiles report dependency-closure image delta separately from direct linked component/object code,
  read-only data, and static RAM. ESP-IDF's custom UART0 profile retains GPIO43/GPIO44 and fixes console
  plus monitor at 576000; native USB Serial/JTAG remains the independent secondary path. Numeric product
  budgets remain open.
- MCU platform/resource observation is a separate target-side `system` diagnostic owner, not a sensor,
  canonical source, or evaluator metric. Focused/all DEBUG builds add bounded reset/platform plus
  30-second heap/PSRAM/station-stack/scheduler/cycle-wall snapshots with bounded utilization percentages;
  the ordinary profile excludes the sampler. Cycle wall time and its window share include waits and
  logging and are not global dual-core CPU utilization.
- There is no general local environmental history. An evaluator may hold only bounded algorithm-specific state.
- Sensor work advances through bounded vertical slices with host and selected-hardware evidence; display/input work resumes only after its hardware and acceptance contract are selected.
- Project-owned application/domain code uses C++20 without exceptions or RTTI. Core contracts remain host-testable through fakes and deterministic inputs.
- MCU-appropriate SOLID is an explicit architecture contract: cohesive responsibilities, narrow
  substitutable project interfaces at real variation points, dependency inversion at hardware/vendor
  seams, composition by default, interface inheritance, and `final` concrete polymorphic leaves. Runtime
  polymorphism is statically owned/fixed-capacity; deep implementation hierarchies, RTTI-based dispatch,
  heap-owned polymorphism, and speculative abstractions are rejected.
- Engineering decisions optimize for correctness, clear/cohesive design, and measured embedded
  efficiency, in that order. SOLID, patterns, static checks, and size reports support those outcomes; they
  are not standalone deliverables or reasons for checkbox refactoring. Added abstraction/resource cost
  needs a concrete current benefit, while optimization may not weaken behavior or testability.
- Host tests mirror production ownership below `tests/host/core/` and
  `tests/host/drivers/<family>/`; nested CMake files list test executables explicitly while the host root
  owns shared production libraries and compile policy.
- Host assertions use the pinned offline doctest v2.5.3 single header under `tests/host/third_party/`.
  It is MIT-licensed, compiled without exceptions/RTTI, linked only into the fourteen CTest host executables,
  and absent from the ESP-IDF target graph.
- Freshness, age, ordering, retry, timeout, and hysteresis use unsigned 64-bit monotonic milliseconds.
  Deadline addition saturates at the representation maximum, backward elapsed comparisons become invalid
  maximum age, and conversion to scheduler ticks is bounded. The ESP-IDF signed-microsecond source would
  reach its limit only after roughly 292 thousand years and restarts at boot/deep-sleep initialization.
  Significant diagnostics use a bounded event ring.
- A future UI uses an established runtime behind project boundaries; Lopaka is optional reviewed code generation and cannot own product logic or become a build dependency.
- The presentation-neutral current station view is fixed-capacity and allocation-free: its live-device
  extent follows the configured possible driver-instance count, with unique canonical metrics for known
  capabilities and the existing
  evaluator-owned attention/action snapshot. Assembly publishes only a complete generation after
  expected device/metric counts match. The former eight-device/4,112-byte measurement is superseded by
  the current profile-derived layout; current resource evidence belongs in `STATUS.md`. Layout, formatting,
  raw competing metrics, accepted-inventory persistence, settings, maintenance, and concurrent renderer
  publication remain outside this contract.
- Runtime dependencies and build inputs are reproducibly pinned. Native ESP-IDF `idf.py` v6.0.2 is the sole canonical frontend; PlatformIO is intentionally absent.
- The project is personal/DIY. `DISCLAIMER.md` is the
  non-certified-use/non-reliance warning, and `THIRD_PARTY_NOTICES.md` is the maintained attribution
  register for ESP-IDF, vendored doctest, Bosch-derived formulas, and future incorporated dependencies.
- Development usability is P0 for people and coding agents. Maintained checks use one repository-owned
  quick/full entry point and normal/sanitized host profiles; focused scripts remain available for
  diagnosis. `docs/DRIVER_INTEGRATION.md` lists every required driver touchpoint, and the quick gate checks
  them mechanically. New tools require distinct actionable value or meaningful simplification at low
  ownership cost, and CI must call the same checked-in workflow rather than duplicate it.
- Root EditorConfig semantics are UTF-8/LF, final newline, trimmed trailing whitespace, a 160-column
  editor limit, and language-specific indentation for VS Code/CLion-compatible tooling. C/C++ remains
  formatted by the stricter 100-column `.clang-format`; vendored test-framework files keep upstream
  formatting. Root ignore rules cover generated, IDE/OS, cache, log, temporary, coverage, and local-secret
  state without hiding maintained build inputs.
- Component dependencies belong in the owning `idf_component.yml`; resolved versions belong in `dependencies.lock`; `managed_components/` is generated and ignored.
- Initial SCD41 behavior is fixed: standard periodic mode, one-second readiness checks, five-second updates, first valid frame followed by 120 seconds of `degraded/warming_up`, stale after 15 seconds, recovery after three consecutive errors using 1/5/30-second delays, `failed` after three unsuccessful recovery cycles, and a safe five-minute re-probe. It leaves calibration/ASC and sensor-persistent state unchanged; the later accepted pressure input is an ephemeral runtime command.
- Metric quality uses `valid`, `degraded`, `stale`, `invalid`, and `unavailable` plus a reason; PoC has no numeric confidence. A failed acquisition does not overwrite the last accepted metric, which ages to stale normally.
- Runtime I2C failures use one fixed-size portable category plus opaque native numeric detail; every maintained driver preserves that detail when the failure enters lifecycle policy. SPS30 rejected-frame diagnostics distinguish non-finite, below-range, above-range, and inconsistent-bin values and retain the failed index plus raw float bits without retaining the frame (`DEC-082`).

## Highest-impact unresolved decisions

- Later sensor maintenance/configuration operations including SCD calibration, SPS30 fan cleaning, and SGP30 baseline persistence.
- I2C pull-up/electrical parameters, final bus timing/recovery, and the on-board RGB GPIO discrepancy.
- Future display/input hardware, UI runtime, interaction rules, and resource budgets.
- PoC non-functional budgets, hardware test matrix, and release acceptance evidence.

`Q-SENS-015` remains unresolved but is P1 persistence/configuration work. It is revisited with the
accepted-inventory persistence/reconciliation slice and does not block unrelated core or sensor-driver
tasks. That slice must distinguish the complete compiled provider set from the persisted expected/active
set: normal startup registers/activates only inventory-relevant providers, while controlled
rescan/replacement still needs a defined way to expose the full compiled set. Corrupt or unavailable
inventory behavior remains part of that decision.

## Where to look

- Normative requirements: `docs/SRS.md`
- Unresolved decisions: `docs/OPEN_QUESTIONS.md`
- Accepted decision rationale: `docs/DECISIONS.md`
- Accepted engineering constraints: `docs/ENGINEERING_BASELINE.md`
- Implemented flow, hierarchy, and ownership map: `docs/ARCHITECTURE.md`
- Current hardware profile: `docs/HARDWARE_POC.md`
- Non-normative future candidates: `docs/ROADMAP.md`
- Phase order and task-packet template: `PLAN.md`
- Immediate handoff state: `STATUS.md`
- Build and test workflow: `README.md`

## Maintenance rule

Update this file only for durable facts. When a user answer becomes a decision, update the SRS and decision log first, close or revise the corresponding question, then update this summary in the same change.
