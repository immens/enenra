# PoC engineering baseline

Status: accepted implementation baseline

Last updated: 2026-08-19

These constraints apply when implementation starts. The SRS defines product behavior.

## Delivery strategy

- Keep the normative SRS limited to PoC iteration 1. Post-PoC candidates and questions live in `ROADMAP.md`.
- Build the product through walking skeletons rather than completing every horizontal framework layer before hardware feedback.
- The first implementation slice after the repository scaffold is an SCD41 hardware-confidence probe covering safe positive identification, CRC-checked acquisition, bounded diagnostics, and real-bus evidence.
- Once the applicable measurement contracts are accepted, extend that probe into an SCD41 end-to-end slice covering raw/canonical metric flow, a minimal evaluator result, diagnostics, and a presentation-neutral screen model.
- Select and prove display/input hardware only after the sensor pipeline provides real data worth presenting.
- Extract or generalize abstractions only when the current slice demonstrates the need; preserve the SRS architecture boundaries throughout.

## Language and runtime policy

- Project-owned application and domain components use C++20.
- ESP-IDF and third-party C APIs are consumed behind narrow adapters and RAII ownership where ownership is non-trivial.
- C++ exceptions and RTTI remain disabled.
- Expected runtime failures use explicit typed status/result values. Assertions are reserved for violated internal invariants.
- Project-owned production firmware uses fixed-capacity ownership and does not call dynamic-allocation APIs or use owning dynamic standard-library facilities. ESP-IDF/third-party internal allocation is isolated, reviewed, and measured for the affected profile.
- Steady-state queues, registries, histories, event logs, retry state, scheduler work, and task ownership are explicitly bounded. Recursion, private recurring driver tasks, and unbounded work are prohibited.
- A generic runtime plugin or event-bus framework shall not be introduced merely to anticipate future features; any such addition needs a concrete task and decision.

The detailed and mechanically checked rules live in `CODING_STANDARD.md`. Numeric flash, RAM, CPU,
stack, and latency release budgets remain unresolved under `Q-NFR-005`; the coding standard provides
safe guardrails without pretending those product budgets have been measured and accepted.

## Source organization and build profiles

- Public cross-component headers remain under a component `include/` tree. Each optional sensor-family
  component uses the concise `drivers/<family>/` name; private headers and implementations live together
  below it, and unnecessary private `include/`/`src/` mirrors are not used.
- The `aqi` prefix remains on global C++ namespaces, public include paths, Kconfig symbols, and mandatory
  core components where it prevents collisions. It is not repeated in sensor-family component names or
  log tags whose repository and subsystem context are already unambiguous.
- Project C++ headers use `.h` and implementations use `.cpp`.
- ESP-IDF components use `SRC_DIRS` so production source additions do not require a per-file list. Host
  production libraries use CMake `CONFIGURE_DEPENDS`; test executable entry points remain explicit.
- Optional features use positive Kconfig names by subsystem (`AQI_DRIVER_*`, `AQI_EVALUATOR_*`,
  `AQI_SERVICE_*`). A flag is added with real implementation/profile code, not as an empty placeholder.
- Disabling a feature removes its implementation directories, composition calls, and inactive
  registrations from the configured target image. ESP-IDF v1 evaluates component `REQUIRES` before
  Kconfig, so an SDK dependency may remain in the build graph while its unreferenced code is linker-
  excluded. The sensor-disabled compile profile is the first mechanical proof of source and image removal.
- The repository checks format, static diagnostics, project-owned allocation policy, header naming/file
  documentation, default target compilation, and optional-component exclusion. `CONTRIBUTING.md` owns the
  contributor-facing command set.
- Maintained target profiles compile for size (`-Os`) while retaining ELF debug information. Runtime
  per-tag log-level mutation stays disabled until a real configuration surface requires it. Paired clean
  profile builds report the complete image delta separately from component/object code, read-only data,
  and static RAM; dependency-closure delta is never presented as the size of one driver.

## Host-testable core

- Capability, metric, quality, aggregation, evaluator, and policy logic shall not expose FreeRTOS handles or ESP-IDF peripheral types in their public contracts.
- Time, sensor acquisition, storage, and event delivery are injected through narrow interfaces or test seams.
- Host tests use fake clocks, fake buses/sensors, deterministic ordered input sequences, and table-driven expected outputs.
- Hardware tests cover peripheral adapters and behavior that cannot be represented faithfully on the host.

