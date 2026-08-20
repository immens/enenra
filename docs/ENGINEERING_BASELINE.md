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

## Engineering outcome priority

Correctness, clarity, and measured efficiency are the outcomes, in that order:

1. **Correct:** satisfy the accepted SRS behavior, ownership/lifetime contracts, failure semantics, and
   acceptance checks. An optimization or cleanup may not silently weaken them.
2. **Clear:** keep responsibilities cohesive, ownership and bounds explicit, names consistent, and the
   control/data flow direct enough to review. Beauty means low accidental complexity and a small honest
   surface, not the maximum number of patterns, classes, or layers.
3. **Efficient:** keep flash, RAM, stack, runtime work, and indirect dispatch appropriate for the MCU and
   measure material trade-offs. When behaviorally equivalent forms differ in resource cost, prefer the
   lower-cost form unless the alternative has a concrete maintainability benefit worth that measured cost.

SOLID, design patterns, static analysis, and size reports are tools for reaching these outcomes. None is a
standalone reason to refactor working code or create an abstraction. Evidence depth is proportional to the
cost and risk of the decision: a new seam needs a current variation point; a resource claim needs a
reproducible measurement; a readability claim must make the contract or flow materially easier to review.

## Embedded design principles

- Apply SOLID at public subsystem boundaries under the outcome priority above. Responsibility, extension,
  substitution, interface segregation, and dependency direction are review obligations under SRS
  `ARCH-016`; they are not a checklist and do not justify speculative framework layers.
- Prefer composition and value semantics. Use runtime polymorphism only for a stable replaceable contract
  such as a sensor provider/driver, evaluator, or platform adapter; registrations and objects remain
  statically owned and fixed-capacity.
- Use interface inheritance by default. Concrete polymorphic implementations are leaves, and shared
  implementation inheritance requires a documented invariant and measured benefit. Deep concrete class
  hierarchies, RTTI-based capability discovery, and heap-owned polymorphism are not accepted.
- Preserve identical ownership, lifetime, status, capacity, and timing semantics across production
  implementations and fakes. Hardware-independent behavior is exercised through common conformance tests.
- Keep test seams behind the same public contracts used by production consumers. Internal helpers are not
  promoted into public API solely to make a unit test convenient.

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
  excluded. The hidden `AQI_SENSOR_STATION` composition flag is selected by every enabled driver, while a
  project-owned analyzer verifies all driver integration points. Default-all and no-sensors target builds
  cover maintained integration and exclusion without an exponential flag matrix.
- The repository checks format, static diagnostics, project-owned allocation policy, header naming/file
  documentation, default target compilation, and optional-component exclusion. `CONTRIBUTING.md` owns the
  contributor-facing command set.
- Maintained target profiles compile for size (`-Os`) while retaining ELF debug information. The ordinary
  image compiles project logging at INFO and keeps ESP-IDF runtime per-tag mutation disabled, avoiding its
  linked-list/cache and RAM cost. An isolated development profile may compile DEBUG diagnostics for one
  selected stable project tag, a comma-separated set of tags, or all project-owned call sites;
  unselected owners and ESP-IDF subsystems retain the ordinary level, and raw/high-rate DEBUG call sites
  and strings do not enter the ordinary image. Paired clean profile builds
  report the complete image delta separately from component/object code, read-only data, and static RAM;
  dependency-closure delta is never presented as the size of one driver.
- Maintained ESP-IDF console-UART and monitor defaults are fixed at 576000 baud so a complete all-DEBUG
  multi-driver stream is not constrained by the earlier 115200 diagnostic transport. ESP-IDF's custom
  UART0 profile retains the reference GPIO43/GPIO44 pins so the non-default rate is represented in the
  generated configuration. Native USB Serial/JTAG remains the preferred secondary path and is
  independent of this UART rate.
