# Project memory

Last updated: 2026-08-19

SRS baseline: draft v0.18, PoC-only, not approved

See `docs/SRS.md` for requirements and `docs/DECISIONS.md` for the reasons behind them.

## Current state

- The original fragmented requirements draft is consolidated into one normative PoC-only SRS; future candidates live in `docs/ROADMAP.md`.
- A native ESP-IDF v6.0.2 scaffold builds for `esp32s3`. It includes a project-owned C++20 core seam, host smoke test, dependency lock, formatting/static checks, and exact commands in `AGENTS.md` and `README.md`.
- The active reference profile is sensor-first and headless. It has no display/input component or dependency; bounded USB/UART output is the temporary hardware-development surface.
- `REQ-ROUND-03`, `SCD41-WALK-01`, `ENG-CONTRACT-01`, `ENG-SIZE-01`, `CORE-REGISTRY-01`, `ENG-DESIGN-01`, `ENG-DESIGN-02`, `ENG-QUALITY-01`, and `ENG-QUALITY-02` are complete; the next bounded item is not started. The previously verified target positively identified SCD41 serial `<sensor-serial>` on I2C GPIO5/GPIO6 and carried bounded measurements through the common pipeline. The current build obtains that driver through the common fixed-capacity provider registry; the registry and design-contract integrations have host/build/profile evidence but have not been reflashed.

## Stable product facts

- Product: an autonomous indoor air-quality station for controlled indoor spaces, plus a reusable firmware platform for compile-time product profiles.
- Audience and project model: open-source personal/DIY use by home enthusiasts. Commercialization, serial production, certification, and medical/regulatory claims are not planned.
- Current milestone: standalone PoC iteration 1 focused first on conforming sensor drivers, acquisition/assessment algorithms, settings, and a presentation-neutral model. External integrations and display/input selection are deferred.
- Controller: ESP32-S3-WROOM-1-N16R8 with 16 MiB flash and 8 MiB PSRAM, ESP-IDF v6.0.2, on the owner-identified AI-S3 carrier with ESP32-S3-DevKitC-1-compatible headers.
- The station must remain locally useful without Internet, MQTT, Home Assistant, or weather data.
- Environmental sensors use one fixed I2C bus, currently assigned to SDA GPIO5 and SCL GPIO6. Sensors are connected while powered off; PoC requires neither hot-plug nor multiple instances of one model.
- A populated-bus scan returned ACKs at `0x3C`, `0x58`, `0x61`, `0x62`, `0x69`, and `0x76`. The owner reports `0x3C` as an SSD1306-family or similar OLED module, but its exact controller is unverified and display work remains deferred. Only the SCD41 at `0x62` is positively identified; other addresses remain candidates until their device-safe identification tasks run.
- Available development/test hardware: SCD41, SCD30, SPS30, SGP30, and a breakout marked/sold as BME280/BMP280. The Bosch variant must be identified by chip ID and exposes humidity only for BME280. This is not a production BOM.
- Mechanics: open breadboard bench with stationary USB power and sensor-specific rated supplies.
- Initial future UI hierarchy remains summary attention plus dominant factor, CO2/PM/VOC/comfort cards, separate diagnostics, and evaluator-produced action text. No display or input hardware/runtime is selected now.
- MQTT, Home Assistant, web configuration, weather, network OTA distribution, battery support, trends, and presentation-hardware selection are non-normative roadmap candidates.
- Native ESP32-S3 USB is the verified flashing, monitoring, and ROM-recovery path. The CH343P connector is optional.

## Stable architecture decisions

