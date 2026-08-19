# Delivery plan

Last updated: 2026-08-19

Plan status: phase 4 / no active task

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
| 4. Core-contract consolidation | `in_progress` | Reusable capability, metric, quality, registry, aggregator, evaluator, configuration, and event contracts extracted from the working slice | Data/quality/source-selection contracts approved; deterministic host tests pass |
| 5. I2C discovery and recovery | `blocked` | Serialized I2C HAL, safe probing, inventory, mismatch reporting, and bounded recovery paths | Bus electrical/timing and discovery/acceptance behavior approved; fake-bus and hardware tests pass |
| 6. Remaining sensor drivers | `blocked` | SCD30, SPS30, SGP30, and positively identified BME280/BMP280 support | Per-device contracts approved; conformance and selected hardware tests pass |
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
Requirements: ARCH-001, ARCH-002, ARCH-006, ARCH-007, ARCH-013; DISC-001 through DISC-005; DRV-001 through DRV-004, DRV-007 through DRV-011, DRV-013 through DRV-025; SCD41-001 through SCD41-006; DATA-001 through DATA-023; AGG-001 through AGG-012; EVAL-001 through EVAL-013; AQI-001 through AQI-009, AQI-012 through AQI-018; DIAG-002, DIAG-004, DIAG-009; TEST-002, TEST-003, TEST-009 through TEST-013, TEST-015, and the applicable CO2/comfort parts of TEST-016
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