- The target-side `system` diagnostic owner is compiled only by focused/all DEBUG profiles. It uses one
  statically owned, rate-limited sampler and direct ESP-IDF resource queries; it does not enter sensor or
  evaluator contracts and does not create a task or allocate. Internal heap, PSRAM, current station-task
  stack high-water mark, scheduler lateness, and station-cycle wall elapsed time provide bring-up
  evidence. Direct byte counts are accompanied by rounded current/peak utilization percentages, and the
  cycle wall total by its rounded observation-window share. Wall elapsed time includes bounded waits and
  diagnostic work and is never reported as global dual-core CPU utilization; enabling FreeRTOS run-time
  tracing requires a separate measured decision.

## Host-testable core

- Capability, metric, quality, aggregation, evaluator, and policy logic shall not expose FreeRTOS handles or ESP-IDF peripheral types in their public contracts.
- Time, sensor acquisition, storage, and event delivery are injected through narrow interfaces or test seams.
- Host tests use fake clocks, fake buses/sensors, deterministic ordered input sequences, and table-driven expected outputs.
- Hardware tests cover peripheral adapters and behavior that cannot be represented faithfully on the host.
- The current station view owns one complete fixed-capacity generation so presentation cannot observe
  fields mutating independently during the next aggregation pass. Assembly is serialized by the current
  station loop; a later concurrent renderer requires an explicit publication/synchronization decision.

Run core host tests with CMake and CTest. See `AGENTS.md` and `README.md` for commands.
Add pytest device tests once the hardware checks have defined inputs and expected results.

Host tests mirror production ownership: mandatory domain tests live below `tests/host/core/`, optional
driver tests below `tests/host/drivers/<family>/`, and genuinely reused fakes/helpers may move to a bounded
`tests/host/support/` seam. Nested CMake files own explicit executable entry points; the host root owns
shared production-library compilation and common warning/runtime policy.

### Host-test framework

Host tests use the vendored doctest v2.5.3 single header under `tests/host/third_party/`. It is an MIT-
licensed, host-only build dependency: CMake performs no network access, the checked-in header and license
have recorded SHA-256 values, and no ESP-IDF component includes or links it. The common host main is built
once and linked into the fourteen current CTest executables; both normal and ASan/UBSan profiles use the same
registrations and compile with exceptions and RTTI disabled.

The selection was measured on the current macOS host with AppleClang 21, C++20, a Debug build,
`-fno-exceptions -fno-rtti`, Unix Makefiles, one representative failing value comparison, and one build
job. Times are wall-clock seconds from clean candidate build directories and are comparison evidence, not
performance budgets:

| Candidate | License | Configure | Build | Failure run | Representative executable |
|---|---|---:|---:|---:|---:|
| doctest v2.5.3 | MIT | 0.84 s | 1.74 s | <0.01 s | 704,880 B |
| GoogleTest v1.17.0 | BSD-3-Clause | 0.97 s | 4.19 s | 0.01 s | 1,395,120 B |
| Catch2 v3.15.0 | BSL-1.0 | 0.63 s | 71.33 s | 1.12 s | 3,519,104 B |

All three produced a source location and both compared values. GoogleTest was rejected because its
separate libraries and roughly doubled representative binary/build cost did not add needed signal.
Catch2 was rejected because its compiled library and much larger clean cost are disproportionate here.
doctest is accepted because its assertion diagnostics replace opaque boolean/exit-code failures while
keeping offline ownership to one 362,930-byte header plus its license. Tests use named `TEST_CASE` entries and
independent `CHECK` observations; a representative intentional `CHECK_EQ(actual, expected)` failure
reported the exact source line and `CHECK_EQ(41, 42)` values. Future framework updates require a new
measured decision, hash/license review, and the full repository gate.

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
- Common orchestration sees immutable output and input descriptors, project-owned status/result values,
  bounded output batches and input updates, monotonic deadlines, health/diagnostic snapshots, and typed
  maintenance requests. It does not see sensor model classes, vendor structs, ESP-IDF handles, or raw
  register operations.
- Bus, clock, configuration, and persistence services are constructor-injected or supplied explicitly through project-owned interfaces. Tests substitute fakes without conditionally compiling a second driver implementation; measurements, operation status, and events leave the driver through one bounded result path.
- Initialization, readiness checks, measurement, maintenance, and recovery are bounded state-machine steps scheduled by the common scheduler. A sensor driver does not create a private recurring task or call an upper pipeline layer.
- Concrete drivers compose the fixed-storage `DriverLifecycle` value for the common consecutive-error,
  recovery-delay, and failed-reprobe policy. Device-specific command phases, conversion, warm-up, and
  deadlines remain in each concrete driver; the shared helper is not an implementation base class or a
  second scheduler.
