# Delivery plan

Last updated: 2026-08-20

Plan status: no active implementation task; phase 6 complete

Break a phase into tasks only after resolving blocking `Q-*` questions and meeting its entry criteria.

## Status vocabulary

- `in_progress` — the current phase and, when decomposed, at most one current task inside it.
- `pending` — not started and not currently blocked by a known missing decision.
- `blocked` — cannot be safely started because a listed decision or dependency is missing.
- `complete` — deliverables and exit checks are satisfied.
- `deferred` — deliberately removed from the current implementation order and recorded in `ROADMAP.md`.

## Phase plan

| Phase | Status | Outcome | Entry/exit gate |
|---|---|---|---|
| 0. Scaffold-enabling requirements baseline | `complete` | Approved PoC boundary, reference controller, implementation policy, and decisions sufficient for a non-hardware-specific scaffold | Toolchain, target, language, dependency, testability, and scope decisions recorded; remaining P0 questions gate affected product behavior |
| 1. Repository and toolchain skeleton | `complete` | Pinned ESP-IDF v6.0.2 project, C++20 policy, component layout, dependency lock, and verified build/test commands | Clean target build, host smoke test, formatting, static analysis, and documented commands verified |
| 2. Sensor hardware confidence | `complete` | Safe SCD41-family identification, CRC-checked acquisition, bounded UART evidence, and a host-tested wire parser | GPIO5/GPIO6 profile recorded; target proved serial identity and plausible measurements without inventing product timing/quality semantics |
| 3. SCD41 walking skeleton | `complete` | Positive probe through acquisition, raw/canonical contracts, minimal evaluator result, diagnostics, and presentation-neutral model | Required SCD41 timing/quality, data/source contracts, and minimal evaluator contract approved; host and target checks pass |
| 4. Core-contract consolidation | `complete` | Reusable capability, metric, quality, registry, aggregator, evaluator, driver-input dependency, configuration, and event contracts extracted from the working slice | Data/quality/source-selection/input contracts approved; deterministic host tests pass |
| 5. I2C discovery and recovery | `blocked` | Serialized I2C HAL, safe probing, inventory, mismatch reporting, and bounded recovery paths | Bus electrical/timing and discovery/acceptance behavior approved; fake-bus and hardware tests pass |
| 6. Remaining sensor drivers | `complete` | SCD30, SPS30, SGP30, positively identified BME280/BMP280 support, one current multi-device station view, and exact configured sensor-path capacities | Per-device contracts approved; conformance, selected hardware, station-model, and target-profile checks pass |
| 7. Evaluators, settings, and local presentation | `blocked` | Baselined assessment rules, device/data states, settings, screen model, and the later selected display/input adapter | Metric/AQI/UI rules and presentation hardware approved; deterministic and target interaction tests pass |
| 8. PoC system verification | `blocked` | Requirement traceability, hardware acceptance evidence, recovery checks, and reproducible PoC artifacts/documentation | All PoC-scoped requirements verified or explicitly waived; sign-off recorded |

Display/input hardware selection is deferred until phase 7 and is defined in `docs/ROADMAP.md`. It is not a dependency of sensor phases 2 through 6.

## Current work queue

| ID | Status | Task | Output |
|---|---|---|---|
| REQ-ROUND-01 | `complete` | Confirm project model, PoC boundary, and sensor-support strategy | Open-source DIY scope and standalone PoC recorded |
| REQ-ROUND-02 | `complete` | Confirm controller, sensor topology, USB path, configuration surface, and bench assumptions | ESP32-S3-WROOM-1-N16R8 / IDF v6.0.2 reference, one I2C bus, native USB, and breadboard profile recorded |
| ENG-BASELINE-01 | `complete` | Accept a PoC-only SRS, separate roadmap, walking-skeleton delivery, host-testable core, bounded runtime state, and established future GUI stack | Engineering direction recorded; plan now starts with real SCD41 feedback |
| SENSOR-MATRIX-01 | `complete` | Record the physical sensor set | SCD41, SCD30, SPS30, SGP30, and chip-ID-resolved BME280/BMP280-family hardware recorded |
| TOOL-DECISION-01 | `complete` | Select the canonical build frontend | Native ESP-IDF `idf.py` v6.0.2 selected; PlatformIO excluded from the first scaffold (`DEC-036`) |
| SCAFFOLD-01 | `complete` | Create and verify the native ESP-IDF project skeleton | Target build, host smoke test, dependency lock, formatting/static checks, and exact commands documented |
| HW-CARRIER-01 | `complete` | Baseline the AI-S3/DevKitC-1-compatible controller and safe GPIO/USB constraints | Carrier identity, USB path, reserved GPIOs, and sensor I2C GPIO5/GPIO6 recorded |
| SCD41-SPIKE-01 | `complete` | Prove SCD41 communication on the connected AI-S3 without defining unresolved product behavior | SCD41 serial `<sensor-serial>`, CRC-checked periodic samples, host parser tests, target build/flash/monitor evidence |
| REQ-ROUND-03 | `complete` | Confirm sensor behaviors, driver/data contracts, capability catalog, and AQI/comfort semantics | SCD41 timing/quality, generic driver boundary, measured/derived catalogs, spaced fixed priorities, inventory-fault behavior, and `indoor_attention_v1` evaluator rules accepted |
| REQ-COMP-01 | `complete` | Re-evaluate cross-sensor compensation and define the source-independent driver-input contract | `DEC-062`, SRS v0.19, optional runtime inputs, calibration-reference separation, and bounded graph semantics accepted |
| REQ-ROUND-04 | `pending` | Confirm local UI, persistence, reliability, and PoC acceptance targets | Remaining PoC release and verification gates |
| PLAN-DETAIL-01 | `complete` | Convert the next product implementation phase into a reviewed local-model task packet | `SCD41-WALK-01` below is bounded by the accepted phase-specific contracts |
| SCD41-WALK-01 | `complete` | Replace the SCD41 diagnostic path with one conforming end-to-end vertical slice | Common driver/data seam, SCD41 adapter, generic single-source aggregation, CO2/comfort evaluation, bounded UART model, host tests, and target evidence |
| ENG-CONTRACT-01 | `complete` | Enforce the embedded resource, source-layout, documentation, and build-profile contract | `.h` headers, component/driver layout rules, allocation/style checks, and verified SCD41-enabled/disabled builds |
| ENG-SIZE-01 | `complete` | Attribute and reduce the apparent SCD41 profile cost, and remove redundant project prefixes from driver component names | Per-component flash/RAM evidence, measured low-risk optimization, `drivers/scd4x`, and repeatable profile reporting |
| CORE-REGISTRY-01 | `complete` | Replace the model-specific composition root with a fixed-capacity provider registry | Model-independent provider enumeration/construction and deterministic fake-provider tests; no inventory persistence or bus-recovery policy |
| ENG-DESIGN-01 | `complete` | Structure host tests and formalize MCU-appropriate SOLID/conformance rules | Subsystem test tree, explicit design contract, reviewed public seams, and passing quality gates |
| ENG-DESIGN-02 | `complete` | Make outcome-led correctness, clarity, and measured efficiency explicit above design heuristics | Normative priority order and review guidance that prohibit checkbox architecture and unmeasured MCU trade-offs |
| ENG-QUALITY-01 | `complete` | Add low-cost host runtime diagnostics and one discoverable local validation entry point | Normal and ASan/UBSan host profiles plus documented quick/full gates usable by people and coding agents |
| ENG-QUALITY-02 | `complete` | Evaluate and adopt a lightweight host-only test framework if it improves diagnostics at acceptable ownership cost | Pinned host-only doctest, named source/value assertions in all five CTest executables, measured candidate cost, and unchanged target profiles |
| REQ-I2C-01 | `blocked` | Close the populated-bus electrical, timing, timeout, and software-recovery selections | Accepted board-profile contract for `Q-HW-005` and `Q-HW-008`, with physical evidence requested only where it cannot be inferred safely |
| CORE-INPUT-01 | `complete` | Implement the accepted fixed-capacity driver-input contract and dependency graph before enabling physical compensation | Versioned descriptors/updates, deterministic graph validation/scheduling, driver migration, conformance/fake-driver tests, and no implicit persistent writes |
| BOSCH-ENV-01 | `complete` | Add positive-ID BME280/BMP280 acquisition and feed canonical pressure to SCD41 through `CORE-INPUT-01` | Allocation-free Bosch driver, common lifecycle, static registration/composition, host/profile checks, and selected-hardware SCD41/BME280/input/pipeline evidence |
| ENG-DRIVER-INTEGRATION-01 | `complete` | Make every sensor-driver integration point explicit and prevent flag-matrix growth | Hidden composition selector, documented checklist, static per-driver integration analyzer, and retained default/no-sensors target profiles |
| DIAG-LOG-01 | `complete` | Separate per-device raw diagnostics from canonical aggregation and evaluator output | Explicit lifecycle transitions, unambiguous bounded UART records, stable module tags, focused compile-time DEBUG profile, and refreshed target evidence |
| DIAG-LOG-02 | `complete` | Correlate and align measurement-cycle logs, support build-time DEBUG tag sets, and harden monotonic boundary arithmetic | Shared `cycle`/`phase` layout, comma-separated module selection, saturation tests, target observation, and updated workflow contracts |
| SGP30-01 | `complete` | Add SGP30 TVOC/eCO2 acquisition and optional canonical-temperature/humidity compensation | Accepted SGP30 profile, shared Sensirion word protocol, versioned absolute-humidity derivation, allocation-free driver/provider, host/full-profile checks, and selected-hardware evidence |
| DATA-UNIT-01 | `complete` | Make units explicit wherever diagnostics render numeric metrics | Catalog-owned units for raw/canonical/derived values, unit-bearing numeric logs, host contract checks, and no per-metric storage duplication |
| SPS30-01 | `complete` | Add SPS30 particulate acquisition and complete the accepted particulate evaluation path | Positive SPS30 identity, ten CRC-protected float capabilities, bounded warm-up/recovery, PM2.5/PM10 window evaluation, explicit serial defaults, host/full-profile checks, and selected-hardware evidence |
| DIAG-UART-01 | `complete` | Raise the bounded diagnostic UART/monitor profile for the four-driver all-DEBUG stream | Fixed 576000 defaults, generated-profile enforcement, build/flash/monitor evidence, and synchronized contracts |
| SCD30-01 | `complete` | Add SCD30 true-CO2, temperature, humidity, and optional pressure-compensation support | Positive identity, lossless text serial, endpoint-specific clock-stretch transport, bounded lifecycle/input behavior, host/profile checks, and selected-hardware evidence |
| ARCH-DOC-01 | `complete` | Document the implemented sensor/data flow and class hierarchy | Reviewable startup/runtime/feedback diagrams, ownership and polymorphism map, source links, and documentation index/handoff updates |
| DIAG-SYSTEM-01 | `complete` | Add isolated MCU platform/resource diagnostics without polluting sensor or evaluator contracts | Build-time `system` owner, bounded heap/PSRAM/stack/cycle timing snapshots, ordinary-profile exclusion, target observation, and synchronized contracts |
| ENG-REPO-HYGIENE-01 | `complete` | Establish cross-IDE text-file and generated-state hygiene | Root EditorConfig, comprehensive scoped ignore rules, normalized project-owned text files, tracked-artifact audit, and passing repository gates |
| DOC-DISTRIBUTION-01 | `complete` | Add visible non-reliance guidance and complete third-party attribution | Root disclaimer, dependency notices and synchronized product/workflow records |
| CORE-STATION-VIEW-01 | `complete` | Replace the obsolete single-sensor snapshot with one bounded current multi-device station view | Fixed-capacity device/canonical/attention model, target assembly, host tests, and presentation-boundary documentation |
| CORE-PROFILE-CAPACITY-01 | `complete` | Derive all sensor-path fixed-storage capacities from the enabled driver profile | Driver-owned Kconfig metadata, one generated compile-time contract, exact core/runtime arrays, linear integration checks, and default/no-sensors resource evidence |
| DIAG-SENSOR-ERROR-01 | `complete` | Replace ambiguous numeric/generic sensor failures with one typed common diagnostic contract and safe manufacturer status evidence | Specific status/context/detail across all drivers, SPS30 Device Status Register evidence, symbolic structured logs, host/profile validation, and synchronized contracts |
| ENG-PARALLEL-BUILD-01 | `complete` | Make parallel compilation the explicit repository default | Ninja-backed ESP-IDF builds and parallel host builds/tests without a fixed machine-specific job count |
| DIAG-SENSOR-ERROR-02 | `complete` | Preserve native I2C failure detail and make SPS30 frame rejection actionable | Fixed-size transport result, correct ESP-IDF NACK mapping, exact SPS30 rejection reason/index/value evidence, host/full-profile checks, and selected-hardware observation |