- An I2C response at an address is not identification. A provider performs a safe positive probe before a physical device instance is created or admitted to the runtime inventory.
- Sensor support uses a statically registered `ISensorDriverProvider` for safe matching/creation and one project-owned `ISensorDriver` runtime interface for identity, lifecycle, capabilities, scheduling, bounded acquisition, health, diagnostics, maintenance, and shutdown. Dependencies are injected through common interfaces; upper layers contain no model-specific branches and every driver passes a reusable conformance suite.
- The common sensor-provider registry is allocation-free, keeps at most eight non-owning provider references in registration order, rejects duplicate/full registration, filters by declared endpoint, continues after a provider failure or negative match, and creates a driver only after a positive match. Provider and returned-driver storage remain statically owned by the enabled driver component.
- The implemented SCD41 slice includes fixed-capacity metric, source-aggregation, evaluator-DAG, and station-snapshot contracts. Long-lived runtime state and evaluator construction scratch space use fixed static storage so the 3584-byte ESP-IDF main-task stack is not consumed by large bounded objects; steady-state containers remain bounded and recurring heap allocation is absent.
- The accepted sensor inventory is persisted across power loss and compared with positive startup discovery. Missing/new/replaced devices do not silently overwrite it. Runtime hot-plug discovery is absent; explicit rescan handles topology changes, while a driver may recover communication with the same identity.
- Capability, raw metric, canonical metric, derived metric, aggregator, and evaluator are separate contracts.
- Drivers declare one fixed `uint16` build-profile priority per capability, unique among enabled sources; `0` and `65535` are reserved and values are compared only within the same capability. Initial maintained priorities use coarse tiers from 10000 through 50000 with at least 9999 unused values between adjacent tiers, so future sensors can be inserted without renumbering. The aggregator selects the highest-priority eligible source; `degraded` remains eligible, fallback/failback occurs on the next eligible metric, and PoC has no averaging, dynamic scoring, or user priority override.
- The initial measured catalog contains true CO2, temperature, relative humidity, atmospheric pressure, all SPS30 float-output mass/number bins plus typical particle size, SGP30 TVOC in ppb, and distinct SGP30 equivalent CO2. Canonical type/unit/semantic validation belongs to the capability; range, freshness, priority, and datasheet evidence belong to the source descriptor.
- Sensor compensation uses only measurements from the same physical sensor through manufacturer-supported behavior. Dedicated ambient measurements may win canonical selection but are never fed into another sensor driver.
- Missing or failed accepted hardware remains a visible device-health fault even when a lower-priority source supplies the canonical metric. Environmental quality, capability availability, source fallback, and inventory/device health are separate states.
- Aggregated metrics are immutable. Evaluators append traceable outputs according to a dependency DAG.
- Evaluators own thresholds and recommendations; presentation metadata owns color, icon, formatting, and visual priority.
- PoC uses the fixed versioned evaluator profile `indoor_attention_v1`. It exposes independent CO2, particulate, TVOC-signal, and comfort conditions on `good`/`fair`/`poor`/`very_poor`; `overall_attention` is the worst current enabled domain with a deterministic dominant factor. It does not produce a numeric indoor AQI, health/safety score, or compliance result.
- PM2.5/PM10 assessment uses at most 300 one-second buckets for a trailing five-minute mean and reports window warm-up as degraded. Other domain assessments use the current canonical value. Environmental worsening requires 30 seconds; recovery requires 120 seconds plus a quantity-specific margin. Evaluator state is bounded, monotonic, and reset on reboot.
- Missing/degraded evaluator inputs propagate through metric quality and reason without being relabeled as bad air. Typed action output is selected from the dominant factor; ventilation text retains the caveat that outdoor conditions must allow it. Environmental attention and hardware/inventory health remain separate.
- The mono-repository uses statically linked, build-time-selected drivers and optional components. Runtime executable plugins are prohibited.
- Project-owned production firmware is allocation-free by contract: fixed-capacity storage, no owning dynamic STL, recursion, or dynamically created recurring RTOS objects. Target builds reject VLAs and frames above the current 1024-byte guardrail; numeric flash/RAM/CPU/stack budgets remain open.
- Fixed-capacity intermediate data has one owner where lifetime permits; the evaluator pipeline exposes its owned derived metrics as a bounded view instead of requiring a duplicate maximum-capacity caller buffer.
- Public cross-component API keeps a real `include/` boundary; private sensor-family headers and sources live together under concise top-level names such as `drivers/scd4x`. Headers use `.h`, ESP-IDF source directories are discovered with `SRC_DIRS`, and optional implementations use positive subsystem-scoped Kconfig flags. `CONFIG_AQI_DRIVER_SCD41` is the first implemented option and has a sensor-disabled compile profile. The `aqi` prefix remains in global code/configuration namespaces, but is not repeated in driver component names or log tags.
- Maintained target profiles compile with `-Os` while retaining ELF debug information and omit unused runtime per-tag log-level mutation. Paired clean profile builds report dependency-closure image delta separately from component/object code, read-only data, and static RAM; numeric product budgets remain open.
- There is no general local environmental history. An evaluator may hold only bounded algorithm-specific state.
- Delivery starts with SCD41 hardware confidence and then an end-to-end sensor walking skeleton; display/input work resumes only after its hardware and acceptance contract are selected.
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
  It is MIT-licensed, compiled without exceptions/RTTI, linked only into the existing five CTest host
  executables, and absent from the ESP-IDF target graph.