- Driver failures use the common fixed-size `OperationError` status/context/detail value. The project-owned
  I2C seam returns a portable category plus opaque adapter-native numeric detail; driver policy uses the
  category, while runtime lifecycle diagnostics preserve the native result. Wire decoders preserve
  response-size, checksum, malformed-value, configuration, measurement-validation, and manufacturer-device
  distinctions instead of reducing them to one invalid-response Boolean. A bounded rejected-value event
  may retain an output index and raw scalar bits without retaining the source frame. The lifecycle snapshot
  retains its typed failure independently of rendered log text.
- Safe manufacturer status/error reads are modeled as an optional `DriverDiagnosticSnapshot` capability,
  not as a model branch in orchestration. SPS30 reads its Device Status Register once when recovery begins;
  unsupported drivers report the capability explicitly. Production, long-running, sleep-inducing,
  persistent, or otherwise disruptive self-tests require a separately accepted maintenance operation.
- Common orchestration serializes calls into each driver instance, and the I2C service serializes bus transactions across instances. Drivers need not implement hidden locking or re-entrant lifecycle methods.
- A driver input names a capability and purpose, never a producer. Common orchestration resolves the
  current canonical/derived value, retains provenance, validates the descriptor's quality/age/domain
  policy, and delivers a bounded update; drivers never call each other or query the aggregator.
- Runtime compensation and calibration references are distinct. Initial runtime inputs are optional and
  non-blocking; missing or rejected context does not stall acquisition, and input application never
  implies a persistent sensor write. Calibration references remain outside ordinary polling and require
  the separately accepted maintenance/configuration contract.
- Build the input dependency graph once after startup discovery or an explicit controlled rescan using
  fixed-capacity storage. Reject cycles and self-dependencies, retain independent sensor deadlines, and
  use topological order only to order ready producer/derivation/application work. Reuse the evaluator DAG's
  validation concepts where that reduces code, but do not force side-effecting driver operations through
  `EvaluatorPipeline` merely to share an abstraction.
- Optional driver components expose one narrow static registration seam and own their provider, concrete
  driver storage, protocol, and lifecycle phases. Product-level target composition owns platform bus
  endpoints, provider discovery, graph construction, independent deadline scheduling, aggregation,
  input delivery, evaluation, and bounded diagnostic output. This keeps model-specific code below the
  component boundary while avoiding a second framework or heap-owned service locator.
- Each driver component declares its provider, possible-instance, board-endpoint, source-descriptor, and
  input-descriptor contributions as hidden Kconfig metadata. The configured target sums those values into
  one compile-time profile used by the provider registry, runtime slots, input graph, aggregator, and
  station view. Independent product-wide sensor/source/input maxima are not maintained; metadata drift is
  rejected by driver-local assertions and the linear integration check.
- Provider/driver ownership, descriptor/view lifetime, and batch capacity remain explicit fixed-storage
  choices. Capacity exhaustion and invalid/cyclic topology are explicit startup outcomes, and repeated
  service calls do not depend on recurring heap allocation.
- The common provider registry stores the configured number of non-owning provider references in
  registration order. It rejects duplicate/full registration, filters candidates by their declared
  endpoint, permits one serialized bounded probe operation, continues after an isolated provider failure
  or negative match, and permits creation only from the positively matched provider. Provider and
  returned-driver lifetime remain the responsibility of the statically composed driver component.
- Until accepted-inventory persistence exists, every provider compiled into the product profile is
  available to startup discovery. The persistence/reconciliation slice under `Q-SENS-015` must make
  normal startup activate only providers required by the trusted inventory while a controlled
  rescan/replacement operation temporarily exposes the complete compiled set; the remaining decision is
  the mechanism and failure behavior, not whether to retain unused providers.