### Completed task packet: `DIAG-SENSOR-ERROR-02`

Requirements: ARCH-006, ARCH-014, ARCH-016, ARCH-017; DRV-016, DRV-017, DRV-019, DRV-022,
DRV-024, DRV-036; SPS30-003, SPS30-005; DIAG-002, DIAG-004, DIAG-008, DIAG-016; TEST-002,
TEST-003, TEST-009, TEST-011, TEST-012

Scope: replace the detail-losing bare I2C status with one fixed-size project-owned result carrying a
common category and opaque adapter-native numeric detail. Preserve that evidence through maintained
runtime-driver lifecycle failures and map ESP-IDF's documented invalid-response NACK result to the
common `nack` status. Refine SPS30 source validation so a rejected complete frame retains a specific
reason, failing value index, and exact IEEE-754 value bits. Render the typed evidence without adding
model-specific branches to common orchestration. Do not change SPS30 accepted ranges, cumulative-bin
rules, acquisition cadence, retry/recovery policy, or the blocked final populated-bus contract.

Acceptance checks:

- the project-owned I2C result remains allocation-free and does not expose ESP-IDF types;
- every maintained runtime driver preserves a non-zero fake native transport detail in its lifecycle
  snapshot and acquisition/recovery event where the failing operation enters lifecycle policy;
- the ESP-IDF adapter classifies `ESP_ERR_INVALID_RESPONSE` and `ESP_ERR_NOT_FOUND` as NACK while retaining
  the exact underlying `esp_err_t` bit pattern as numeric detail;
- SPS30 protocol/driver tests distinguish non-finite, negative, above-range, and inconsistent-bin samples,
  retaining the failing index and exact raw value bits while rejecting the complete frame;
- normal and sanitized host suites, quick/full gates, default/no-sensors target profiles, and a bounded
  ordinary-INFO hardware observation pass; resource deltas and remaining electrical/stability limits are
  recorded.

Completion evidence: the allocation-free `IoResult` preserves a portable category plus native numeric
detail, and compile-time target checks fix both ESP-IDF NACK mappings. All five maintained runtime drivers
retain a fake native detail through lifecycle/event diagnostics. SPS30 protocol/driver tests distinguish
non-finite, below-range, above-range, and inconsistent-bin rejection with exact index/raw bits. Normal and
sanitized suites pass 14/14; quick/full gates, Clang-Tidy, integration analysis, and clean target profiles
pass. The ordinary INFO image is 223,744 bytes versus 219,888 before this task and was flashed through
`<serial-port>`. All five devices were identified; BME280, SCD41, SGP30, and SPS30 reached
`operational`, SCD30 continued valid acquisition within its expected warm-up, and no acquisition/recovery
failure occurred during the bounded 46-second observation. The run therefore verifies ordinary
composition but does not force the new error-rendering path or close long-duration/bus reliability work.

### Completed task packet: `ENG-PARALLEL-BUILD-01`

Scope: make Ninja the explicit default generator of the checked-in ESP-IDF wrapper and request native
parallel scheduling from the host CMake build and CTest commands. Preserve explicit caller generator
overrides, avoid a machine-specific hard-coded worker count, and keep one canonical command graph.

Acceptance: wrapper help/version and explicit generator override remain usable; normal and sanitized host
profiles build and test in parallel; quick/full gates and default/no-sensors target profiles pass; the
workflow and handoff documents describe the default and its bounded override surface.

Completion evidence: the wrapper selects Ninja by default and preserves an explicit `--generator`
selection. Host CMake compilation and all 14 CTest executables use native parallel scheduling. Wrapper
version/help checks, shell syntax, quick/full gates, Clang-Tidy, and clean default/no-sensors profiles
pass; no machine-specific worker count or second build graph was added.

### Completed task packet: `DIAG-SENSOR-ERROR-01`

Requirements: DRV-019, DRV-022, DRV-024, DRV-036; SPS30-005 through SPS30-007; DIAG-004,
DIAG-008, DIAG-009, DIAG-013, DIAG-014, DIAG-016, DIAG-017; TEST-002, TEST-009, TEST-011

Acceptance checks:

- all maintained drivers map known transport, protocol, configuration, input, and measurement failures to
  the most specific common status and operation context without recurring allocation;
- lifecycle and periodic snapshots retain typed error context/detail, and structured logs render symbolic
  status/context fields consistently;
- SPS30 performs one bounded best-effort Device Status Register read when recovery starts, retains the raw
  register and known fault mask, emits positive internal faults at ERROR, and continues recovery if the
  diagnostic read itself fails;
- host tests cover the common mapping/lifecycle contract and SPS30 status decoding/recovery behavior;
- quick/full gates and default/no-sensors target profiles pass, with the resulting resource delta recorded.

Completion evidence: all five maintained drivers now produce fixed-size symbolic status/context/detail
failures, lifecycle and snapshots retain them, and SPS30 reads and decodes its safe Device Status Register
once before bounded recovery. Normal and sanitized host suites pass 14/14; quick/full gates, Clang-Tidy,
the integration analyzer, and clean target profiles pass. The ordinary INFO image is 219,888 bytes versus
215,552 before the task; target-composition static RAM is 23,112 bytes versus 22,872. That ordinary image
was flashed through `<serial-port>`; all five devices were positively identified, BME280, SCD41,
SGP30, and SPS30 reached `operational`, SCD30 continued valid acquisition within its expected 120-second
initialization gate, and no acquisition/recovery fault occurred during the bounded observation.
The final follow-up distinguishes an SPS30 status facility that has not yet been read (`supported=true`,
`available=false`, `last_error=not_ready`) from an unsupported facility, and the reflashed INFO image
exposed that exact state on the selected hardware.

### Completed task packet: `CORE-PROFILE-CAPACITY-01`

Status: complete

