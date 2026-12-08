# PoC engineering baseline

Status: accepted implementation baseline

Last updated: 2026-09-05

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
stack, and latency release budgets are fixed by SRS `NFR-008` through `NFR-014`, `MEAS-005`, and
`UI-018`/`UI-019`; exact adapter blocking and watchdog bounds remain `Q-NFR-006`. The coding standard provides
safe guardrails without pretending those product budgets have been measured and accepted.

## Engineering outcome priority

Correctness, clarity, and measured efficiency are the outcomes, in that order:

1. **Correct:** satisfy the accepted SRS behavior, ownership/lifetime contracts, failure semantics, and
   acceptance checks. An optimization or cleanup may not silently weaken them.
2. **Clear:** keep responsibilities cohesive, ownership and bounds explicit, names consistent, and the
   control/data flow direct enough to review. Beauty means low accidental complexity and a small honest
   surface, not the maximum number of patterns, classes, or layers.
3. **Efficient:** keep flash, RAM, stack, runtime work, and indirect dispatch appropriate for the MCU and
   estimate material trade-offs before paying for target variants, then measure where the estimate can
   affect a budget or decision. When behaviorally equivalent forms differ in resource cost, prefer the
   lower-cost form unless the alternative has a concrete maintainability benefit worth that cost.

SOLID, design patterns, static analysis, and size reports are tools for reaching these outcomes. None is a
standalone reason to refactor working code or create an abstraction. Evidence depth is proportional to the
cost and risk of the decision: a new seam needs a current variation point; a resource proposal first needs
a bounded estimate of storage, cadence/work, ownership/stack, and dependency closure; an exact resource
claim needs a reproducible measurement only when the estimate is close to a budget, uncertain/nonlinear,
physically observable, or part of final acceptance. A readability claim must make the contract or flow
materially easier to review.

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

- `firmware/` is the single self-contained ESP-IDF project inside the product monorepository. Root-level
  `tools/` wrappers select it automatically; future maintained PCB, schematic, enclosure, or other
  product artifacts receive separate root subtrees instead of being mixed into the firmware build graph.
- Public cross-component headers remain under a component `include/` tree. Mandatory domain, shared
  infrastructure, product-service, and presentation components live under `firmware/core/`, `shared/`,
  `services/`, and `presentation/` respectively. Each optional sensor-family component uses the concise
  `firmware/drivers/<family>/` name; helpers used only by physical drivers live under `drivers/common/`.
  Private headers and implementations live together below their owner, and unnecessary private
  `include/`/`src/` mirrors are not used.
- `firmware/main/station/` owns product startup/composition/scheduling and immutable composition profile
  data; `firmware/main/platform/` owns private ESP-IDF adapters; `firmware/main/diagnostics/` owns target
  diagnostics. These private folders are responsibility boundaries, not new runtime layers.
- The `enenra` prefix remains on global C++ namespaces, public include paths, Kconfig symbols, and mandatory
  core components where it prevents collisions. It is not repeated in sensor-family component names or
  log tags whose repository and subsystem context are already unambiguous.
- Project C++ headers use `.h` and implementations use `.cpp`.
- ESP-IDF components use `SRC_DIRS` so production source additions do not require a per-file list. Host
  production libraries use CMake `CONFIGURE_DEPENDS`; test executable entry points remain explicit.
- Functional inclusion settings are limited to positive `ENENRA_DRIVER_*` sensor-family flags and the
  temporary OLED adapter. HMAC-backed project-NVS protection is an independent security profile. RGB,
  history, network, Web, diagnostics, configuration, inventory, and the other current product services
  are mandatory and expose no functional inclusion flag.
- Disabling a retained feature removes its implementation directories, composition calls, and inactive
  registrations from the configured target image. ESP-IDF v1 evaluates component `REQUIRES` before
  Kconfig, so an SDK dependency may remain in the build graph while its unreferenced code is linker-
  excluded. Station composition remains present and derives its fixed capacities from enabled drivers,
  while a project-owned analyzer verifies all driver integration points. The ordinary target enables drivers and
  disables SSD1306; one inverse no-sensors target disables drivers and enables SSD1306. Together they cover both
  remaining functional flag boundaries without an exponential matrix.
- The repository checks format, static diagnostics, project-owned allocation policy, header naming/file
  documentation, default target compilation, and driver/OLED exclusion. `CONTRIBUTING.md` owns the
  contributor-facing command set.
- Maintained target profiles compile for size (`-Os`) while retaining ELF debug information. The ordinary
  image compiles project logging at WARN and keeps ESP-IDF runtime per-tag mutation disabled, avoiding its
  linked-list/cache and RAM cost. Common target defaults and the mutually exclusive ordinary/debug logging
  choices live in separate checked-in fragments, so a Kconfig `choice` is initialized by exactly one
  profile rather than relying on one defaults file to override another. A separate development defaults layer compiles INFO/DEBUG diagnostics,
  enables per-tag control only in that image, and raises one selected stable project tag, a comma-separated
  set of tags, or all project-owned tags; unselected owners and ESP-IDF subsystems retain WARN, and
  INFO/DEBUG call sites and strings do not enter the ordinary image. The focused target-profile gate fingerprints
  Kconfig, CMake, profile defaults, product composition, integration checks, partitioning, and ESP-IDF identity.
  The driver/OLED and protected-storage checks share dependency lock and component manifest inputs.
  An unchanged fingerprint reuses the validated inverse driver/OLED evidence without invoking either extra build; a
  changed fingerprint incrementally rebuilds both profiles and refreshes attribution. Ordinary `check.sh full` keeps
  its primary target incremental. Explicit `check.sh full --clean` exercises every maintained build from a clean state,
  while profile `measure` mode always performs paired clean builds and reports the complete image delta separately from
  component/object code, read-only data, and static RAM. Dependency-closure delta is never presented as
  the size of one driver, and cached evidence is never reported as a fresh exact delta.
- Maintained ESP-IDF console-UART and monitor defaults are fixed at 576000 baud so a complete all-DEBUG
  multi-driver stream is not constrained by the earlier 115200 diagnostic transport. ESP-IDF's custom
  UART0 profile retains the reference GPIO43/GPIO44 pins so the non-default rate is represented in the
  generated configuration. Native USB Serial/JTAG remains the preferred secondary path and is
  independent of this UART rate.
- Platform/resource diagnostics are presentation-neutral and available on demand through enabled
  diagnostics clients rather than a serial-only DEBUG sampler. Request-time ESP-IDF queries report
  internal heap, PSRAM, and requesting-task stack evidence; one allocation-free 30-second station-loop
  accumulator reports scheduler lateness, serialized station-pass wall time, and station/main-task stack
  high-water evidence. This creates no sampler task or timer and does not enter sensor/evaluator contracts.
  Direct byte counts include bounded utilization percentages, while cycle wall share is never reported as
  global dual-core CPU utilization; enabling FreeRTOS run-time tracing requires a separate measured
  decision.
- Release resource checks use the smallest deployable application slot, not total flash: the ordinary
  image is limited to 75% of either 4 MiB slot. The maintained N16R8 partition profile reserves two
  complete OTA app slots plus selection/rollback metadata, but PoC still does not implement OTA
  transport or distribution.
- The maintained N16R8 target explicitly selects stable 80 MHz Octal PSRAM, matching the module's specified
  maximum. ESP-IDF's conservative 40 MHz default and experimental, temperature-sensitive Octal 120 MHz mode are
  excluded. Runtime comparisons use equivalent steady-state windows; one first-window maximum is not a throughput
  claim or sufficient attribution to PSRAM.