- The public source descriptor uses the SRS `uint16` priority contract, keeps capability metadata separate from source-specific range/freshness/performance evidence, and compares priorities only within one capability. `0` and `65535` are invalid sentinels; maintained-profile values come from SRS section 7.4 and are not compacted when a driver is disabled.
- The first concrete interface implementation shall include a reusable conformance fixture. A driver is not conforming merely because it builds or returns measurements from real hardware.
- The Bosch BME280/BMP280 component keeps the project driver/provider boundary and adapts the
  manufacturer SensorAPI's BSD-3-Clause integer compensation formulas as reviewed project-owned protocol
  code with attribution. It does not import the vendor transport/global-context layer or expose vendor
  types, and it remains covered by host vectors plus target profile measurements.
- The contracts are source-level C++ APIs for statically linked firmware, not a stable binary ABI or runtime plugin boundary. Any incompatible contract change requires an explicit contract-version change, migration of all implementations, and updated conformance tests in the same task.

## Time model

- Metric acquisition ordering, age, freshness, timeout, retry, and hysteresis use monotonic time.
- Project monotonic time is unsigned 64-bit milliseconds. Deadline addition uses the common saturating
  helper rather than unchecked arithmetic, and elapsed-time evaluation maps a backward discontinuity to
  invalid maximum age. The ESP-IDF adapter converts signed 64-bit microsecond uptime and restarts at
  boot/deep-sleep initialization; its physical limit is approximately 292 thousand years.
- Optional wall-clock/UTC metadata is separate and shall not alter monotonic age when time synchronization corrects the clock.
- A metric may be locally useful before wall-clock synchronization.

## Diagnostics

- The PoC includes a bounded in-memory event ring for significant lifecycle and recovery events, not measurement history.
- Event records include monotonic time, event ID, component/source identity, severity, and bounded typed context.
- The ring has an explicit compile-time/profile capacity, overwrites the oldest record on overflow, and increments an observable dropped/overwritten counter.
- UART records use concise stable owner tags independently of their stable event IDs. Current orchestration
  tags are `station`, `aggregator`, `evaluator`, and `driver_input`; sensor-owned records use the driver's
  stable family identifier such as `scd41` or `bosch_env`. Identity, raw source data, canonical selection,
  derived evaluation, and state transitions remain separate records rather than one mixed-source line.
- Records produced by one orchestration pass carry the same zero-padded `cycle` correlation value and a
  fixed-width `phase` field (`raw`, `canonical`, `input`, `evaluation`, and similar). This is the visual
  grouping mechanism; do not add separator-only records. Cycle zero is reserved for startup work.
- `DriverIdentity::driver_type` is a non-owning, statically stored, NUL-terminated family identifier. Its
  lifetime covers the driver and it is safe to use directly as an ESP-IDF log tag without allocation,
  copying, or model-specific branching in common orchestration.
- Raw per-device measurements and other high-rate detail are DEBUG diagnostics. Use
  `tools/idf-debug.sh <tag[,tag...]|all> ...` to compile one project owner, a related owner set, or all
  project-owned diagnostics. The `all` selector cannot be combined with other tags and does not raise
  ESP-IDF subsystem levels. Do not enable runtime tag mutation or move these records into the ordinary
  INFO profile merely for convenience.

## Display and UI

- Do not implement a custom widget/event/rendering framework.
- The core current-view boundary is one statically owned, fixed-capacity station model: live identified
  device identity/health records, unique canonical metrics, and the evaluator-owned attention snapshot.
  Its assembly is allocation-free and publishes only complete generations. It does not own layout,
  formatting, raw competing metrics, accepted-inventory persistence, settings, or maintenance commands.
- No display, input controller, GUI runtime, orientation, or buffer policy is selected for the active sensor-first profile.
- USB/UART diagnostics are a temporary hardware-development surface, not the final local UI and not a substitute for presentation contracts.
- A future UI shall keep display, input, and screen-model boundaries replaceable and shall select an established embedded GUI/runtime stack only after the target hardware is known.
- Lopaka may be used as an optional LVGL authoring/code-generation aid. Generated code is reviewed and checked in like handwritten code, contains no product/evaluator logic, and is not required to build the firmware. The original Lopaka design source shall be checked in if it becomes part of the maintained workflow.