Requirements: ARCH-003, ARCH-004, ARCH-006, ARCH-007, ARCH-010, ARCH-014, ARCH-019; NFR-001,
NFR-004; TEST-002, TEST-011

Depends on: CORE-REGISTRY-01, CORE-INPUT-01, ENG-DRIVER-INTEGRATION-01, CORE-STATION-VIEW-01

Blocked by: none. Accepted-inventory-driven provider activation remains part of the future
`Q-SENS-015` persistence/reconciliation slice.

Scope: make each enabled driver component declare build metadata for providers, possible runtime
instances, board endpoints, source descriptors, and driver-input descriptors; sum it during ESP-IDF
configuration; expose one public compile-time capacity contract; and use it for provider registration,
endpoint composition, runtime driver storage, canonical source registration, input graph storage, and
station live-device storage. Add compile-time descriptor consistency checks and extend the existing
linear driver-integration analyzer. Do not add dynamic allocation, persistence, hot-plug, a new runtime
registry, or an exponential feature matrix.

Acceptance: the default five-driver profile generates exact counts for five providers, five instances,
six endpoints, 21 source descriptors, and three driver inputs; the no-sensors profile generates zero for
each; no independent numeric sensor-driver/source/input/device maximum remains in production composition;
inconsistent metadata fails a maintained check; host boundary tests use the explicit host composition
profile; and quick/full gates plus before/after target resource attribution pass. Future
accepted-inventory-driven provider activation remains recorded under `Q-SENS-015`, not implemented by
this profile-capacity task.

Completion evidence: all five drivers declare and compile-time-check the five required metadata fields.
The default target graph derives `5/5/6/21/3` providers/instances/endpoints/sources/inputs; no-sensors
derives zero. Common provider, endpoint, runtime-driver, source, input/external-producer, and station-device
storage uses the generated contract. The integration analyzer checks metadata presence, local assertions,
generated configuration/definitions, and enabled/excluded source graphs without enumerating feature
combinations. Normal and sanitized host suites pass 14/14; quick/full gates, Clang-Tidy, and clean target
profiles pass. The ordinary image is 215,552 bytes versus 215,120 before the task, while target-composition
static RAM falls from 28,336 to 22,872 bytes. A focused `debug=system` image was flashed and observed with
all five devices identified and a complete 30-second system window. Persisted-inventory provider
activation remains explicitly deferred to `Q-SENS-015`.

### Completed task packet: `CORE-STATION-VIEW-01`

Status: complete

Requirements: PROD-003, PROD-007 through PROD-009; ARCH-001, ARCH-002, ARCH-006, ARCH-015,
ARCH-018; DATA-001, DATA-004, DATA-005, DATA-011, DATA-017; AQI-009; UI-001, UI-002, UI-004,
UI-005, UI-011, UI-013 through UI-017; TEST-002, TEST-011

Depends on: SCD30-01, ARCH-DOC-01, ENG-DESIGN-02

Blocked by: none; display hardware/layout/input, accepted-inventory persistence, and settings/maintenance
surfaces remain separate blocked work

Scope: replace the unused SCD41-shaped `StationSnapshot` with one project-owned fixed-capacity current
view containing all positively identified live-device identities/health, unique canonical metrics for the
current enabled topology, and evaluator-owned attention/action output. Assemble it in the target after
aggregation/evaluation and make the existing periodic structured log consume that same object. Preserve
units in the capability catalog, provenance in metrics, and environmental attention separately from
device health. Do not add UI layout, colors, navigation, a renderer, inventory persistence, raw competing
metrics, settings, maintenance actions, dynamic allocation, or a second task.

Acceptance: the model supports the then-current eight-driver architectural bound and one canonical metric per
known capability; rejects invalid kinds, duplicate identities/capabilities, and capacity overflow without
publishing a partial view; preserves metric quality/reason/provenance and complete live identity/health;
the five-driver target constructs it each successful evaluator cycle; host tests cover normal, reset,
duplicate, invalid, and capacity paths; architecture/requirements/handoff agree; and quick/full gates
plus resource attribution pass.

Completion evidence: `StationModel` initially owned one allocation-free current generation for up to eight devices
and one canonical metric per known capability. Assembly validates identity, kind/type/value state,
uniqueness, capacity, and expected device/metric counts before publication. The target rebuilds it after
every successful evaluator cycle, invalidates it on evaluator/assembly failure, and the periodic snapshot
log reads that same object. The new host executable covers publication, lookup, replacement,
invalidation, incomplete generations, duplicates, invalid kinds, and capacity; normal and sanitized
suites pass 14/14. `./tools/check.sh quick` and `./tools/check.sh full` pass, including Clang-Tidy and
clean default/no-sensors ESP-IDF profiles. The ordinary image is 215,120 bytes versus 213,872 bytes before
this task; the target `StationModel` occupies 4,112 bytes of static RAM and its direct object code is 590
bytes. The initial acceptance closed without a hardware run because this slice changes the consumer
model/log source rather than sensor, bus, or evaluator behavior. A subsequent follow-up flashed the
ordinary INFO image and observed the complete five-device/16-capability model on the reference hardware.
The independent eight-device extent was subsequently superseded by the enabled-profile-derived contract
in `CORE-PROFILE-CAPACITY-01`; the transactional station-view behavior remains unchanged.

### Completed task packet: `DOC-DISTRIBUTION-01`

Status: complete

Requirements: PROD-010; AQI-002, AQI-003, AQI-007, AQI-018

Depends on: REQ-ROUND-03, ENG-REPO-HYGIENE-01

Blocked by: none

Scope: add one prominent plain-language disclaimer covering non-certified informational use,
non-reliance, as-is/as-available status, and bounded liability language; add one factual register for
incorporated or pinned third-party software; and synchronize repository indexes, product scope,
decisions, contributor/agent rules, engineering guidance, memory, plan, and status.

Acceptance: the README links the complete disclaimer and attribution register prominently; notices match
the actual ESP-IDF, doctest, and Bosch provenance in the repository; research-only references are not
misrepresented as copied dependencies. The repository quick gate and whitespace check pass without firmware behavior changes.

Completion evidence: `DISCLAIMER.md` supplies the complete non-certified-use, non-reliance,
as-is/as-available, and liability warning; `THIRD_PARTY_NOTICES.md` records the pinned external ESP-IDF
SDK, vendored host-only doctest, and Bosch SensorAPI-derived formulas with retained terms and source
evidence. README and contributor/agent guidance expose both documents, SRS v0.28 adds `PROD-010`, and
`DEC-077` records the disclaimer and attribution policy. `./tools/check.sh quick` passes all 13
host executables and maintained repository checks; `git diff --check` passes. Firmware behavior and dependencies are unchanged.

### Completed task packet: `ENG-REPO-HYGIENE-01`

Status: complete

Requirements: ARCH-017; NFR-004, NFR-005; TEST-003

Depends on: SCAFFOLD-01, ENG-CONTRACT-01, ENG-QUALITY-01

Blocked by: none

Scope: add one root EditorConfig understood by VS Code, CLion, and other EditorConfig-aware tools; use
UTF-8/LF, final newlines, trailing-whitespace removal, a 160-column editor limit, and language-specific
indentation that agrees with the existing formatters. Expand `.gitignore` for ESP-IDF/CMake output,
host-test artifacts, IDE state, OS metadata, caches, temporary files, logs, coverage, and local secrets
without hiding maintained source/configuration inputs. Normalize project-owned text files without
rewriting vendored sources, and audit already tracked paths against the resulting rules.

Acceptance: the new EditorConfig and ignore rules are syntactically reviewable; project-owned text files
are valid UTF-8/LF with no trailing whitespace and a final newline; generated/local state is ignored;
tracked ignored paths are listed explicitly rather than silently removed; repository quick checks and
patch-whitespace checks pass.

### Completed task packet: `DIAG-SYSTEM-01`

Status: complete

Requirements: ARCH-001, ARCH-002, ARCH-014, ARCH-017; DIAG-001, DIAG-004, DIAG-008, DIAG-013,
DIAG-014; NFR-001, NFR-004, NFR-005; TEST-002, TEST-003

Depends on: DIAG-LOG-02, ENG-DESIGN-02, ARCH-DOC-01

Blocked by: none; numeric release budgets remain open under `Q-NFR-005`

Scope: implement a target-only, fixed-storage system diagnostic owner separate from sensor discovery,
aggregation, and evaluator metrics. Compile it only for the focused `system` or `all` diagnostic profile.
Expose bounded startup platform data and a periodic snapshot of internal heap, PSRAM, current station-task
stack high-water mark, scheduler lateness, and station-cycle elapsed time. Include readable rounded
current/peak utilization percentages beside the byte counts and the station-cycle wall share of the
window. Do not claim global dual-core CPU utilization from elapsed station work, add a recurring task, or
enable FreeRTOS task run-time tracing.

Acceptance: the ordinary INFO image contains neither periodic sampling calls nor system-diagnostic event
strings; `system` and `all` profiles compile the records; sampling is fixed-cost, allocation-free, and
rate-limited; cycle timing is named as wall elapsed work rather than CPU load; the full repository gate
passes; the all-DEBUG image is flashed and the resource records are observed on the reference board.

### Completed task packet: `ARCH-DOC-01`

Status: complete