- After full initialization, configured internal heap and every recurring project-task stack retain at
  least 25% reserve. The ordinary connected composition configures the lifetime station/main task at
  8,192 bytes because nested system-NVS/netif/Wi-Fi/mDNS bring-up overflowed ESP-IDF's 3,584-byte default;
  the completed reference startup retained 4,976 bytes. Its 6,144-byte Web task retained 2,896 bytes.
  Core sensor/bus acquisition, aggregation/evaluation, current station publication, configuration/inventory/
  persistence transactions, RTOS/ISR/DMA state, and secret scratch do not depend on PSRAM for correctness.
  Profile-declared bounded bulk volatile stores may: the maintained target places trend buckets in external BSS in
  static PSRAM, and later weather forecast/hourly and selected-display framebuffer/cache storage follow the same
  policy. Pinned ESP-IDF objects explicitly annotated by their owning components as external-BSS-safe may share that
  region. Missing required external storage fails initialization rather than silently consuming internal heap.
- The final actual hardware composition must complete a 72-hour run without an automatic MCU reboot,
  watchdog, deadlock, or progressive resource exhaustion. Repeated component recovery remains bounded;
  a peripheral fault is not a whole-device reboot policy. A seven-day run is useful additional evidence,
  not a PoC gate.

### Task placement and evidence