Run core host tests with CMake and CTest. See `AGENTS.md` and `README.md` for commands.
Add pytest device tests once the hardware checks have defined inputs and expected results.

## Evaluator implementation

- Implement `indoor_attention_v1` as versioned profile data and deterministic project-owned evaluator code, not as a generic user-authored rule engine or numeric AQI framework.
- Represent `condition_level`, `factor_id`, and `action_id` as bounded closed project types. Presentation adapters render them but do not parse arbitrary strings or recalculate evaluator policy.
- Keep canonical metrics independent of assessment state. The evaluator reads current canonical values and emits new derived metrics with complete input provenance.
- Implement the PM trailing mean as a fixed-capacity 300-element one-second-bucket structure per enabled PM capability. Do not allocate or grow containers during steady-state sampling.
- Keep transition candidates, dwell timestamps, and PM window state evaluator-local and driven by an injected monotonic clock so every threshold, recovery margin, reset, and missing-input path can be exercised deterministically on the host.
- Model environmental condition and data/device health separately throughout the core and presentation-neutral output. A missing sensor changes quality/health, not the environmental level calculated from remaining current inputs.

## Sensor-driver abstraction

- The implementation shall define a project-owned pure abstract C++ runtime interface named `ISensorDriver` and a statically registered matching/creation contract named `ISensorDriverProvider`, as required by SRS `DRV-013` through `DRV-025`.
- A provider owns model-specific safe probing and construction. A runtime driver owns only its device lifecycle, protocol state machine, capability mapping, acquisition validation, driver health/diagnostics, and supported maintenance operations.
- Common orchestration sees immutable descriptors, project-owned status/result values, bounded output batches, monotonic deadlines, health/diagnostic snapshots, and typed maintenance requests. It does not see sensor model classes, vendor structs, ESP-IDF handles, or raw register operations.
- Bus, clock, configuration, and persistence services are constructor-injected or supplied explicitly through project-owned interfaces. Tests substitute fakes without conditionally compiling a second driver implementation; measurements, operation status, and events leave the driver through one bounded result path.
- Initialization, readiness checks, measurement, maintenance, and recovery are bounded state-machine steps scheduled by the common scheduler. A sensor driver does not create a private recurring task or call an upper pipeline layer.
- Common orchestration serializes calls into each driver instance, and the I2C service serializes bus transactions across instances. Drivers need not implement hidden locking or re-entrant lifecycle methods.
- Provider/driver ownership, descriptor/view lifetime, registry capacity, and batch capacity are explicit compile-time/profile choices. Repeated service calls do not depend on recurring heap allocation.
- The common provider registry stores at most eight non-owning provider references in registration order. It rejects duplicate/full registration, filters candidates by their declared endpoint, permits one serialized bounded probe operation, continues after an isolated provider failure or negative match, and permits creation only from the positively matched provider. Provider and returned-driver lifetime remain the responsibility of the statically composed driver component.
- The public source descriptor uses the SRS `uint16` priority contract, keeps capability metadata separate from source-specific range/freshness/performance evidence, and compares priorities only within one capability. `0` and `65535` are invalid sentinels; maintained-profile values come from SRS section 7.4 and are not compacted when a driver is disabled.
- The first concrete interface implementation shall include a reusable conformance fixture. A driver is not conforming merely because it builds or returns measurements from real hardware.
- The contracts are source-level C++ APIs for statically linked firmware, not a stable binary ABI or runtime plugin boundary. Any incompatible contract change requires an explicit contract-version change, migration of all implementations, and updated conformance tests in the same task.

## Time model

- Metric acquisition ordering, age, freshness, timeout, retry, and hysteresis use monotonic time.
- Optional wall-clock/UTC metadata is separate and shall not alter monotonic age when time synchronization corrects the clock.
- A metric may be locally useful before wall-clock synchronization.

## Diagnostics

- The PoC includes a bounded in-memory event ring for significant lifecycle and recovery events, not measurement history.
- Event records include monotonic time, event ID, component/source identity, severity, and bounded typed context.
- The ring has an explicit compile-time/profile capacity, overwrites the oldest record on overflow, and increments an observable dropped/overwritten counter.