Requirements: ARCH-001 through ARCH-017; HW-010 through HW-014; DISC-001 through DISC-014;
DRV-001 through DRV-035; DATA-001 through DATA-026; MEAS-001 through MEAS-010;
AGG-001 through AGG-012; EVAL-001 through EVAL-013; DIAG-001 through DIAG-014; UI-001 through UI-017

Depends on: SCD30-01, CORE-INPUT-01, ENG-DESIGN-02, DIAG-LOG-02

Blocked by: none; this records existing accepted contracts and implementation and does not select
deferred presentation hardware or resolve an open `Q-*` item

Scope: add one non-normative architecture guide that distinguishes startup discovery from recurring
measurement flow, follows raw/canonical/derived/attention/diagnostic data through the current headless
composition, makes the bounded driver-input feedback path explicit, and documents actual interface
inheritance plus composition/ownership. Link every diagram node to its owning source/header and state
which future presentation and persistence boundaries remain unimplemented. Do not add code, create new
interfaces, infer product behavior, or duplicate the SRS as a second normative specification.

Acceptance: diagrams and explanatory tables agree with the current five-driver source graph; inheritance
uses only `II2cBus`, `ISensorDriverProvider`, `ISensorDriver`, and `IEvaluator`; `DriverLifecycle`,
registries, aggregator, pipelines, and the composition root are shown as value composition/non-owning
registration rather than false base classes; driver inputs originate only from canonical/derived metrics;
the document index and agent handoff point to the guide; repository quick checks pass.

Completion evidence: `docs/ARCHITECTURE.md` now contains a component-dependency diagram, startup
discovery/topology flow, recurring raw-to-canonical-to-derived flow, constrained driver-input feedback,
one-cycle sequence, data ownership/lifetime table, interface-inheritance diagram, composition/ownership
diagram, and direct source map. It explicitly distinguishes the implemented headless diagnostics endpoint
from the currently unused and incomplete `StationSnapshot` UI boundary. The guide is linked from the
repository/document indexes and mandatory agent reading order. `./tools/check.sh quick` passes all 13
host executables, the five-driver integration contract, embedded policy, formatting, shell syntax, and
patch-whitespace checks. No product requirement, public API, source code, or build behavior changed.

### Completed task packet: `SCD30-01`

Status: complete

Requirements: HW-010 through HW-015; DISC-001 through DISC-008; DRV-001 through DRV-005,
DRV-007, DRV-008, DRV-011, DRV-013 through DRV-035; DATA-001 through DATA-023, DATA-026;
MEAS-001 through MEAS-010; AGG-001 through AGG-012; DIAG-002, DIAG-004, DIAG-008, DIAG-009,
DIAG-012 through DIAG-014; TEST-002 through TEST-004, TEST-009 through TEST-012, TEST-015

Depends on: CORE-INPUT-01, ENG-DRIVER-INTEGRATION-01, DIAG-LOG-02, DATA-UNIT-01

Blocked by: none; the owner accepted `DEC-073`, closing the SCD30 portions of `Q-SENS-005` through
`Q-SENS-008`, `Q-SENS-011`, and the endpoint-specific clock-stretch portion of `Q-HW-005`

Scope: positively identify SCD30 at `0x61` from CRC-valid manufacturer serial and
firmware evidence; require the existing two-second non-volatile measurement interval without silently
rewriting it; poll readiness once per second; publish one atomic CRC-validated big-endian float frame;
apply the accepted warm-up, freshness, range, shared lifecycle, recovery, and optional canonical-pressure
rules; and add the complete optional-driver integration, host/full-profile, flash, and target-observation
evidence. Use the ESP-IDF per-device configuration to run only SCD30 at 50 kHz with a bound covering its
documented 150 ms clock stretching, while retaining the existing rate for other endpoints. Do not add
maintenance/calibration writes, hardware power cycling, inventory persistence, final general bus
recovery, or assembled-device accuracy claims.

Accepted profile: two-second fixed sensor interval, one-second data-ready polling, 120-second
`degraded/warming_up` gate, six-second freshness, three consecutive failures before the common
1/5/30-second soft-reset/restart recovery and five-minute positive re-probe, no hardware power-cycle,
and optional valid canonical pressure from 700 through 1400 hPa with three-second freshness, whole-hPa
rounding, coalescing, and at most one application per 60 seconds. The driver leaves ASC, FRC, temperature
offset, altitude, and every other persistent setting unchanged and exposes no maintenance operation.

Acceptance: official protocol vectors cover command/CRC/float/serial/firmware behavior; host tests cover
positive and negative matching, a non-default stored interval, readiness, complete-frame validation,
warm-up/freshness, pressure input, recovery/re-probe, unsupported maintenance, shutdown, and conformance;
the integration analyzer and quick/full gates pass; and the selected hardware is flashed and observed
through identity, warm-up, canonical source selection/fallback, pressure application, and short stable
acquisition without claiming final populated-bus recovery or metrological accuracy.

Completion evidence: the common identity value now losslessly stores either a numeric serial or up to
32 text bytes without allocation. Normal and sanitized host profiles pass all 13 executables, including
SCD30 protocol/provider/driver coverage and the complete failed-to-five-minute-reprobe path. The static
integration analyzer finds five optional drivers; Clang-Tidy and clean default/no-sensors target builds
pass. The ordinary enabled image is 213,872 bytes versus 133,264 bytes for no-sensors; direct SCD30
attribution is 5,225 bytes code, 386 bytes read-only data, and 744 bytes static RAM. An all-DEBUG image
flashed to the reference AI-S3 positively identified SCD30 text serial `<sensor-serial>`,
firmware `3.66`, and instance `<sensor-instance>` at `0x61`. The endpoint used 50 kHz, 200 ms SCL wait,
and 250 ms transaction timeout while other endpoints retained their profiles. Canonical BME280 pressure
was applied to both SCD41 and SCD30; early SCD30 frames remained raw `degraded/warming_up`, and after the
120-second gate SCD30 became the valid canonical CO2 source by priority. No SCD30 acquisition or recovery
event occurred during the observed run. This is integration/lifecycle evidence, not final bus recovery,
long-duration stability, or metrological acceptance.

### Completed task packet: `DIAG-UART-01`

Status: complete

Requirements: ARCH-006, ARCH-017; HW-022, HW-024, HW-026; DIAG-004, DIAG-012; TEST-003,
TEST-009, TEST-012

Depends on: DIAG-LOG-02, SPS30-01, revised DEC-072

Blocked by: none

Scope: raise the maintained ESP-IDF console-UART and monitor defaults from 115200 to 576000, enforce
the exact value in clean default/no-sensors profiles, update the contributor/agent contracts, and flash
and observe the selected reference device at the new monitor rate. Do not add runtime baud selection,
change native USB semantics, or promote all-project DEBUG into the ordinary INFO image.

Acceptance: quick/full gates pass; both generated profiles contain 576000 for console UART and monitor;
the final all-DEBUG image flashes and produces legible four-driver diagnostics through a monitor invoked
with `-b 576000`; the ordinary INFO-vs-DEBUG policy and product resource evidence remain unchanged.

Completion evidence: ESP-IDF's custom-UART profile keeps UART0 on the reference GPIO43/GPIO44 pins and
derives both the console and monitor rate as 576000 in clean default, no-sensors, and all-DEBUG
configurations. The 208,144-byte all-DEBUG image flashed successfully and the monitor explicitly opened
at 576000. Target output contained INFO identity, lifecycle, and health snapshots for SCD41, BME280,
SGP30, and SPS30, while raw measurements from all four remained DEBUG and recurring canonical/evaluator
records retained their documented levels. Native USB Serial/JTAG remained the independent secondary
console. The full gate passed with the same 11/11 normal and sanitized host suites and four-driver
integration contract.

### Completed task packet: `SPS30-01`

Status: complete

Requirements: ARCH-003, ARCH-004, ARCH-006, ARCH-007, ARCH-014 through ARCH-017; HW-026;
DRV-001 through DRV-005, DRV-007, DRV-008, DRV-011, DRV-013 through DRV-024, DRV-035;
SPS30-001 through SPS30-006; DATA-001 through DATA-023, DATA-026; MEAS-001 through MEAS-004;
AGG-001 through AGG-012; EVAL-001 through EVAL-013; AQI-001 through AQI-018; DIAG-002,
DIAG-004, DIAG-008, DIAG-009, DIAG-013, DIAG-014; TEST-002, TEST-003, TEST-009 through
TEST-012, TEST-015, TEST-016, TEST-019

Depends on: CORE-REGISTRY-01, ENG-CONTRACT-01, ENG-DRIVER-INTEGRATION-01, DIAG-LOG-02,
DATA-UNIT-01, DEC-071, DEC-072

Blocked by: none

Scope: add a statically owned SPS30 provider/runtime driver at `0x69`; positively match CRC-valid
product type and manufacturer serial; use float output, one-second data-ready polling, all ten accepted
capabilities, maximum 30-second startup stabilization, three-second freshness, and the existing common
lifecycle policy. Expose one complete sample through a driver-owned bounded metric view rather than a
copied ten-element return buffer. Add PM2.5/PM10 canonical routing and the accepted bounded 300-bucket
particulate condition to `indoor_attention_v1`. Leave automatic cleaning configuration unchanged and
expose no SPS30 maintenance operation. Make the then-effective console/monitor baud explicit
in maintained defaults. Do not add SCD30, a final common I2C recovery service, persistent inventory,
fan-cleaning UI, or accuracy claims.