- Freshness, age, ordering, retry, timeout, and hysteresis use monotonic time. Significant diagnostics use a bounded event ring.
- A future UI uses an established runtime behind project boundaries; Lopaka is optional reviewed code generation and cannot own product logic or become a build dependency.
- Runtime dependencies and build inputs are reproducibly pinned. Native ESP-IDF `idf.py` v6.0.2 is the sole canonical frontend; PlatformIO is intentionally absent.
- Development usability is P0 for people and coding agents. Maintained checks use one repository-owned
  quick/full entry point and normal/sanitized host profiles; focused scripts remain available for
  diagnosis. New tools require distinct actionable value or meaningful simplification at low ownership
  cost, and CI must call the same checked-in workflow rather than duplicate it.
- Component dependencies belong in the owning `idf_component.yml`; resolved versions belong in `dependencies.lock`; `managed_components/` is generated and ignored.
- Initial SCD41 behavior is fixed: standard periodic mode, one-second readiness checks, five-second updates, first valid frame followed by 120 seconds of `degraded/warming_up`, stale after 15 seconds, recovery after three consecutive errors using 1/5/30-second delays, `failed` after three unsuccessful recovery cycles, and a safe five-minute re-probe. The first slice does not change calibration/compensation/ASC or sensor-persistent state.
- Metric quality uses `valid`, `degraded`, `stale`, `invalid`, and `unavailable` plus a reason; PoC has no numeric confidence. A failed acquisition does not overwrite the last accepted metric, which ages to stale normally.

## Highest-impact unresolved decisions

- Remaining-sensor sampling, warm-up, stale, retry, calibration, and acceptance behavior; later SCD41 maintenance/configuration operations.
- I2C pull-up/electrical parameters, final bus timing/recovery, and the on-board RGB GPIO discrepancy.
- Positive chip-ID result for the available BME280/BMP280-family breakout.
- Future display/input hardware, UI runtime, interaction rules, and resource budgets.
- PoC non-functional budgets, hardware test matrix, and release acceptance evidence.

`Q-SENS-015` remains unresolved but is P1 persistence/configuration work. It is revisited with the
accepted-inventory persistence/reconciliation slice and does not block unrelated core or sensor-driver
tasks.

## Where to look

- Normative requirements: `docs/SRS.md`
- Unresolved decisions: `docs/OPEN_QUESTIONS.md`
- Accepted decision rationale: `docs/DECISIONS.md`
- Accepted engineering constraints: `docs/ENGINEERING_BASELINE.md`
- Current hardware profile: `docs/HARDWARE_POC.md`
- Non-normative future candidates: `docs/ROADMAP.md`
- Phase order and task-packet template: `PLAN.md`
- Immediate handoff state: `STATUS.md`
- Build and test workflow: `README.md`

## Maintenance rule

Update this file only for durable facts. When a user answer becomes a decision, update the SRS and decision log first, close or revise the corresponding question, then update this summary in the same change.