Apply the accepted [DEC-175 table](DECISIONS.md#dual-core-task-placement-dec-175) through existing
ESP-IDF controls: `ESP_MAIN_TASK_AFFINITY_CPU1`, `LWIP_TCPIP_TASK_AFFINITY_CPU0`, MQTT task-core
selection, and the HTTP server's `core_id`. Set the existing main task's priority once on entry to
`app_main`; do not create a second station task or change ESP-IDF internals. Ordinary profile checks must
verify the generated values, not merely the defaults file. Future GUI work must retain the station's
higher priority and release current-model locks before rendering/transport.

`DEC-179` adds a static CPU0/priority-4 Weather transport
worker with a 6,144-byte internal stack. It blocks on its one-record command queue while idle, owns the HTTP
transport handles exclusively, and publishes stack/execution evidence through the platform diagnostic snapshot.
`DEC-182` adds a separate static CPU0/priority-4 MQTT owner with a 6,144-byte internal stack; native MQTT calls
never execute on the station. One immutable transport buffer in PSRAM has a fixed 12 KiB capacity, not history.

Platform diagnostics capture the calling task's observed core, effective priority, and runtime affinity
alongside request-time resource data; the station captures its own equivalent evidence only when a
30-second window closes. No task enumeration, sampler, runtime tracing, or persistent evidence is added.
Core/priority observations prove placement, not CPU utilization. Existing blocking work and shared
hardware remain subject to their independent contracts and `Q-NFR-006`.

## Host-testable core

- Capability, metric, quality, aggregation, evaluator, and policy logic shall not expose FreeRTOS handles or ESP-IDF peripheral types in their public contracts.
- Time, sensor acquisition, storage, and event delivery are injected through narrow interfaces or test seams.
- Host tests use fake clocks, fake buses/sensors, deterministic ordered input sequences, and table-driven expected outputs.
- Hardware tests cover peripheral adapters and behavior that cannot be represented faithfully on the host.
- The current station view owns one complete fixed-capacity generation so presentation cannot observe
  fields mutating independently during the next aggregation pass. Assembly is serialized by the current
  station loop. Product-level current-state consumers use only this complete `StationModel` generation;
  they do not rejoin driver, canonical, or evaluator state. A later concurrent renderer requires an
  explicit publication/synchronization mechanism that preserves the accepted 1-second observation bound.
- `StationModel` contains the bounded expected-capability set and one current health slot per accepted
  identity, including missing/replaced/unsupported devices. Enrollment/replacement remains owned by the
  inventory repository and startup/control orchestration. Presentation layout derives from accepted
  inventory and stays stable through reboot and ordinary recovery; compiled driver flags are
  capacity/support metadata, not the visible product composition.

Run core host tests with CMake and CTest. See `AGENTS.md` and `README.md` for commands.
Add pytest device tests once the hardware checks have defined inputs and expected results.

Host tests mirror production ownership: mandatory domain tests live below `firmware/tests/host/core/`,
optional driver tests below `firmware/tests/host/drivers/<family>/`, and genuinely reused fakes/helpers
may move to a bounded `firmware/tests/host/support/` seam. Nested CMake files own explicit executable entry points; the host root owns
shared production-library compilation and common warning/runtime policy.

### Host-test framework

Host tests use the vendored doctest v2.5.3 single header under `firmware/tests/host/third_party/`. It is an MIT-
licensed, host-only build dependency: CMake performs no network access, the checked-in header and license
have recorded SHA-256 values, and no ESP-IDF component includes or links it. The common host main is built
once and linked into the sixteen current CTest executables; both normal and ASan/UBSan profiles use the same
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
  input-descriptor contributions as conditional hidden Kconfig metadata, plus the number of instances
  this firmware tree can represent in accepted inventory even when that driver is disabled. The configured
  target sums the live values for provider/runtime/input/aggregator storage and the unconditional supported
  value for accepted-inventory and station-device storage. Independent product-wide maxima are not
  maintained; metadata drift is rejected by driver-local assertions and the linear integration check.
- Provider/driver ownership, descriptor/view lifetime, and batch capacity remain explicit fixed-storage
  choices. Capacity exhaustion and invalid/cyclic topology are explicit startup outcomes, and repeated
  service calls do not depend on recurring heap allocation.
- The common provider registry stores the configured number of non-owning provider references in
  registration order. It rejects duplicate/full registration, filters candidates by their declared
  endpoint, permits one serialized bounded probe operation, continues after an isolated provider failure
  or negative match, and permits creation only from the positively matched provider. Provider and
  returned-driver lifetime remain the responsibility of the statically composed driver component.
- Accepted inventory uses an explicit versioned, length-checked, CRC-protected binary schema and a bounded
  two-slot repository. A replacement is encoded into the inactive slot, committed by the storage adapter,
  reloaded, and accepted only when the complete incremented generation verifies. A missing record triggers
  atomic first enrollment through every compiled provider; normal startup with a valid record activates
  only inventory-required compiled provider families. Corrupt, incompatible, or unreadable storage is a
  distinct recovery outcome and is never silently erased or replaced. Core rescan/reconciliation supports
  complete proposed replacement, but the local diagnostics/UI command that invokes accept/reject is not
  wired yet.
- Inventory and configuration codecs share one allocation-free CRC-32/ISO-HDLC primitive and retain their
  existing little-endian checksum bytes. The helper is target-neutral and covered by the standard
  `123456789 -> 0xCBF43926` check value; record-specific codecs continue to own framing and validation.
- The current ESP-IDF adapter stores inventory in namespace `enenra_inv`, keys `slot0`/`slot1`, in the
  project-owned `enenra_data` NVS partition. Each complete NVS blob write is followed by `nvs_commit`; the
  repository adds the domain-level A/B generation and verification semantics above that adapter.
  Initialization does not auto-erase NVS on incompatible/no-free-page errors because doing so would
  incorrectly turn a storage fault into first-enrollment absence. Only first enrollment, accepted
  replacement, and explicit domain erase write inventory; measurements, logs, trends, and diagnostic
  events never do.
- `ProjectNvsPartition` exclusively initializes, deinitializes, and erases `enenra_data`; inventory and
  configuration adapters require its ready state before opening a namespace. The ordinary development
  profile uses explicit plaintext initialization. The positive `ENENRA_STORAGE_HMAC_PROTECTION` profile
  selects one key ID in range 0..5, verifies that the corresponding block is populated, `HMAC_UP`, and
  read-protected, derives a transient ESP-IDF XTS configuration, securely initializes only the project
  partition, zeroizes the derived bytes, and fails closed on every mismatch/error. Project production
  sources are mechanically rejected if they call NVS HMAC-key generation or eFuse-write APIs. ESP-IDF
  `efuse`/`nvs_sec_provider` are private build dependencies because component dependencies are resolved
  before Kconfig-conditioned source compilation; linker section elimination keeps unused protected calls
  out of the ordinary image.
- Inventory load reads the two bounded records sequentially through one 834-byte scratch blob, validates
  their internal schema/length/CRC, and selects the highest complete generation. There is no separate
  active-slot key: such a key would be another independently mutable commit point and could only be a
  hint because a missing, stale, or corrupt hint would still require validating both records. The bounded
  boot-only scan therefore keeps the complete recovery authority in each slot while avoiding a second
  encoded scratch buffer. A different future persistence domain shall select its transaction layout from
  its own record size, update frequency, and atomicity contract rather than inheriting this A/B form by
  default.
- The user-configuration domain is a separate versioned, length-checked, CRC-protected record in the
  `enenra_config` namespace, key `active`, on `enenra_data`. The current schema stores fixed entry metadata followed
  by one owned variable-value byte stream. Each enabled setting owner contributes both descriptor count
  and maximum value bytes through Kconfig, and CMake derives the exact compile-time arena/blob capacity;
  the current network component contributes four descriptors and 880 bytes, while RGB contributes one
  descriptor and one byte, system time contributes one descriptor and 64 bytes, system location contributes
  three descriptors and 104 bytes, and weather contributes five descriptors and 515 bytes. The current
  capacity is 21 descriptors and 2,387 value bytes. The generic Web mutation body excludes the
  four Wi-Fi descriptors and their value capacity because they have separate routes. The codec accepts
  exactly the current schema and
  reports every other version as incompatible. One NVS blob and `nvs_commit` provide the storage-level old-or-new
  record guarantee; this domain does not copy the inventory A/B layout. Missing configuration is initialized
  once from the validated product profile and persisted. Corrupt, incompatible, or unreadable state uses
  validated safe defaults while reporting a storage fault and is never silently erased; development
  hardware requires an explicit project-configuration erase/reinitialization after an incompatible change.
  A live update validates and applies a complete candidate before writing it; a failed write reapplies the
  prior active generation. Weather consumes committed settings so a failed write leaves its active
  acquisition and cache intact. Configuration writes occur only on first initialization or an explicit accepted
  change. Secret client reads expose only configured/unconfigured state; internal decoding uses caller-owned
  fixed storage. Until a release compatibility baseline is explicitly accepted, deliberate development-schema
  changes use a direct schema bump plus explicit project-data reinitialization; do not add aliases, fallback reads,
  migration paths, or obsolete branches merely to preserve current development data.
- The maintained `firmware/partitions.csv` keeps 32 KiB system `nvs`, 32 KiB project `enenra_data`, 8 KiB `otadata`,
  a reserved 128 KiB `coredump` partition, and two 4 MiB OTA app slots without a factory app. Unallocated
  flash is intentional future reserve and is not an implicit history, filesystem, or generic-state area.
- Project-owned persistent storage has versioned ownership domains for user configuration, accepted
  inventory, and concrete component-owned state. This taxonomy does not create an empty calibration,
  diagnostic-log, or generic sensor-state framework. Live configuration updates retain the
  previous active/committed generation unless validation, application, and persistence all succeed;
  restart-required candidates use a separate pending generation until startup promotes them.
- Factory reset clears every project-owned persistent application/settings storage domain and restarts automatic first
  enrollment. It does not erase executable/boot/recovery storage or write manufacturer-owned peripheral
  NVM. Configuration and inventory are independent of RTC validity; only a record with an explicit
  civil-age contract may depend on wall time.
- Measurements, the optional fixed 24-hour trend ring, text logs, and diagnostic events remain volatile
  and are never periodically checkpointed. Explicit state-changing transactions are power-loss-safe; an
  interrupted transaction selects either the previous or new complete generation after reboot.
- The public source descriptor contains producer facts only: source/capability identity, value type,
  freshness, and performance evidence. Concrete producers own device-specific admissible domains and
  initial quality rather than exposing numeric ranges for the aggregator to reapply. Product composition
  owns one ordered preference catalogue per capability and resolves the enabled table once to compact
  private ordinals; those ordinals are neither driver metadata nor stable/persisted/public values.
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
- `system_time` owns one 65-byte active IANA name and no task, timer, recurring object, allocation, or
  runtime file access. The pinned 2026f snapshot has 597 names and 93 unique POSIX rules. Generated
  deduplicated const pools plus 16-bit offsets occupy about 12.5 KiB flash and zero persistent RAM.
  Lookup is binary and occurs only at initialization or an explicit configuration transaction.
- The official IANA archives, URLs, and SHA-256 values are pinned by `tools/update-time-zones.py`. That
  explicit networked maintenance command regenerates the reviewed CSV; ordinary offline builds run only
  `tools/generate-time-zone-table.py` through CMake. `tzcode` is not a target dependency or Git submodule.

## Diagnostics

- The PoC includes a bounded internal-RAM event ring for significant lifecycle and recovery events, not
  measurement history. Its 32 records are each capped at 64 bytes; ring metadata keeps the complete object at
  approximately 2.1 KiB, too small to justify a PSRAM dependency.
- Event records include monotonic time, event ID, component/source identity, severity, and bounded typed context.
- The ring has an explicit compile-time/profile capacity, overwrites the oldest record on overflow, and increments an observable dropped/overwritten counter.
- The complete ring and all text logs may disappear on reset or power loss. They are not copied to
  non-volatile storage; an external development monitor may capture UART output during acceptance.
- UART records use concise stable owner tags independently of their stable event IDs. Current orchestration
  tags are `station`, `aggregator`, `evaluator`, and `driver_input`; sensor-owned records use the driver's
  stable family identifier such as `scd4x` or `bme280_bmp280`. Identity, raw source data, canonical selection,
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
  ESP-IDF subsystem levels. The diagnostic image enables ESP-IDF per-tag control only to apply that
  build-time project selection. The ordinary image retains no runtime tag mutation and no INFO/DEBUG
  records. A discovered driver's `DriverIdentity::driver_type` configures its selected family tag directly,
  so adding a driver does not require another central diagnostic-tag registration point.

## Display and UI

- Do not implement a custom widget/event/rendering framework.
- The core current-view boundary is one statically owned, fixed-capacity station model: live identified
  device identity/health records, unique canonical metrics, and the evaluator-owned attention snapshot.
  Its assembly is allocation-free and publishes only complete generations. It does not own layout,
  formatting, raw competing metrics, accepted-inventory persistence, settings, or maintenance commands.
  It is nevertheless the sole current-state input of presentation; presentation does not poll or merge
  the owning upstream stages independently.
- Waveshare 29318 in portrait 320x480 orientation is the selected local display/touch target. LVGL 9 behind
  project display/input/screen-model boundaries is the selected GUI runtime, with official `esp_lvgl_port` on
  ESP-IDF and an exact-resolution SDL host simulator as the ordinary layout/input workbench. Shared presentation
  code is named `display`/`DisplayUi`; hardware product names remain confined to concrete target adapters,
  hardware profiles, wiring, and evidence. The first render-path slice uses a CPU1/priority-4 GUI task with a
  6,144-byte internal stack, two 320x20 RGB565 DMA buffers in PSRAM (25,600 bytes total), and LVGL's fixed
  65,536-byte built-in pool in external BSS. It adds no full framebuffer. Product-page framebuffer/cache and
  renderer-state placement remain measured target work under `Q-HW-002`. The
  temporary 128x64 SSD1306-compatible development output stays a separate fixed-summary adapter.
- Product current-state output adapters are build-selected `StationModel` subscribers. A display/UI
  subsystem, the on-board RGB LED, Web status, and MQTT publishers own different projections/transports
  of the same complete generation and do not inspect upstream driver/evaluator state. Publication shall
  not perform output I/O inline. Subscribers that require only current state may coalesce older
  generations rather than queue/copy them. Static composition does not require runtime plugin discovery,
  dynamic callback registration, or allocation. A display page normally remains internal to the one UI
  subscriber. The implemented RGB output separates a host-tested pure model projector from an ESP-IDF
  RMT adapter, uses the existing scheduler rather than a private task/timer, and owns a fixed
  `3 * pixel_count` payload. The maintained profile drives one on-board pixel on GPIO48. A fixed 320-entry
  physical 8-bit intensity table supplies each 10 ms frame of two guaranteed 3.2-second perceptually
  shaped dim-blue startup cycles from zero to zero; fixed physical progress tables directly index the
  1.2-second environmental-base and 400 ms overlay edges at the same 100 Hz cadence. There is no temporal
  dithering or residual quantizer, so stable zero table entries cannot alternate with level one. Runtime
  work is limited to three bounded integer endpoint blends for a transition frame; unchanged output frames
  are skipped. One RMT completion callback clears a lock-free pending flag so a busy
  channel schedules a retry without blocking or producing an expected-timeout error. Discovery waits
  service output deadlines. Startup and the first base
  transition are exclusive, after which a queued overlay starts from phase zero. Recovery emits one pulse
  per 30 seconds and persistent fault emits two pulses per 60 seconds; a new post-startup fault begins
  immediately while the environmental base occupies most of each repeat period. The adapter retains
  bounded post-projection master-brightness scaling, but the maintained open-bench profile is 100% after a
  35% physical trial made 8-bit steps more visible. These choices avoid runtime floating point and private
  scheduling objects; ordinary same-state model publication does not restart an effect.
  Environmental/recovery/fault projection and the mapping are fixed by `DEC-092`/`DEC-096`/`DEC-097`.
- The temporary SSD1306 output follows the same complete-generation boundary but owns a separate pure
  `Ssd1306SummaryProjector` and private U8g2 target adapter. Every abbreviation, rounding rule, quality
  token, hardware-health reduction, and row choice stays inside that module; no display-oriented field or
  transformation is added to `StationModel`, evaluator, metrics, or drivers. The adapter uses a 128-byte
  page buffer, bounded transfer/latest-frame storage, the existing scheduler, at-most-1-Hz changed-frame
  service, and no project-owned allocation/task/queue/timer. Missing or failed output hardware remains
  non-fatal and independent of sensor inventory and environmental state.
- Materializing every base/overlay color-pair frame would duplicate the same progress curve into roughly
  7 KiB of tables, while the retained endpoint blend performs only three small integer operations on sparse
  100 Hz transition frames. This estimate rejects the larger representation without running a build
  matrix; exact target attribution remains a final-gate measurement rather than a prerequisite for the
  design choice.
- The current physical-table RGB image is `276,128 B`, 384 bytes smaller than the preceding
  fixed-point/quantized candidate and leaves 93% of either 4 MiB OTA slot free. Earlier clean maintained
  profiles with the same five sensors attributed `25,968 B` of binary, `539 B` of
  static data/BSS, and `4,697 B` of executable DIRAM to the complete RGB/RMT/DMA dependency closure. The
  earlier `librgb_status.a` itself contributed 3,829 bytes; the RMT/DMA platform closure still dominated.
  That component delta remains historical comparison evidence; a separate no-RGB variant is not rebuilt
  solely to refresh it when the theoretical choice is already clear and the complete default image is far
  inside its slot budget.
  One one-pixel WS2812 transmission occupies approximately 109 microseconds, so continuous 100 Hz updates
  consume at most about 1.1% of the RMT channel's wall time before identical-frame suppression. CPU work
  remains bounded integer endpoint blending and is not presented as a measured global CPU
  percentage. Each additional configured pixel adds exactly three bytes to the fixed payload and about
  30 microseconds of WS2812 wire time per update; enclosure power is expected to dominate before compute
  or storage does.
- The local display is read-only for configuration (`UI-041`/`DEC-200`); display-related settings are
  Web-owned. Separately approved maintenance/recovery operations do not imply editable settings.
  The local Web client exposes
  the complete enabled registry through both LAN and captive access, but it does not own validation or
  persistence. Captive access changes network reachability only and shall reuse the same UI, handlers,
  authentication, confirmation, and service contracts rather than become a reduced setup application.
- The implemented Web slice pins Preact, uPlot, TypeScript, Vite and `@preact/preset-vite` in the
  Web manifest. Human-readable ES2022 TypeScript/HTML/CSS, configuration,
  and `package-lock.json` are authoritative. The target build runs `npm ci`, type checking, minification,
  deterministic gzip, and C++ embedding; generated distribution/arrays remain ignored. The full gate
  builds twice into independent temporary roots and requires byte-identical output. No CDN or runtime
  external asset service exists. The documented HTTP API is private and unversioned: firmware and bundled
  client are one compatibility unit and unsupported external clients create no maintenance obligation.
- Shared presentation tokens now live in `firmware/presentation/design_tokens/tokens.json`; its adjacent guide
  documents the flat format, generation and consumer boundaries. A Python-standard-library build-time emitter
  produces Web CSS, the local DaisyUI theme values, and standalone RGB888 C++ constants. Vite and
  target CMake include generation dependencies. The Web chart resolves the generated CSS colors and
  the display projection consumes RGB888 constants. RGB drive policy is independent of panel tokens.
- The implemented Web styling pipeline keeps Preact/Vite/uPlot and consumes the shared tokens. The pinned
  Tailwind CSS/`@tailwindcss/vite` and DaisyUI build tools add no browser runtime. Tailwind scans only
  `firmware/web/src`; DaisyUI disables built-in themes, uses the visible `d-` prefix, and emits only the families
  fixed by `DEC-164` and `DEC-214`. Direct stock components and layout utilities are the default. The sole additional class map
  translates bounded presentation tones to complete literal class strings; runtime API values never construct
  utility names. Project CSS is limited to global typography/background plus the uPlot canvas and long diagnostic
  hash. No page- or service-named styling wrapper aliases Daisy classes, and no custom widget framework exists.
- Current Web state uses non-overlapping visible-page `fetch` polling at no more than 1 Hz with entity
  validation, hidden-page scheduling suspension, and capped retry. Already accepted short reads finish instead
  of resetting their TCP sockets on visibility changes; a ten-second complete-read deadline aborts a hung
  header/body receive and allows recovery (`DEC-182`).
  Changes to the browser or target HTTP lifecycle follow the
  [shared observation and ownership checklist](CODING_STANDARD.md#web-observation-and-http-ownership).
  On-demand diagnostics routes are fetched sequentially because ESP-IDF dispatches them on one synchronous HTTP
  task. The visible Status page waits for a current model and loads the compact history catalogue.
  The 24-hour disclosure loads one selected series, refreshes it at five-minute intervals, and cancels
  superseded, closed or hidden work. Settings suspends the station poll and reads the active registry
  on entry. It owns separate owner-password, credential and IP/time forms. The
  target merges either network draft with the authoritative other half before the same bounded
  trial/commit owner. The allocation-free encoder
  owns one 256-byte chunk. History, station and overview share a 1 KiB PSRAM send buffer. History holds
  one bucket copy and configuration holds one fixed snapshot copy, releasing their mutexes before
  HTTP sends. ESP-IDF's synchronous server is bounded to 35 routes,
  six sockets, a 6,144-byte stack, and 5-second send/receive timeouts. Project-owned target-adapter state
  fits a 28 KiB compile-time bound for `TargetState` and the single scrubbed mutation body. Endpoint
  limits remain independent and size that buffer through their maximum. Current image and generated-asset
  evidence is recorded in `STATUS.md`;
  final connected-hardware evidence must still measure SDK-owned HTTP heap and concurrent behavior.
- The first network implementation slices are project-owned, host-testable value/policy and
  configuration components. They own fixed-capacity IPv4/SNTP validation, device-name derivation,
  reconnect timing, captive candidate/handover state, and one bounded Personal station profile without
  ESP-IDF types, tasks, queues, or radio I/O. Three maximum-length SNTP names dominate the exact 784-byte
  encoded IP/time value; SSID, passphrase, hidden flag, and that value contribute 880 setting bytes total.
  Validation is bounded to one complete settings transaction. Public reads redact the passphrase to only
  configured/unconfigured. Network, history, Web, and their ESP-IDF dependency closure are part of every
  maintained product composition; there is no service-selection helper or second build graph. The
  ordinary development profile may persist credentials in explicitly
  reported plaintext project NVS; only a maintained release credential/protection claim remains prohibited
  until the accepted HMAC-NVS path is provisioned and verified.
- The network runtime slice adds a fixed coordinator over `INetworkPlatform` and `INetworkEntropy`. Station
  and captive state remain orthogonal; a usable candidate IP is not authoritative until the configuration
  owner confirms its atomic commit. The ESP-IDF adapter keeps driver credentials in RAM, translates
  DHCP/static IPv4 and typed link failures, and bridges the SDK event task through an eight-entry static
  ring consumed at most eight records per service step. Project code adds no task, timer, or allocation.
  The target adapter now also owns fixed captive-URI and SNTP-name storage, advertises its AP address as
  DNS, and services bounded wildcard IPv4 DNS plus an unknown-HTTP redirect while captive access is
  active. It deliberately does not advertise the HTTP root through DHCP option 114 because that option
  identifies an authenticated HTTPS CAPPORT API, which Enenra does not provide. The official
  `espressif/mdns` pin is recorded in [the component lock](../firmware/dependencies.lock). The managed
  mDNS responder retains its default 4,096-byte
  internal task stack and SDK-owned heap; ESP-IDF SNTP owns its small service allocation without a project
  wait semaphore. These costs are part of the mandatory product graph. Ordinary
  development composition requires local captive-passphrase presentation but is independent from the
  HMAC-NVS release provisioning path.
- The station-network commit bridge remains project-owned after reviewing official
  `espressif/network_provisioning` 1.2.x and `espressif/esp_wifi_service` 0.5.x. The former owns a separate
  SoftAP/BLE `protocomm` provisioning/session protocol; the latter owns multiple profiles, stores,
  selection/scanning policy, provisioning transports, DNS/Web routes, and automatic startup. Neither can
  express Enenra's one-profile rule and shared `ConfigurationService` generation/rollback boundary without
  replacing the existing captive/LAN and persistence graph. The maintained implementation therefore reuses
  pinned ESP-IDF `esp_wifi`/`esp_netif` below `INetworkPlatform` and owns only the fixed-state operation that
  joins usable-IP trial completion to one atomic project configuration commit.
- The station-network HTTP implementation reuses the pinned SDK's `esp_http_server`, the existing
  mutation guards/owner authorization, and a target-private static mutex around one depth-one mailbox.
  `xQueueCreateStatic()` was reviewed but would add a second queue object without improving the required
  latest-state handoff; no FreeRTOS type enters the public contract. Official `espressif/json_parser`
  1.0.3 and the ESP-IDF REST example's dynamic `cJSON` were rejected for the same exact-decoding,
  duplicate/unknown-field, body-scrubbing, and bounded-host-test mismatches as owner-password mutation.
  `web_status` instead owns one private allocation-free complementary `JsonReader`/`JsonWriter` lexical
  pair reused by explicit endpoint schemas; it is not a DOM or generic object-mapping framework.
- The Open-Meteo transport assessment under `DEC-182` and corrected by `DEC-191` reuses the pinned SDK's ESP-TLS asynchronous steps,
  the native HTTP parser and configured x509 certificate bundle. `esp_http_client` was rejected because
  progressing input can keep its convenience loops running beyond a caller-level deadline. `DEC-179`'s
  static CPU0 worker and two fixed one-record queues remain. The pinned connector receives the complete
  remaining 15-second request deadline as one bounded native step because a short timed-out `select()` mutates
  its retained descriptor sets; later record progression, overflow and the final success boundary remain
  generation/deadline checked. Synchronous DNS/connect can delay only that worker. Native
  `MBEDTLS_DYNAMIC_BUFFER` releases consumed record buffers to limit the
  measured handshake peak; record-size limits, internal allocation and certificate validation are unchanged.
  No official Espressif Open-Meteo or generic fixed weather-worker
  component exists. Registry `espressif/json_parser`/`json_generator` and dynamic `cJSON` were rejected
  because they would create a second JSON ownership model without improving the existing allocation-free,
  exact, host-testable reader/writer pair. Project code therefore owns only the fixed provider URL/payload
  mapping, typed result policy, and non-owning adapter; ESP-IDF owns socket/TLS/client allocations. The
  4 KiB response scratch, fixed current/six-record forecast cache, provider result scratch and Web publication/
  request snapshot storage are placed in PSRAM. Station control and its publication scratch remain internal.
  The worker adds a 6,144-byte internal static stack and
  less than 1 KiB of static RTOS/control storage; it adds no project heap allocation and no idle polling.
- Clang-Tidy uses one non-product maximal source profile: it selects the HMAC-backed project-NVS path and
  `all` project diagnostics while retaining the mandatory product graph. Diagnostic compile definitions
  apply only to project components with project logging, never to ESP-IDF components. This makes static
  analysis see code compiled out of ordinary WARN firmware. The focused GCC protected-storage check keeps
  ordinary logging and the same product graph. Run it after changes to the
  protected storage path, its Kconfig/CMake or dependency boundary, and before release/sign-off. Default
  and no-sensors target checks vary only driver/OLED inclusion and derive every sensor capacity from those
  settings; Web/network/history inclusion no longer creates another profile dimension.
- Web mutation authorization is per atomic request, with no login, account, cookie, token, or server
  session. One password prompt covers the largest coherent dirty configuration generation; disruptive,
  password, firmware, maintenance/destructive, and locally confirmed operations remain separate. An
  unset password intentionally permits mutations but requires a persistent warning. JSON-only custom-
  header/same-origin checks remain mandatory even in that state.
- Owner-password verification uses the exact `SEC-005` PBKDF2-HMAC-SHA-256 record and the single fixed
  volatile throttle from `SEC-006`. The password enters only a bounded JSON body. Project-owned password,
  derived-key, and comparison buffers are fixed-capacity and explicitly zeroized; no project pepper,
  per-client/IP table, flash-backed failure counter, or runtime work-factor calibration is permitted.
  Salt generation occurs only after platform cryptographic entropy is ready. Verification runs in the
  bounded HTTP execution context, never in the station task, and does not justify another recurring RTOS
  task. A materially changed CPU frequency, ESP-IDF/PSA backend, or crypto implementation requires a
  target timing check and an explicit versioned-record migration decision rather than silent recalibration.
- The owner-credential component assessment uses the pinned ESP-IDF v6.0.2 Mbed TLS/TF-PSA Crypto
  implementation directly: `psa_generate_random`, `PSA_ALG_PBKDF2_HMAC(PSA_ALG_SHA_256)`, the official
  key-derivation setup/cost/salt/password/output/abort sequence, `mbedtls_ct_memcmp`, and
  `mbedtls_platform_zeroize`. The pinned ESP-IDF WPA-supplicant PBKDF2 test/application source was the
  sequence reference. No registry dependency or project cryptographic primitive is warranted; project
  code owns only the product-specific 64-byte record, storage/status mapping, lifecycle, and throttle.
  RNG use remains gated on valid platform entropy; Web mutation runs only after Wi-Fi/AP startup, while
  credential loading and PSA initialization consume no random data.
- The owner-password HTTP assessment reuses pinned ESP-IDF v6.0.2 `esp_http_server` request/header/route
  facilities and its synchronous bounded handler model. Official `espressif/json_parser` 1.0.3 was
  inspected but rejected for this endpoint: its static-token mode is allocation-free, while its string
  getter returns escaped token bytes and leaves exact unescaping, duplicate/unknown-field rejection,
  secret scrubbing, and the standalone host contract project-owned. ESP-IDF's official REST example uses
  dynamically allocated `cJSON`, whose object/string lifetime and ordinary deletion do not meet the
  fixed-capacity zeroized-secret boundary. `web_status` therefore owns only a strict three-schema parser,
  complete in-place JSON string decoder, anti-forgery policy, and result mapping; it is not a general JSON
  framework.
- The maintained release uses HTTP-only local Web plus HMAC-based NVS encryption and deliberately preserves
  unrestricted owner reflash/debug access; do not add TLS, general Flash Encryption, hardware Secure Boot,
  or debug-disable fuses to imply a stronger boundary. Do not designate a build accepting persisted secrets
  as a maintained release before the HMAC NVS provisioning/readout path is verified. An explicitly labelled
  plaintext development build may persist development credentials without an at-rest protection claim.
  The 3,200-iteration setting is an embedded latency bound
  measured at approximately 402 ms on the 160 MHz reference target under this narrow threat model, not a
  substitute for generic server password-hashing guidance.
- No automated build, boot, factory-reset, test, or flash command provisions an eFuse key. The protected
  adapter consumes only a previously provisioned key and the current target has not been provisioned.
  Exact block selection, owner-run burn command, pre/post readout, plaintext project-data erase/enrollment,
  and passive-flash evidence remain `Q-SEC-003`; no maintained release may accept persistent credentials
  before that procedure passes. Factory reset erases project data only and never alters eFuse state.
- The mandatory volatile history service is outside core/evaluators and consumes only complete `StationModel`
  generations. Its maintained profile is exactly 288 five-minute buckets for ten canonical metrics,
  uses a 160-byte columnar bucket (46,080 bytes for the ring) and stays below the 48 KiB compile-time
  storage guard including active metadata. Its bucket backing store is statically placed in external BSS in PSRAM on
  the maintained target and receives normal BSS zero initialization; small hot metadata and caller-owned transfer
  copies stay internal, host tests use ordinary static storage, and neither path uses project-owned dynamic allocation
  or per-client backlog. It is completely lost on reset. Long-term history remains external.
  The API can stream one selected complete series or its newest suffix without changing the stored ring;
  a query-free request is the compact fixed catalogue. Ordinary Status loads one full-day metric only after
  a current model and catalogue exist.
- Main/detail physical readability targets are approximately 1.5 m/arm's length, with 4/2.5 mm glyph
  x-height, 9 mm square touch targets, and 4.5:1 ordinary/3:1 large-text contrast verified on the selected
  display. Warm-up/recovery/stale/missing-device rendering follows `UI-028`; stale values cannot masquerade
  as current and fallback data cannot suppress accepted-device health faults.
- USB/UART diagnostics are a temporary hardware-development surface, not the final local UI and not a substitute for presentation contracts.
- The UI keeps display, input, and screen-model boundaries replaceable. It uses stock LVGL widgets, layout,
  styling and event facilities plus only a small project semantic component set; it shall not grow a second
  widget/event/layout framework or put product/evaluator rules into generated GUI code.
- The repository stores human-readable token, font, icon, image, and optional visual-authoring sources and
  reproducibly generates compiler input. Opaque hand-maintained binary arrays are prohibited. The SDL simulator
  and target consume the same screen/component sources and exact portrait 320x480 geometry.
- `UI-039` / `DEC-196` use selected MDI 7.4.47 and Weather Icons 2.0.12 SVGs under
  `firmware/presentation/icons/`. Its catalogue pins source integrity and semantic IDs, and generates
  one Web sprite plus const LVGL A8 masks. resvg-wasm 2.6.2 is an exact-lockfile host-only renderer.
  The source and [maintenance guide](../firmware/presentation/icons/README.md) own the generation workflow.
- EEZ Studio may be used as an optional LVGL visual-authoring aid. Its project source and reviewed generated source
  are checked in only if adopted; EEZ is never required for an ordinary firmware/simulator build or authoritative
  over project contracts. LVGL Pro Editor is not the maintained baseline because its commercial-use/free-CLI terms
  do not fit the open reproducible workflow. Lopaka is no longer the planned LVGL authoring path.

## Dependencies and reproducibility

- **Mandatory official-component gate:** before applicable ESP32 platform, protocol, driver, UI-runtime,
  storage, security, or build-infrastructure implementation, inspect the relevant official Espressif
  Component Registry entries and the exact pinned ESP-IDF source/examples. The active task packet records
  the exact candidates and `use`/`adapt`/`reject` result before production code begins. A missing or
  post-hoc entry is a workflow failure. Broader manufacturer and third-party search remains proportional
  to the likelihood and consequence of an established alternative.
- The firmware manifest owns the exact ESP-IDF release. Its selection and matching tools advance
  through the scheduled dependency review (`DEC-180`, `DEC-217`).
- `THIRD_PARTY_NOTICES.md` is the repository-wide attribution register. Adding, removing, or updating
  incorporated third-party material updates that file in the same change and retains every required
  license/notice text plus a reproducible version or source pin. Research-only references are not listed
  as incorporated dependencies unless their material is copied or distributed.
- Keep the standard GPLv3 text in [LICENSE](../LICENSE). The [project notice](../README.md#license)
  specifies `GPL-3.0-only` for Enenra's original materials. Preserve the [disclaimer](../DISCLAIMER.md)
  and follow the [contribution terms](../CONTRIBUTING.md#distribution-status-and-third-party-material).
  Decide terms for future PCB and enclosure design files separately.
- Every third-party runtime dependency is pinned through an ESP-IDF component manifest and resolved lock file or by an equally reproducible reviewed source pin.
- Incorporated generated standards data may instead use a checked-in human-readable snapshot whose
  official release URL and integrity hashes are pinned in its explicit updater. Normal builds must remain
  offline; the snapshot, retained upstream terms, updater, and generated compiler input change together.
- Web npm runtime/build dependencies are exact direct pins with one lockfile-resolved transitive graph.
  `npm ci` is the only maintained installation path; ignored `node_modules` and generated assets are not
  edited or committed. Runtime Preact/uPlot license texts are retained beside the Web sources and every
  direct dependency is registered in `THIRD_PARTY_NOTICES.md`.
- When the accepted Tailwind/DaisyUI migration starts, their exact direct pins, lock graph, distributed generated
  CSS license obligations, and retained upstream license texts enter the same dependency/notice gate. Optional
  upstream agent skills are local authoring aids only: they are not checked-in build inputs, requirements,
  or authority over the SRS and project component boundary.
- Project workflows shared across tools use the open Agent Skills `SKILL.md` format under `.agents/skills/` without
  host-specific metadata. They provide progressive task routing and cannot override `AGENTS.md`, the SRS, or accepted
  decisions. Copied third-party skill material follows the normal source-pin, license, and notice policy.
- U8g2 is pinned to an exact upstream git revision for the temporary OLED adapter. ESP-IDF v6 project
  configuration cannot reliably make first-time git dependency discovery conditional on a project Kconfig
  symbol, so the managed component remains discoverable in both configured graphs. Conditional local
  source registration and linker exclusion are the maintained firmware-cost contract: the disabled graph
  compiles neither project OLED source and links no U8g2 symbol. The profile gate verifies both facts.
- Before substantively implementing reusable infrastructure or a protocol for which an established
  implementation could reasonably exist, perform a bounded existing-component assessment. This includes
  serializers/parsers, cryptography, compression, protocol codecs, hardware drivers, UI/runtime
  facilities, and build tooling; it does not include local product policy, a one-use value transformation,
  or a trivial adapter around an already selected API.
- Search in this order: the pinned language/toolchain and ESP-IDF graph; official Espressif components and
  maintained upstream/manufacturer repositories; then mature maintained third-party components. Prefer
  the original maintained repository over a repackaged registry entry when it provides better source,
  history, tests, examples, and license evidence. A registry listing or official publisher is evidence of
  provenance, not automatic evidence of project fitness.
- Complete the assessment before choosing project-owned implementation. Record the strongest relevant
  candidates, exact reviewed versions/sources, and a concise use/adapt/reject result in the active task
  packet. Evaluate required behavior and edge cases, standards compliance, bounded-memory/allocation and
  blocking model, stack and dependency closure, error propagation/cancellation, streaming and input
  ownership, host testability, maintenance state, security exposure, license/attribution, reproducible
  pinning, and optional-feature exclusion. Estimate target cost before creating measurement variants.
- Reuse is not a goal by itself. Select an existing component when it reduces correctness or lifecycle
  risk without violating project contracts. A narrow project-owned implementation is acceptable when the
  strongest candidate has a concrete material mismatch; record that mismatch and test the behavior that
  justified ownership. Do not wrap most of an unsuitable component merely to claim reuse, and do not
  introduce a dependency whose closure and adapter are less cohesive than the required implementation.
- Review a sensor manufacturer's maintained source repository alongside current product documentation
  whenever one exists, and pin the exact audited revision in the driver README. Prefer the source
  repository to a repackaged component-registry entry because it exposes history, tests, examples,
  license, and generated protocol code. Compare identity, framing/checksums, conversion/compensation,
  ranges, timing, lifecycle, status/error access, maintenance, and persistence; resolve or document every
  material difference. An official implementation may be used directly only after its blocking behavior,
  allocation model, error reporting, license, dependency closure, maintenance state, and testability fit
  the project boundary. This driver-specific audit specializes rather than replaces the general
  existing-component assessment above.
- Third-party sensor/display types shall not leak into core data or driver contracts. Project adapters own identification, lifecycle, capability mapping, quality semantics, and diagnostics even when a library performs wire-level transactions.
- Generated dependency directories are not edited and are not committed; lock files are committed when they contain no machine-local paths.
- The repository provides one verified EIM bootstrap path and exact target-build, host-test,
  formatting, and static-analysis commands. Add hardware test commands when the first hardware test
  is defined.

### Scheduled dependency maintenance (`DEC-180`)

At task selection, consult the dated checkpoint in `docs/audits/README.md`. Review dependencies every 30 days
at the next active task transition, and earlier on a phase/release boundary, a dependency or exposure-changing
configuration change, or a relevant upstream security advisory. No idle-project background job is implied.
Routine checks/builds remain reproducible and do not query the network for latest versions.

The review covers the exact ESP-IDF release and bundled forks/submodules; managed components; incorporated
manufacturer/display sources and algorithms; Web runtime and build packages; pinned host tools; and generated
data such as IANA time zones. Authoritative inventories remain the existing manifests, locks, source pins,
bootstrap/tooling files, and notices, not a second hand-maintained version catalogue.

Use official release notes/advisories and exact sources. For each material candidate record `update`, `retain`,
or `defer` with reason, affected features, and a concrete follow-up. Distinguish compiled/linked/enabled/reachable
paths from version-only CVE matches and runtime dependencies from host-only build tools. Record uncovered scope
explicitly; lack of advisory matches is not proof of safety. Prefer local matching against public advisory data
when uploading a dependency graph is not authorized.

Schedule small compatible patch batches between feature changes and before the next acceptance/soak baseline;
expedite applicable security/reliability fixes. Review minor/major changes separately. A newer version or a clean
advisory scan is not sufficient reason to upgrade. Keep exact pins; never run blind bulk updates or edit managed
sources. Update locks, activation/bootstrap/version expectations, configuration defaults, notices, and stale docs
as one coherent change. SDK-bundled fixes should normally arrive through the supported SDK release.

Estimate resource/compatibility effects first. Validate each batch with focused tests and the full gate, fresh
target configuration/build when SDK/configuration changes, and affected target smoke/fault tests. Refresh
profile-exclusion evidence when its fingerprint changes; avoid redundant combinations. Hardware flash and any
destructive storage/provisioning action still require their normal scope/authority.

Record the scope, decisions, evidence, open tasks and review dates (last and next) in the checkpoint
or linked report. For each deferral, name the responsible person or task and when to reconsider it.
The human owner only needs to initiate work after idle periods and approve material product/security/hardware
choices; calendar passage neither applies updates nor waives unresolved questions.

## Developer and agent workflow

Ease of performing the correct operation is a P0 engineering concern for people, cloud agents, and open
local models. Required workflows shall be discoverable in the repository and use one staged validation
entry point. Independent work inside a tool shall use its native parallel scheduler by default when output
is deterministic, host resource use is reasonable, and no shared mutable state or dependency ordering makes
concurrency unsafe. Dependent outer stages remain ordered; constrained hosts receive a local worker-limit
override rather than a checked-in machine-specific count. Do not introduce a second parallel task runner.
A new quality tool is accepted only when it adds distinct actionable signal or materially simplifies work
at low setup, execution, suppression, and maintenance cost. CI shall invoke the same checked-in gate used
locally.

`./tools/clean.sh` is the sole repository cleanup entry point. It delegates ESP-IDF trees to pinned
`idf.py fullclean`, cleans configured host CMake objects through their generated clean targets, and removes
only reproducibly generated Web output. ESP-IDF `fullclean` also removes managed-component material, so a
subsequent target configure verifies restoration from the committed lock; source, SDK configuration, lock
files, npm packages, and unrecognized directories remain preserved. `./tools/check.sh full` invokes it
only when called with `--clean`; ordinary `full` is the incremental development gate. A failed configure that never produced a CMake cache
uses a deletion fallback only for the command's explicit repository build-root allowlist; discovered DEBUG
paths still fail closed. Focused commands remain available for iterative diagnosis.

Routine successful automation shall emit only a bounded stage/result/resource summary. Compiler, test,
static-analysis, search, package-manager, and monitor progress is diagnostic data, not acceptance evidence;
complete native streaming is opt-in. On failure, preserve the original status, print a bounded relevant tail,
and retain the complete temporary log when practical. Broad repository queries first report counts, paths,
headings, or top-N candidates and expand only selected IDs/sections. This treats human attention and model
context as finite engineering resources without hiding failure evidence.

Repository documentation and checked-in fixtures shall not retain owner-specific environment values such
as real SSIDs, credentials, IP/MAC identities, serial-port paths, host paths, or live configuration values.
Use typed placeholders and secret-free outcome summaries. Product-defined addresses, GPIO assignments,
protocol constants, and explicitly synthetic test vectors remain documentable because they describe the
maintained contract rather than the owner's deployment. Raw target logs may be used transiently for
diagnosis but shall be scrubbed before any evidence is promoted into the repository.

Repository-owned host tooling shall support both macOS with its BSD userland and Linux with its GNU
userland, using syntax accepted by the macOS system Bash 3.2. When a common CLI has incompatible or missing
flags, prefer the already-required Python 3 standard library or one bounded compatibility adapter over
platform branches spread through callers. Temporary-file templates honor `TMPDIR`, fall back to `/tmp`, and
end in `XXXXXX`, which is accepted by both BSD and GNU `mktemp`. The quick gate rejects this and a bounded set
of known command-level portability regressions. Static checks on one host do not replace running the full
gate on both host families before release.

The ordinary context gate continuously checks fixed word budgets, local Markdown targets, live-plan queue
state, and the cold-start-memory ownership boundary. Its bounded `audit` mode additionally reports active
document totals, the ten largest documents, concentration of lines over 300 columns, and exact normalized
prose repeated across documents. Size, long-line, and repetition results are review candidates rather than
automatic architecture decisions. Exact token counts vary by model and encoding, so words and UTF-8 bytes
are the reproducible hard metrics; model token estimates may be diagnostic only.

Run the semantic context/document review at a phase boundary, after five to ten completed substantive task
packets, after adding/removing an authority or routing document, when the closed-task live set reaches 85%
of any checked budget, after a repeated routing/context-compaction/oversized-output incident, and before a
release. That review decides whether ownership is unique, authority or behavior conflicts exist, routed
packs are still minimal, long tables remain justified, and content belongs live, split, or archived. No
mechanical similarity score may silently resolve those questions.

The aggregate `tools/check.sh` gate implements that policy by emitting one status line per successful stage.
On failure it preserves the complete temporary log and prints its last 120 lines. Use `--verbose` to stream
native output, or invoke a focused `tools/check-*.sh` command while diagnosing. `--metrics` adds per-stage
elapsed time and, in concise mode, the number of child-output bytes captured instead of forwarded. Focused
Clang-Tidy is also concise by default because its runner otherwise emits one complete command per
translation unit.

The direct `check-host.sh` and non-interactive `idf.sh` wrappers use the same bounded-success/full-failure
contract. `--verbose` streams native output; `idf.sh` always streams monitor/menuconfig/debugger/help/version
actions. Ordinary host checks and target builds are incremental. `check.sh full` is incremental as well and invokes
fingerprinted extra profiles only when their relevant contract inputs changed. The complete clean contract is
`check.sh full --clean`, whose first stage removes maintained generated outputs.

Operational commands and contributor rules are owned by [`CONTRIBUTING.md`](../CONTRIBUTING.md); agent
startup and task routing are owned by [`AGENTS.md`](../AGENTS.md). The root `.editorconfig`, `.clang-format`,
and `.gitignore` own editor, C/C++, and generated/local-file policy respectively. Repeating those details
here would create a second workflow contract.

## Canonical build frontend

Native ESP-IDF `idf.py` is the sole canonical build/test frontend (`DEC-036`, `DEC-217`). The checked-in
wrapper selects Ninja by default so target compilation uses its native parallel scheduler; an explicit
`-G`/`--generator` caller option remains authoritative (`DEC-081`). PlatformIO is intentionally absent
from the first scaffold. Static analysis uses the pinned toolchain's `run-clang-tidy` with automatic logical-
CPU parallelism; `ENENRA_CLANG_TIDY_JOBS` is the local positive worker-limit override for constrained hosts.

The decision used evidence checked on 2026-08-18:

- native `idf.py` directly supports the pinned ESP-IDF v6.0.2 toolchain and component manager;
- PlatformIO is a viable ESP-IDF frontend, but the current stable `platform-espressif32` v7.0.0 release declares ESP-IDF v6.0.0 rather than v6.0.2;
- overriding PlatformIO framework/tool packages would add a second compatibility surface that must demonstrate identical configuration, component resolution, host tests, target builds, flashing, monitoring, and CI results.

A later proposal to add PlatformIO must be a separate decision and demonstrate that it consumes the same pinned project without introducing a second configuration or dependency graph.

## Evaluation references

- [Sensirion SCD4x embedded I2C reference driver](https://github.com/Sensirion/embedded-i2c-scd4x)
- [Sensirion SCD4x datasheet](https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf)
- [Sensirion legacy SCD42 datasheet](https://sensirion.com/media/documents/BD775C74/623DE486/CD_DS_SCD42_Datasheet_D1.pdf)
- [Sensirion SCD30 embedded I2C reference driver](https://github.com/Sensirion/embedded-i2c-scd30)
- [Sensirion SCD30 datasheet](https://sensirion.com/en/media/documents/4EAF6AF8/61652C3C/Sensirion_CO2_Sensors_SCD30_Datasheet.pdf)
- [Sensirion SPS30 embedded I2C reference driver](https://github.com/Sensirion/embedded-i2c-sps30)
- [Sensirion SPS30 datasheet](https://sensirion.com/media/documents/8600FF88/64A3B8D6/Sensirion_PM_Sensors_Datasheet_SPS30.pdf)
- [Sensirion SGP embedded reference driver](https://github.com/Sensirion/embedded-sgp)
- [Sensirion SGP30 datasheet](https://sensirion.com/media/documents/984E0DD5/61644B8B/Sensirion_Gas_Sensors_Datasheet_SGP30.pdf)
- [Bosch Sensortec BME280 SensorAPI](https://github.com/boschsensortec/BME280_SensorAPI)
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
- [LVGL SDL simulator integration](https://docs.lvgl.io/master/integration/pc/sdl.html)
- [Espressif `esp_lvgl_port` component](https://components.espressif.com/components/espressif/esp_lvgl_port)
- [LVGL Open license](https://lvgl.io/docs/open/introduction/license)
- [EEZ Studio](https://github.com/eez-open/studio)
- [LVGL Pro Editor license](https://lvgl.io/docs/pro/editor/license)