Acceptance: host tests cover official command/CRC/float order, positive and negative identity, data-ready
behavior, warm-up boundary, range rejection, all ten capability descriptors/metrics, recovery/re-probe,
unsupported maintenance, shutdown, bounded metric-view lifetime, PM bands/window warm-up/reset/capacity,
partial input, hysteresis, dominant factor, and action. The integration analyzer discovers the new
component; default and no-sensors profiles prove inclusion/exclusion; the full gate passes; the serial
defaults appear in generated target configuration. A flashed all-debug image positively identifies the
connected SPS30 and observes the expected lifecycle/data/evaluator route without claiming metrological
accuracy or final bus robustness.

Completion evidence: normal and sanitized host suites pass 11/11 executables; the four-driver
integration analyzer, Clang-Tidy, embedded policy, and clean default/no-sensors profiles pass through
`./tools/check.sh full`. Both generated profiles fixed console UART and monitor at the then-accepted
115200 rate, which was subsequently raised by `DIAG-UART-01`. The ordinary
enabled image is 205,520 bytes, while direct SPS30 attribution is 3,984 bytes code, 682 bytes read-only
data, and 1,256 bytes static RAM. The final 208,160-byte all-DEBUG image was flashed to the reference
AI-S3: product `00080000` and serial `<sensor-serial>` matched, all ten outputs progressed from raw
`degraded/warming_up` to valid canonical SPS30 metrics after the 30-second gate, and particulate
evaluation entered the expected `degraded/warming_window` state without an SPS30 acquisition or
recovery error during the accepted observation.

### Completed task packet: `DATA-UNIT-01`

Status: complete

Requirements: ARCH-008, ARCH-017; DATA-002, DATA-008, DATA-010 through DATA-012, DATA-024;
DIAG-004, DIAG-008, DIAG-012; TEST-002, TEST-011, TEST-015

Depends on: SGP30-01, DIAG-LOG-02

Blocked by: none

Scope: preserve the versioned capability catalog as the single unit owner; make every participating
diagnostic record that renders a numeric metric value resolve and include that canonical unit, including
derived metrics and their application as driver inputs; add host evidence for the absolute-humidity
derived capability contract. Do not add a redundant unit field to each runtime metric or freeze log prose
as a golden protocol.

Acceptance: `absolute_humidity` resolves to `float32` and `g_per_m3`; derived, canonical DEBUG, and applied
driver-input numeric records include `unit`; the quick repository gate passes without dynamic allocation
or per-metric RAM growth.

Completion evidence: the versioned capability catalog remains the sole unit owner; evaluator-derived,
canonical DEBUG, and applied driver-input numeric records resolve `unit` from that catalog. The
absolute-humidity host test verifies `float32` plus `g_per_m3`; normal and sanitized suites pass 9/9,
the focused ESP32-S3 diagnostic tag-set builds, and `./tools/check.sh full` passes including Clang-Tidy,
embedded policy, driver integration, and clean default/no-sensors profiles. `Metric` storage did not
change.

### Completed task packet: `SGP30-01`

Status: complete

Requirements: ARCH-003, ARCH-004, ARCH-006, ARCH-007, ARCH-014 through ARCH-017; DRV-001
through DRV-005, DRV-007 through DRV-009, DRV-011, DRV-015, DRV-020, DRV-022, DRV-026
through DRV-032, DRV-034, DRV-035; SGP30-001 through SGP30-008; DATA-001 through DATA-026;
MEAS-001 through MEAS-010; AGG-001 through AGG-012; DIAG-004, DIAG-005, DIAG-009,
DIAG-013, DIAG-014; TEST-002, TEST-009, TEST-011, TEST-012, TEST-017

Depends on: CORE-INPUT-01, BOSCH-ENV-01, ENG-DRIVER-INTEGRATION-01, DEC-070

Blocked by: none

## Scope

- Add a positive-ID SGP30 provider and allocation-free asynchronous runtime driver at fixed address
  `0x58`, including the accepted one-second IAQ cadence, bounded warm-up, freshness, recovery, and
  separate TVOC/eCO2 capabilities.
- Reuse one shared Sensirion CRC-protected word codec from SCD4x and SGP30 rather than duplicating the
  manufacturer wire primitive.
- Add the versioned Sensirion absolute-humidity evaluator and route its derived metric to SGP30 through
  the existing evaluator/input graph with complete bounded source provenance.
- Integrate the optional driver through the maintained Kconfig, provider, composition, diagnostics,
  default/no-sensors, host-test, documentation, and static-analyzer touchpoints.
- Build, flash, and observe the selected connected `0x58` device without claiming the unresolved final
  populated-bus contract.

## Out of scope

- SGP30 IAQ-baseline persistence/restore, inceptive-baseline activation, production self-test, general
  call reset, hardware power switching, user-tunable cadence, or calibration UI.
- Final common I2C discovery/electrical/recovery ownership under `REQ-I2C-01`.
- SCD30, SPS30, display/input, accepted-inventory persistence, or assembled-device accuracy.

## Acceptance checks

1. Official command/CRC/identity/feature-set vectors and malformed frames pass deterministic host tests.
2. The driver emits source-validated TVOC and distinct eCO2 values, exposes only the accepted optional
   absolute-humidity input, preserves `warming_up`, and follows the common lifecycle under fake time/I2C.
3. The absolute-humidity evaluator matches the manufacturer example and retains both canonical source
   identities without allocation.
4. Default and no-sensors graphs respectively include and exclude all SGP30 sources; the linear driver
   integration analyzer and quick/full gates pass.
5. The connected device is positively identified and observed through warm-up, canonical aggregation,
   compensation application, TVOC evaluation, and stable acquisition, or the exact physical blocker is
   recorded without weakening host acceptance.

Completion evidence: the shared Sensirion codec, versioned absolute-humidity evaluator, SGP30
provider/driver, TVOC attention path, Kconfig composition, and generic input-graph integration pass the
normal/sanitized host and target-profile gates. On the reference bus, CRC-valid identity commands matched
manufacturer serial `<sensor-serial>`; the first 15 IAQ frames remained raw
`degraded/warming_up`, then SGP30 became `operational` and supplied valid canonical TVOC plus distinct
eCO2. BME280-backed derived absolute humidity was applied through the common input graph with provenance,
and a 30-second all-project DEBUG observation recorded no SGP30 acquisition or recovery error. The final
populated-bus contract, baselines, long-duration stability, and accuracy remain explicitly outside this
task.

### Completed task packet: `DIAG-LOG-02`

```markdown
# Task DIAG-LOG-02: correlated diagnostics and safe monotonic boundaries

Status: complete
Requirements: ARCH-008, ARCH-017; DATA-017, DATA-026; DIAG-004, DIAG-005, DIAG-008,
DIAG-009, DIAG-013, DIAG-014; TEST-002, TEST-011, TEST-019
Depends on: DIAG-LOG-01
Blocked by: none

## Objective
Make multi-module acquisition logs visually correlatable without decorative separator records, allow a
compile-time set of DEBUG owners, and ensure deadline arithmetic cannot wrap near the monotonic type
boundary.

## Acceptance checks
1. Records produced by one scheduler iteration share a bounded cycle ID and fixed-width phase column;
   diagnostic prose remains outside golden host tests.
2. `tools/idf-debug.sh scd41,aggregator ...` selects the union of those project-owned DEBUG sites and
   rejects malformed sets without enabling SDK DEBUG or runtime level storage.
3. Host tests prove ordinary and boundary monotonic addition/elapsed behavior, and all existing driver
   deadlines use the safe helper.
4. Quick/full gates pass; the selected target profile is flashed and its module selection/grouping is
   observed on the reference board.
```

### Completed task packet: `BOSCH-ENV-01`