## Dependencies and reproducibility

- ESP-IDF remains pinned to v6.0.2 unless a later explicit decision changes it.
- `THIRD_PARTY_NOTICES.md` is the repository-wide attribution register. Adding, removing, or updating
  incorporated third-party material updates that file in the same change and retains every required
  license/notice text plus a reproducible version or source pin. Research-only references are not listed
  as incorporated dependencies unless their material is copied or distributed.
- Keep the standard GPLv3 text in [LICENSE](../LICENSE). The [project notice](../README.md#license)
  specifies `GPL-3.0-only` for Enenra's original materials. Preserve the [disclaimer](../DISCLAIMER.md)
  and follow the [contribution terms](../CONTRIBUTING.md#distribution-status-and-third-party-material).
  Decide terms for future PCB and enclosure design files separately.
- Every third-party runtime dependency is pinned through an ESP-IDF component manifest and resolved lock file or by an equally reproducible reviewed source pin.
- Prefer a sensor manufacturer's maintained protocol driver or reference implementation when it fits ESP-IDF. A convenience wrapper is accepted only after reviewing its protocol coverage, blocking behavior, allocation model, error reporting, license, maintenance state, and testability.
- Third-party sensor/display types shall not leak into core data or driver contracts. Project adapters own identification, lifecycle, capability mapping, quality semantics, and diagnostics even when a library performs wire-level transactions.
- Generated dependency directories are not edited and are not committed; lock files are committed when they contain no machine-local paths.
- The repository provides one verified EIM bootstrap path and exact target-build, host-test,
  formatting, and static-analysis commands. Add hardware test commands when the first hardware test
  is defined.

## Developer and agent workflow

- The root `.editorconfig` is the shared editor contract for VS Code, CLion, and other
  EditorConfig-aware tools: UTF-8, LF, final newline, trimmed trailing whitespace, a 160-column editor
  limit, and language-specific indentation. The existing `.clang-format` remains authoritative for
  C/C++ layout and deliberately keeps its stricter 100-column limit. Vendored test-framework sources
  retain upstream formatting.
- The root `.gitignore` excludes machine-local IDE/OS state, ESP-IDF/CMake/compiler output, caches,
  temporary files, logs, coverage, and local secrets without excluding maintained defaults, manifests,
  lock files, or source. A tracked path that later matches these rules must be reported explicitly and
  removed in a reviewable change rather than hidden by the ignore rule.
- Ease of performing the correct operation is a P0 engineering concern for human contributors, cloud
  agents, and open local coding models. A required workflow shall be discoverable from the repository and
  shall work without prior conversation history or model-specific integrations.
- Repository validation has one staged entry point. The quick gate covers inexpensive iteration feedback;
  the full gate composes all maintained handoff checks. Focused scripts remain directly runnable for
  diagnosis, and the staged entry point invokes them rather than copying their policies.
- Checked-in target and host build commands request native parallel scheduling by default. The ESP-IDF
  wrapper selects Ninja unless the caller explicitly supplies another generator; host CMake build and
  CTest commands use their generator-managed parallel modes. No machine-specific worker count is stored
  in the repository, so native scheduling or the tool's documented environment override remains usable.
- The host suite has normal and ASan/UBSan profiles over the same production sources and CTest
  registrations. Sanitizers are development-only compiler instrumentation and do not enter the firmware
  dependency graph or target image.
- Prefer a new quality tool only when it contributes distinct actionable signal or materially simplifies
  the workflow at low setup, execution, suppression, and maintenance cost. Overlapping analyzers and hard
  metrics are not added merely to increase tool count.
- CI, when introduced, shall invoke the same checked-in validation entry point instead of maintaining a
  second hidden command graph. The pinned host-test framework remains subordinate to this workflow and may
  not create another dependency or command graph.

## Canonical build frontend

Native ESP-IDF `idf.py` v6.0.2 is the sole canonical build/test frontend (`DEC-036`). The checked-in
wrapper selects Ninja by default so target compilation uses its native parallel scheduler; an explicit
`-G`/`--generator` caller option remains authoritative (`DEC-081`). PlatformIO is intentionally absent
from the first scaffold.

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