## Display and UI

- Do not implement a custom widget/event/rendering framework.
- No display, input controller, GUI runtime, orientation, or buffer policy is selected for the active sensor-first profile.
- USB/UART diagnostics are a temporary hardware-development surface, not the final local UI and not a substitute for presentation contracts.
- A future UI shall keep display, input, and screen-model boundaries replaceable and shall select an established embedded GUI/runtime stack only after the target hardware is known.
- Lopaka may be used as an optional LVGL authoring/code-generation aid. Generated code is reviewed and checked in like handwritten code, contains no product/evaluator logic, and is not required to build the firmware. The original Lopaka design source shall be checked in if it becomes part of the maintained workflow.

## Dependencies and reproducibility

- ESP-IDF remains pinned to v6.0.2 unless a later explicit decision changes it.
- Every third-party runtime dependency is pinned through an ESP-IDF component manifest and resolved lock file or by an equally reproducible reviewed source pin.
- Prefer a sensor manufacturer's maintained protocol driver or reference implementation when it fits ESP-IDF. A convenience wrapper is accepted only after reviewing its protocol coverage, blocking behavior, allocation model, error reporting, license, maintenance state, and testability.
- Third-party sensor/display types shall not leak into core data or driver contracts. Project adapters own identification, lifecycle, capability mapping, quality semantics, and diagnostics even when a library performs wire-level transactions.
- Generated dependency directories are not edited and are not committed; lock files are committed when they contain no machine-local paths.
- The repository provides one verified EIM bootstrap path and exact target-build, host-test,
  formatting, and static-analysis commands. Add hardware test commands when the first hardware test
  is defined.

## Canonical build frontend

Native ESP-IDF `idf.py` v6.0.2 is the sole canonical build/test frontend (`DEC-036`). PlatformIO is intentionally absent from the first scaffold.

The decision used evidence checked on 2026-08-18:

- native `idf.py` directly supports the pinned ESP-IDF v6.0.2 toolchain and component manager;
- PlatformIO is a viable ESP-IDF frontend, but the current stable `platform-espressif32` v7.0.0 release declares ESP-IDF v6.0.0 rather than v6.0.2;
- overriding PlatformIO framework/tool packages would add a second compatibility surface that must demonstrate identical configuration, component resolution, host tests, target builds, flashing, monitoring, and CI results.

A later proposal to add PlatformIO must be a separate decision and demonstrate that it consumes the same pinned project without introducing a second configuration or dependency graph.

## Evaluation references

- [Sensirion SCD4x embedded I2C reference driver](https://github.com/Sensirion/embedded-i2c-scd4x)
- [Sensirion SCD4x datasheet](https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf)
- [Sensirion SCD30 datasheet](https://sensirion.com/en/media/documents/4EAF6AF8/61652C3C/Sensirion_CO2_Sensors_SCD30_Datasheet.pdf)
- [Sensirion SPS30 datasheet](https://sensirion.com/media/documents/8600FF88/64A3B8D6/Sensirion_PM_Sensors_Datasheet_SPS30.pdf)
- [Sensirion SGP30 datasheet](https://sensirion.com/media/documents/984E0DD5/61644B8B/Sensirion_Gas_Sensors_Datasheet_SGP30.pdf)
- [Bosch BME280 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf)
- [Bosch BMP280 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp280-ds001.pdf)
- [UK HSE guidance on using CO2 monitors](https://www.hse.gov.uk/ventilation/using-co2-monitors.htm)
- [WHO global air quality guidelines (2021)](https://iris.who.int/handle/10665/345329)
- [WHO housing and health guidelines](https://iris.who.int/handle/10665/276001)
- [US EPA guidance on indoor relative humidity](https://www.epa.gov/mold/mold-course-chapter-2)
- [ESP-IDF host applications](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/host-apps.html)
- [ESP-IDF pytest guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/contribute/esp-idf-tests-with-pytest.html)
- [ESP-IDF build-system and dependency-lock behavior](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/build-system.html)
- [PlatformIO ESP-IDF framework mapping](https://docs.platformio.org/en/latest/frameworks/espidf.html)
- [PlatformIO Espressif32 releases](https://github.com/platformio/platform-espressif32/releases)
- [Lopaka supported platforms and LVGL status](https://lopaka.app/pages/docs/platforms)