```markdown
# Task BOSCH-ENV-01: Bosch environmental driver and SCD41 pressure input

Status: complete
Requirements: ARCH-003, ARCH-004, ARCH-006, ARCH-007, ARCH-014 through ARCH-017;
DISC-001 through DISC-008; DRV-001 through DRV-005, DRV-007, DRV-008, DRV-011 through
DRV-035; SCD41-007; BOSCH-001 through BOSCH-006; DATA-001 through DATA-025; TEST-002,
TEST-009, TEST-011, TEST-012, TEST-017
Depends on: CORE-INPUT-01, CORE-REGISTRY-01, DEC-063, DEC-064
Blocked by: none

## Objective
Implement an allocation-free BME280/BMP280 family provider/driver using positive chip identification and
the accepted forced-mode profile, then exercise SCD41's optional pressure input through the common graph
without introducing direct driver coupling or claiming unresolved multi-device I2C behavior.

## In scope
- Add the optional `drivers/bosch_env` component, positive provider match, calibration parsing, integer
  compensation, fixed capabilities/priorities, lifecycle/recovery behavior, and host tests.
- Reuse the common `DriverLifecycle` policy value while keeping Bosch and SCD41 protocol phases concrete.
- Implement the SCD41 `atmospheric_pressure` descriptor, ephemeral command encoding/application, bounded
  diagnostics, and graph tests for Bosch-to-canonical-to-SCD41 delivery.
- Add a positive Kconfig flag and prove default/disabled target source selection and compilation.
- Move product orchestration to `main`, register enabled components through their public static seams,
  and exercise the fixed graph, aggregation, input delivery, evaluator, and diagnostics on the reference
  SCD41/BME280 bench topology.

## Out of scope
- Final all-address discovery, accepted-inventory persistence, final bus clock/timeout/recovery,
  SCD30/SGP30 compensation, calibration UI, or assembled-device accuracy.

## Acceptance checks
1. Official Bosch vectors/calibration layout and malformed-data cases pass deterministic host tests for
   BME280 and BMP280; the provider never treats an address ACK or silkscreen as identity.
2. Driver calls remain bounded/non-blocking, emit only variant-supported capabilities, and pass lifecycle,
   recovery, diagnostics, maintenance-rejection, and shutdown tests through fake I2C.
3. SCD41 accepts only eligible pressure through the generic input contract, applies the correct CRC-framed
   ephemeral command at the accepted pace, retains provenance, and does not block acquisition on failure.
4. Normal/sanitized host gates, static/format/embedded policy, default target build, and the no-sensors
   profile pass with resource attribution.
5. Selected hardware positively identifies both devices, exhibits operational lifecycle and expected
   canonical-source selection, applies pressure at the accepted pace, and carries values through
   `indoor_attention_v1` without claiming accuracy or the unresolved general bus-recovery policy.

Completion evidence: all six host executables pass in normal and ASan/UBSan profiles. Clean target
profiles build at 186,400 bytes for the enabled image and 133,280 bytes without sensor drivers. The
firmware was flashed through native USB and positively identified SCD41 serial `<sensor-serial>` plus
BME280 chip ID `0x60` at `0x76`. Both drivers reached `operational`; BME280 won canonical temperature,
humidity, and pressure while SCD41 won CO2. Canonical pressure was applied to SCD41 at startup and then
at the bounded 60-second cadence. An uninterrupted run covered the SCD41 warm-up transition and emitted
valid `temperature_high` attention without acquisition/recovery errors. This proves the selected bench
path, not final populated-bus recovery, inventory persistence, or assembled accuracy.
```

### Completed task packet: `CORE-INPUT-01`

```markdown
# Task CORE-INPUT-01: bounded driver-input contract and dependency graph

Status: complete
Requirements: ARCH-006, ARCH-007, ARCH-014 through ARCH-017; DRV-011, DRV-015,
DRV-020, DRV-022, DRV-026 through DRV-034; DATA-024, DATA-025; MEAS-006 through
MEAS-010; DIAG-012; TEST-002, TEST-009, TEST-011, TEST-012, TEST-017
Depends on: CORE-REGISTRY-01, ENG-DESIGN-02, REQ-COMP-01
Blocked by: none

## Objective
Add the smallest allocation-free input descriptor/update/application seam and fixed dependency graph
that lets common orchestration connect canonical/derived capabilities to interested drivers without
model-specific branches or synchronous polling rounds.

## In scope
- Add versioned fixed-size driver input descriptors, application updates/results, and diagnostics.
- Migrate the existing SCD41 driver to the revised interface without yet writing compensation commands.
- Build and validate a fixed-capacity graph from driver outputs and declared runtime inputs; reject
  cycles/self-dependencies and expose deterministic ready order.
- Exercise source-independent connection, pacing, stale/range/quality rejection, source changes, and
  optional-input failure through fake drivers and the existing aggregator.

## Out of scope
- Bosch protocol/acquisition, real SCD41 pressure commands, absolute-humidity derivation, physical flash,
  final multi-device I2C timing/recovery, persistence, calibration writes, or remaining sensor drivers.

## Acceptance checks
1. The interface and graph are fixed-capacity, allocation-free, capability-based, and contain no
   concrete sensor branches.
2. Host tests cover valid construction, missing optional producers, cycle/self-dependency rejection,
   deterministic order, descriptor validation, input eligibility/pacing, and non-blocking failure.
3. Existing SCD41 behavior remains unchanged through an empty input view; all current host/target and
   enabled/disabled profile checks pass.
4. Documents distinguish this common implementation from the later physical compensation slice.

Completion evidence: the versioned descriptor/update/diagnostic interface, maximum-eight-driver/
16-binding graph, and shared bounded lifecycle helper compile in the ESP-IDF v6.0.2 target. Dedicated
driver-input and lifecycle tests contribute to the six current CTest executable boundaries. The later
`BOSCH-ENV-01` integration also exercised this contract on target hardware; no persistent calibration
write is part of it.
```

### Blocked task packet: `REQ-I2C-01`

```markdown
# Task REQ-I2C-01: populated sensor-I2C contract

Status: blocked
Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004
Depends on: HW-CARRIER-01, SCD41-SPIKE-01, CORE-REGISTRY-01
Blocked by: owner acceptance of the proposed timing, electrical-compatibility, and recovery package

## Objective
Resolve `Q-HW-005` and `Q-HW-008` for the modular AI-S3 breadboard bus without pretending that one
temporary combination of breakout pull-ups is a stable product BOM. Fix a board-profile clock,
clock-stretch and transaction bounds, 3.3 V logic/pull-up responsibility, and one bounded ESP-IDF-backed
recovery sequence before the common multi-device I2C service is implemented.

## In scope
- Compare the supported sensor interface limits and the ESP32-S3/ESP-IDF v6.0.2 master behavior.
- Define the shortest/common safe timing profile, including the SCD30 clock-stretch requirement.
- Define 3.3 V logic and external-versus-internal pull-up responsibility without hard-coding the parallel
  resistance of interchangeable regulated breakout modules. Require only proportionate electrical and
  populated-bus evidence.
- Define which transport failures trigger bus recovery, what the ESP-IDF bus reset already performs,
  retry limits, diagnostics, and the boundary between bus recovery and driver-owned device recovery.
- Incorporate an owner-accepted result into the SRS, decision log, hardware profile, open-question log,
  engineering baseline, plan, status, and durable project memory.

## Out of scope
- Implementing the common bus adapter, all-address discovery, inventory persistence/reconciliation,
  another sensor driver, runtime hot-plug, per-sensor reset/power switching, or display/input work.
- Closing global watchdog/latency budgets or remaining per-driver lifecycle policies.
- A fixed pull-up resistance, capacitance, or cable-length guarantee for arbitrary DIY module/wiring
  combinations, or oscilloscope characterization of every breadboard change.

## Acceptance checks
1. Every selected numeric timing bound is traceable to a supported-device specification or ESP-IDF
   behavior; temporary breakout pull-up combinations are not promoted to product constants.
2. The selected profile supports SCD30's documented clock stretching and does not rely on ESP32 internal
   pull-ups as the normal bus termination. The populated profile demonstrates a 3.3 V idle logic level
   and successful communication without requiring an exact resistance measurement.
3. Recovery is finite, uses the maintained ESP-IDF bus-clear implementation, distinguishes NACK from a
   stuck/timeout bus, emits bounded outcomes, and does not duplicate driver-level reinitialization.
4. `Q-HW-005` and `Q-HW-008` move to the closed table only after the owner accepts the complete package;
   no implementation change is made from an unaccepted proposal.

## Expected handoff
- Recommended contract and rationale
- Physical measurements/answers still required
- Accepted document changes or exact blocker
- Exact next implementation task
```

### Completed task packet: `ENG-QUALITY-02`

```markdown
# Task ENG-QUALITY-02: measured host-test framework adoption

Status: complete
Requirements: ARCH-013, ARCH-017; TEST-002, TEST-009, TEST-011, TEST-012
Depends on: ENG-QUALITY-01
Blocked by: none

## Objective
Replace opaque boolean/exit-code host-test failures with actionable source-line and expression diagnostics
only if a lightweight host-only framework demonstrates clear value at acceptable reproducibility and
build-maintenance cost.

## In scope
- Compare the smallest credible C++20 frameworks against no-exception compatibility, CMake/CTest
  integration, source-line and expected/actual diagnostics, pinned offline use, license, and measured clean
  host-build cost.
- Select one framework or explicitly retain the current approach based on recorded evidence.
- If selected, pin it as a host-only dependency, migrate the five maintained test executables without
  changing production contracts, and preserve the existing normal/sanitized repository gates.

## Out of scope
- Firmware dependencies or behavior, mocks generated by a framework, coverage thresholds, fuzzing,
  CI-provider configuration, target tests, and product requirement changes.

## Acceptance checks
1. The decision records candidates, rejection reasons, pin/offline behavior, license, and measured clean
   configure/build/test cost on the current macOS host.
2. A representative intentional failure demonstrates source location and useful expression/value output.
3. If adopted, all five maintained test executables use the selected framework and remain discoverable by
   CTest in normal and ASan/UBSan profiles; no production or target source includes the dependency.
4. The quick and full repository gates pass, and the clean target profile sizes remain unchanged.

## Expected handoff
- Changed files
- Commands/checks run and their results
- Candidate measurements and decision rationale
- Risks and exact recommended next task

Completion evidence: doctest v2.5.3, GoogleTest v1.17.0, and Catch2 v3.15.0 were compared under
AppleClang 21 with C++20, exceptions/RTTI disabled, and one clean single-job representative build.
doctest provided the same useful failure location/values at the lowest measured cost and is pinned as one
offline host-only header plus its MIT license. All 30 named cases across the five existing CTest
executables pass in normal and ASan/UBSan profiles. The quick/full gates pass; clean target profiles remain
enabled `0x2a6a0` and no-sensors `0x208a0`, proving no firmware dependency or size change. No firmware was
flashed.
```

### Completed task packet: `ENG-QUALITY-01`

```markdown
# Task ENG-QUALITY-01: low-cost host diagnostics and workflow entry point

Status: complete
Requirements: ARCH-013, ARCH-017; NFR-001, NFR-004; TEST-002, TEST-009, TEST-011
Depends on: ENG-DESIGN-02
Blocked by: none

## Objective
Improve defect detection and reduce contributor/agent workflow ambiguity without adding a runtime
dependency or a heavyweight parallel toolchain.

## In scope
- Provide checked-in normal and ASan/UBSan host-test profiles using the existing host sources and CTest
  registrations.
- Provide one repository entry point with a quick iterative gate and a full handoff gate that compose the
  existing focused checks rather than reimplementing them.
- Document the exact intended commands for people, cloud agents, and open local coding models.

## Out of scope
- Selecting or migrating to a third-party C++ test framework, coverage thresholds, fuzzing, CI-provider
  configuration, Doxygen, ShellCheck, or changes to firmware behavior.

## Acceptance checks
1. Normal and sanitized host profiles configure from clean trees, compile, and pass the same five CTest
   executables; sanitizer findings fail the sanitized profile.
2. The quick gate runs host tests, formatting, embedded-policy, shell-syntax, and patch-whitespace checks.
3. The full gate additionally runs ASan/UBSan host tests, Clang-Tidy, and clean enabled/disabled target
   profile builds.
4. Contributor, agent, baseline, decision, status, and durable-memory documents agree on the commands and
   the low-cost/tool-maintenance selection policy.

## Expected handoff
- Changed files
- Commands/checks run and their results
- Assumptions or unresolved questions
- Risks and exact recommended next task
```

### Completed task packet: `ENG-DESIGN-02`

```markdown
# Task ENG-DESIGN-02: outcome-led engineering priority

Status: complete
Requirements: ARCH-014 through ARCH-017; NFR-001, NFR-004, NFR-005; TEST-002
Depends on: ENG-DESIGN-01
Blocked by: none

## Objective
State explicitly that correctness, clear/cohesive design, and measured embedded efficiency are the
engineering outcomes. SOLID and other principles are review tools, not independent deliverables or
permission to add abstractions, indirection, code size, or runtime cost.

## Acceptance checks
- The normative architecture requirement establishes correctness first and requires design/resource
  trade-offs to preserve clarity and be supported by evidence proportional to their cost.
- The engineering baseline, coding standard, contributor/agent guidance, decision log, and durable memory
  use the same priority and reject checkbox refactoring.
- Existing implementation behavior is unchanged; documentation checks and `git diff --check` pass.

## Out of scope
- New runtime behavior, numeric release budgets, generalized performance tuning, or reopening the accepted
  provider/driver/evaluator contracts.
```

### Completed task packet: `ENG-DESIGN-01`

```markdown
# Task ENG-DESIGN-01: test structure and MCU-appropriate design contract

Status: complete
Requirements: ARCH-007, ARCH-013, ARCH-016; DRV-017, DRV-021; TEST-002, TEST-009,
TEST-011, TEST-012
Depends on: ENG-CONTRACT-01, CORE-REGISTRY-01
Blocked by: none

## Objective
Make the host-test layout scale by subsystem and turn the existing implicit SOLID direction into an
explicit, reviewable embedded contract. Preserve fixed costs: use runtime polymorphism only at stable
replaceable seams, prefer composition, and do not introduce RTTI, dynamic ownership, or speculative
class hierarchies.

## Acceptance checks
- Host tests are grouped below `core/` and `drivers/<family>/`; nested CMake files own explicit test
  executable entry points while the root owns shared host production libraries and policy.
- The SRS and engineering contract define responsibility, extension, substitution, interface, and
  dependency rules in observable terms, including when composition or inheritance is appropriate on a
  microcontroller.
- Public production headers and current implementations are reviewed against the contract; concrete
  violations are corrected without speculative framework work, and deferred architectural gaps are
  recorded rather than hidden.
- Static checks enforce safe virtual interfaces and explicit overrides in addition to the existing
  ownership/resource checks.
- Host CTest, target build, build profiles, format, static analysis, embedded policy, shell syntax, and
  `git diff --check` pass.

## Out of scope
- New sensors, common multi-driver scheduling, I2C recovery, inventory persistence/acceptance behavior,
  display/input work, or numeric resource budgets.
```

### Completed task packet: `CORE-REGISTRY-01`

```markdown
# Task CORE-REGISTRY-01: fixed-capacity sensor-provider registry

Status: complete
Requirements: ARCH-004, ARCH-006, ARCH-007, ARCH-009, ARCH-010, ARCH-014; DISC-001 through
DISC-004, DISC-008; DRV-013, DRV-014, DRV-016 through DRV-023, DRV-025; TEST-002, TEST-009
Depends on: SCD41-WALK-01, ENG-CONTRACT-01, ENG-SIZE-01
Blocked by: none

## Objective
Replace direct model-specific provider ownership and startup calls with a mandatory fixed-capacity
registry that enumerates only statically enabled providers and drives matching/creation through common
contracts. Adding another provider must not require model-name switches in common orchestration.

## Acceptance checks
- Registry provider capacity, registration order, duplicate/full behavior, and pointer/view lifetimes are
  explicit and allocation-free.
- Deterministic host tests use fake providers to prove empty, ordered registration, duplicate rejection,
  capacity exhaustion, endpoint matching, positive creation, mismatch isolation, and no model-specific
  branching in common registry logic.
- The SCD41 target path is registered only under `CONFIG_AQI_DRIVER_SCD41` and startup obtains it through
  the common registry rather than owning/calling a concrete provider directly.
- Probe and driver calls remain serialized and bounded; one provider mismatch/failure does not prevent an
  independent provider from being considered.
- Target build, enabled/disabled profiles, host CTest, format, static analysis, embedded policy, shell
  syntax, and `git diff --check` pass.

## Out of scope
- Full all-address I2C scanning, shared-bus recovery/electrical policy, accepted-inventory persistence or
  `Q-SENS-015`, multiple same-model instances, runtime hot-plug, a common multi-driver scheduler, and new
  physical sensor drivers.
```

### Completed task packet: `ENG-SIZE-01`

```markdown
# Task ENG-SIZE-01: measure and reduce profile resource cost

Status: complete
Requirements: ARCH-008, ARCH-014, ARCH-015; NFR-001, NFR-004, NFR-005; TEST-002
Depends on: SCD41-WALK-01, ENG-CONTRACT-01
Blocked by: none

## Objective
Replace the misleading whole-image "driver size" number with linked component evidence, apply only
measured low-risk reductions, and adopt concise driver component names while retaining `aqi` in global
code/configuration namespaces where it prevents collisions.

## Acceptance checks
- Enabled-versus-disabled evidence distinguishes one-time core/I2C costs, driver/protocol code, target
  composition/logging, string literals, and static RAM.
- The optional component is named `scd4x`; project namespaces and global Kconfig symbols retain `aqi`.
- A repeatable repository command reports image delta and the linked driver's flash/static-RAM
  contribution so later driver tasks cannot present the entire dependency closure as driver code.
- At least one measured low-risk reduction is accepted without weakening SCD41 behavior, diagnostics,
  host coverage, or the allocation-free contract.
- Both target profiles, host tests, format, static analysis, embedded-policy, shell syntax, and
  `git diff --check` pass.

## Out of scope
- Final numeric product resource budgets (`Q-NFR-005`), registry implementation, I2C recovery, new
  sensor behavior, partition-table changes, or removal of the temporary headless diagnostics surface.
```

### Completed task packet: `ENG-CONTRACT-01`

```markdown
# Task ENG-CONTRACT-01: enforce the embedded engineering contract

Status: complete
Requirements: ARCH-003, ARCH-004, ARCH-006, ARCH-008 through ARCH-010, ARCH-013; DRV-023; DATA-016; TEST-002
Depends on: SCAFFOLD-01, SCD41-WALK-01
Blocked by: none

## Objective
Make the resource and maintenance rules mechanically visible before another component is added: keep
project-owned firmware free of dynamic allocation, retain finite state and stack discipline, use one
documented source/header layout, and prove that an optional sensor driver can be removed from a build.

## Acceptance checks
- All project headers use `.h`; public cross-component API remains under `include/`, while private
  driver implementation files live together below the driver component.
- ESP-IDF `SRC_DIRS` discovers source files without a per-file CMake list; adding a directory remains an
  explicit, reviewable build-profile action.
- `CONFIG_AQI_DRIVER_SCD41` includes or excludes the complete SCD41 runtime path and inactive registry
  entry; both configurations compile.
- A repository-owned embedded-policy check rejects project production uses of heap allocation, owning
  dynamic STL facilities, variable-length arrays, recursion by policy, and `.hpp` headers.
- The coding/documentation contract defines ownership, units, bounds, error semantics, public-API
  documentation, and the required format/static/host/build checks without requiring comments that merely
  restate code.
- Default target build, SCD41-disabled target build, host tests, format, static analysis, embedded-policy
  check, shell syntax, and `git diff --check` pass.

## Out of scope
- Numeric release budgets for flash, RAM, stack, CPU, or latency; these remain open product acceptance
  questions and shall be measured before being fixed.
- Provider registry implementation, additional drivers/services, I2C recovery, inventory persistence,
  UI work, or behavioral changes to the verified SCD41 pipeline.
```

### Completed requirements package: `REQ-ROUND-03`

- Package A is accepted and incorporated as `DEC-042`: SCD41 periodic timing, warm-up, freshness, recovery, read-only initial calibration policy, and the five-state quality model are fixed.
- The extensibility check is incorporated as `DEC-043`: `ISensorDriverProvider` and `ISensorDriver` form the only sensor-specific boundary visible to common orchestration, with injected services, bounded results, and reusable conformance tests.
- The source/inventory clarification is incorporated as `DEC-044` and `DEC-045`: fixed per-capability priorities select the highest eligible source without fusion or dynamic scoring; startup inventory reconciliation and device-fault visibility are independent of fallback data availability; runtime hot-plug discovery is absent.
- The later compensation correction is incorporated as `DEC-062`: common orchestration may feed
  manufacturer-supported canonical/derived context through declared source-independent driver inputs;
  priorities remain aggregator-owned, runtime inputs are optional/non-blocking, and calibration remains a
  separately authorized operation. The corresponding common contract/graph implementation is
  `CORE-INPUT-01`, not part of the completed SCD41 walking skeleton.
- The catalog/priority package is incorporated as `DEC-046` and `DEC-047`: the complete initial measured capability set and SGP30/SPS30 semantics are fixed, source-specific evidence is separated from capability semantics, and `uint16` priorities use large stable gaps for future sensor insertion.
- The evaluator package is incorporated as `DEC-048` through `DEC-050`: `indoor_attention_v1` defines independent domain conditions, worst-domain overall attention, deterministic dominant factor/actions, exact bands, bounded PM state, asymmetric hysteresis, and missing/degraded behavior without a numeric indoor AQI.
- The phase-specific walking-skeleton gate is closed. Remaining P0 sensor questions apply to later drivers, maintenance, or release evidence and do not block the SCD41 slice below.

### Completed task evidence: `SCD41-SPIKE-01`

- Related SRS requirements: `HW-012`, `HW-014`, `HW-022`, `DISC-001`, `DISC-002`, `DISC-005`, `DRV-003`, `SEC-001`, `DIAG-009`, `TEST-004`.
- Depends on: `SCAFFOLD-01`, `HW-CARRIER-01`, `SENSOR-MATRIX-01`.
- Acceptance: the host parser rejects invalid CRC/length; the ESP-IDF v6.0.2 target builds; the reference board reported SCD41 serial `<sensor-serial>` and eight consecutive CRC-valid samples over native USB serial. The populated-bus scan also reported ACKs at `0x3C`, `0x58`, `0x61`, `0x62`, `0x69`, and `0x76`; only `0x62` was positively identified by this task.
- Scope boundary: this is hardware-confidence evidence, not the conforming product driver. It shall not claim the common I2C service, complete lifecycle, mock bus, inventory, product timing/quality semantics, or full `TEST-003`/`TEST-009` coverage.

### Completed task packet: `SCD41-WALK-01`

```markdown
# Task SCD41-WALK-01: conforming SCD41-to-attention vertical slice

Status: complete
Requirements: SRS v0.18 contract before `DEC-062`: ARCH-001, ARCH-002, ARCH-006, ARCH-007, ARCH-013; DISC-001 through DISC-005; DRV-001 through DRV-004, DRV-007 through DRV-011, DRV-013 through DRV-025; SCD41-001 through SCD41-006; DATA-001 through DATA-023; AGG-001 through AGG-012; EVAL-001 through EVAL-013; AQI-001 through AQI-009, AQI-012 through AQI-018; DIAG-002, DIAG-004, DIAG-009; TEST-002, TEST-003, TEST-009 through TEST-013, TEST-015, and the applicable CO2/comfort parts of TEST-016. The v0.19 input-interface migration is pending under `CORE-INPUT-01`.
Depends on: SCAFFOLD-01, HW-CARRIER-01, SCD41-SPIKE-01, REQ-ROUND-03
Blocked by: none

## Objective
Replace the one-off SCD41 diagnostic flow with one host-testable production-shaped path that positively identifies an SCD41, advances its accepted lifecycle, emits common raw metrics, selects generic canonical metrics, derives CO2/comfort/overall attention, and exposes a bounded presentation-neutral snapshot over the existing UART development surface.

## In scope
- Add the smallest project-owned bounded types and interfaces needed by this slice, including `ISensorDriverProvider`, `ISensorDriver`, injected monotonic clock/I2C services, capability/source descriptors, metric/quality/provenance types, driver health, bounded operation results, and typed evaluator outputs.
- Adapt the existing CRC-checked SCD41 protocol code into a provider and non-blocking runtime driver implementing the exact section 6.4 state machine without sensor-persistent writes.
- Register the three SCD41 sources with stable section 7.4 priorities and pass them through model-agnostic aggregation.
- Implement the CO2 and comfort portions of `indoor_attention_v1`, including exact boundaries, 30/120-second transition timing, recovery margins, quality propagation, dominant factor, and typed action. Treat PM and TVOC domains as disabled in this slice's build profile, not as missing sensors.
- Produce a fixed-capacity screen/status model and bounded UART rendering that shows current canonical values, quality/reason, SCD41 identity/health, CO2/comfort conditions, overall attention, dominant factor, and action ID/text.
- Add reusable provider/driver conformance seams and deterministic host tests using fake I2C and fake monotonic time. Preserve or migrate the existing wire-parser tests.

## Out of scope
- SCD30, SPS30, SGP30, BME280/BMP280 drivers; PM window and TVOC evaluator implementation.
- Accepted-inventory persistence or its unresolved user acceptance workflow.
- Generic discovery of the other observed I2C addresses, runtime hot-plug, bus electrical/recovery selections, or per-sensor power switching.
- Display, touch, GUI runtime, network services, long-term history, calibration, compensation changes, ASC writes, or a generic rule/plugin framework.
- Claims of assembled-device accuracy or completion of the full sensor/evaluator matrix.

## Required context
- `AGENTS.md`, `STATUS.md`, `MEMORY.md`, and this packet.
- `docs/SRS.md` sections 4, 6, and 7; `docs/ENGINEERING_BASELINE.md` host-test, driver, evaluator, time, and diagnostics sections.
- Existing `components/scd4x/`, `main/`, `tests/host/`, build manifests, and board profile.

## Constraints
- Native ESP-IDF v6.0.2 and C++20 only; exceptions/RTTI disabled; no parallel PlatformIO graph.
- No sensor-model branch above the provider/driver boundary and no ESP-IDF/vendor type in a public core contract.
- No private recurring driver task, hidden global service, unbounded collection, recurring steady-state heap allocation, or persisted evaluator state.
- Keep the code changes reviewable: generalize only contracts exercised by this vertical slice and leave explicit extension seams for later drivers.

## Acceptance checks
1. Host tests prove positive/mismatched provider probing, CRC/range rejection, exact lifecycle/warm-up/freshness/recovery transitions, bounded batches, capability stability, unsupported-maintenance rejection, and shutdown through fake services.
2. Host tests prove source eligibility/priority/provenance and CO2/comfort threshold boundaries, quality propagation, dominant-factor/action mapping, 30/120-second dwell, recovery margins, and reboot reset using fake monotonic time.
3. The target build, host CTest suite, formatting check, static-analysis check, shell syntax checks, and `git diff --check` pass with the pinned commands.
4. On the reference board, UART evidence identifies the same physical SCD41 and reports repeated canonical CO2/temperature/humidity plus derived CO2/comfort/overall outputs without display dependencies or sensor-persistent writes.
5. Requirement links and the exact validation evidence are recorded in `STATUS.md`; no full-driver, accuracy, inventory-persistence, PM/VOC, or display claim is made.

## Expected handoff
- Changed files.
- Commands/checks run and their results.
- Hardware evidence and validation boundary.
- Assumptions or unresolved questions.
- Risks and exact recommended next task.
```

Completion evidence: all four host test executables pass; target build, formatting, project-owned
static analysis, shell syntax, and diff checks pass; the final target image was flashed through native
USB; the physical SCD41 was positively identified as serial `<sensor-serial>`; and the uninterrupted
driver/aggregator/evaluator stream changed from `degraded/warming_up` to `valid/none` after the
specified 120-second warm-up. Full inventory persistence, other drivers, PM/VOC domains, display,
and assembled-device accuracy remain outside this task.

## Local-model task packet

Give a model exactly one packet at a time:

```markdown
# Task <stable ID>: <short outcome>

Status: ready
Requirements: <SRS IDs>
Depends on: <completed task IDs>
Blocked by: none

## Objective
<one observable outcome>

## In scope
- <bounded change>

## Out of scope
- <adjacent work that must not be added>

## Required context
- <specific files and sections to read>

## Constraints
- <hardware, memory, interface, and compatibility constraints>

## Acceptance checks
1. <observable or automated check>

## Expected handoff
- Changed files
- Commands/checks run and their results
- Assumptions or unresolved questions
- Risks and exact recommended next task
```

## Task completion rule

A coding task is complete only when its implementation, tests, requirement links, relevant documentation, and `STATUS.md` handoff agree. Passing compilation alone is not completion. If a local model makes an assumption that is not in the packet or normative docs, treat the output as incomplete until the assumption is approved or removed.
