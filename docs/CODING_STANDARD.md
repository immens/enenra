# Embedded coding standard

Status: accepted

Last updated: 2026-12-18

These rules apply to project code in `firmware/{core,shared,services,presentation,drivers,main}/`.
Host tests may use desktop libraries if production interfaces stay independent of them. Product
behavior and resource acceptance follow the [current SRS](SRS.md#14-non-functional-requirements)
and [workload criteria](DECISIONS.md#size-resources-for-the-supported-workload-dec-234).

## Resource ownership

- Project-owned production code does not call `new`, `delete`, C heap functions, ESP heap-allocation
  functions, or dynamic FreeRTOS object-creation APIs. It does not use owning dynamic standard-library
  containers, strings, smart pointers, or type-erased callbacks.
- Storage has a compile-time or build-profile capacity. Capacity exhaustion returns an explicit status,
  counter, or degraded state; it must not silently truncate data that affects product behavior.
- Sensor-path capacities are derived from the enabled drivers' provider, possible-instance, endpoint,
  source, and input metadata. Do not add an independent common-code maximum when the configured component
  set can provide the bound; metadata and the descriptors or composition objects it describes must be
  checked together at compile time and by the integration analyzer.
- Long-lived and large bounded objects have one explicit owner and static lifetime or another reviewed
  fixed-storage lifetime. They are not placed on a small task stack for convenience.
- Production compilation rejects variable-length arrays and stack frames larger than 1024 bytes. This is
  a per-frame guardrail, not the final task-stack budget. Actual task high-water marks and peak/steady RAM
  remain release evidence required by `NFR-008` through `NFR-014`.
- Recursion is prohibited in production firmware. Work per scheduler step, retry count, loop cardinality,
  queue depth, registry size, diagnostic context, and history/window length must be finite and visible in
  code or profile data.
- Drivers do not create private recurring tasks. Blocking peripheral calls have an accepted timeout;
  state machines return the next monotonic deadline to common orchestration.
- `std::array`, `std::span`, `std::string_view`, POD value types, and fixed-capacity project containers are
  preferred. Single-precision arithmetic is acceptable where the sensor/data contract requires it; avoid
  implicit double promotion and repeated conversions in hot paths.

ESP-IDF or a pinned third-party component may allocate internally. Such a dependency must be reviewed for
when and how much it allocates, isolated behind a project adapter, and measured in the applicable build
profile. A need for project-owned dynamic allocation is an architecture decision: document the bound,
lifetime, failure behavior, and evidence before adding code or suppressing a check.

The fixed virtual dispatch used by `ISensorDriver`, `ISensorDriverProvider`, and `IEvaluator` is an
intentional constant-cost boundary. RTTI and exceptions remain disabled; registrations and instances are
fixed-capacity and statically owned.

## Engineering outcome order

Apply this order when principles or implementations compete:

1. Preserve required behavior, contracts, failure handling, and testability.
2. Choose the clearest cohesive design with the least accidental complexity.
3. Minimize bounded MCU cost using reproducible flash, RAM, stack, or runtime evidence where the choice is
   material.

Do not refactor merely to demonstrate SOLID, a pattern, a preferred syntax, or a tool metric. Every new
abstraction or indirection must solve a current requirement or replaceable seam and justify its code,
memory, dispatch, and cognitive cost. Conversely, do not keep obscure or fragile code for a trivial size
win. Compare resource use when it can affect the decision. Explain material trade-offs.
Split, merge or move internals when that simplifies maintenance while preserving ownership,
dependency direction, build exclusion and public behavior. File and layer counts are incidental.

## Design and polymorphism

Apply SOLID to architecture and public seams under the outcome order above, not as a demand to create a
class or virtual function for every operation:

- **Single responsibility:** a component/type owns one cohesive reason to change. Drivers acquire and
  validate device data; the aggregator selects sources; evaluators derive policy; adapters translate
  platform APIs. A large state machine may remain one class when splitting it would divide one invariant
  across owners.
- **Open/closed:** put an abstraction at a variation point required by the SRS or already represented by
  multiple implementations. Extend drivers, evaluators, and target adapters through their common
  contracts; do not add model-name branches to common consumers. Do not create speculative interfaces for
  code with no stable variation point.
- **Liskov substitution:** production implementations and fakes obey the same preconditions,
  postconditions, status meanings, ownership/lifetime rules, capacity limits, and monotonic-time semantics.
  A fake may make behavior deterministic but may not weaken the contract. Reusable conformance tests cover
  each implementation family where behavior is hardware-independent.
- **Interface segregation:** public interfaces are narrow and cohesive from the consumer's perspective.
  Do not expose internal state-machine helpers merely for tests, and do not create a service-locator or
  catch-all platform interface. Do not split a cohesive interface solely to reduce its method count when
  doing so would add lookups, RTTI, ownership ambiguity, or inconsistent lifecycle views.
- **Dependency inversion:** domain and orchestration code depend on project-owned contracts. ESP-IDF,
  FreeRTOS, vendor-library, and peripheral types stay in adapters at the composition boundary.

Composition is the default reuse mechanism. Public inheritance is used for substitutable contracts;
implementation inheritance requires a documented shared invariant and shall not form a deep concrete
hierarchy. Polymorphic base classes have public virtual destructors, overriding functions use `override`,
and concrete polymorphic leaves use `final` unless an accepted task requires another level.

Runtime polymorphism remains non-owning and statically composed. Production code does not use `dynamic_cast`,
`typeid`, RTTI-dependent dispatch, heap-owned polymorphic objects, or type-erased owning callbacks. Prefer
ordinary value types, free functions, templates, or `constexpr` data when runtime substitution is not
needed; review template/static-polymorphism use for duplicated code size.

## Sharing code

Share a rule when its callers need the same behavior and should change together. Check the
dependency direction in the [architecture](ARCHITECTURE.md#component-and-dependency-direction)
before moving it. A small repeat is preferable when callers own different policies.

| Scope | Owner and boundary |
|---|---|
| One subsystem | Keep the function private beside its callers. |
| Several sensor families | Use `drivers/common/` for shared protocol operations. Each family owns its state, timing and registration. It must build independently of its peers. |
| Hardware-independent station behavior | Use the relevant domain contract in `core/`. Keep device models and transport details outside it. |
| Several independent subsystems | Use `shared/` for bounded operations on caller data. The binary codec moves bytes. Record owners choose fields, versions and validation. |
| ESP-IDF adapters | Keep SDK types and I/O in `main/platform/`. Repositories retain their own keys, write guarantees and recovery rules. |

Prefer a function with explicit inputs, results and buffer lifetimes. Keep mutable state with
its owner. Preserve error distinctions and deadlines. Expose only what other components call.
Check both callers when merging paths, including a failure or boundary where their behavior
could diverge. For optional features, ensure shared code cannot pull in a disabled implementation.

## Source layout

- Public cross-component headers live under `<component>/include/<project namespace>/`.
- Private headers live beside the `.cpp` files that implement the same bounded subsystem. Do not create an
  `include/`/`src/` split inside a private driver family merely for symmetry.
- `firmware/` is the single self-contained ESP-IDF project within the wider product monorepository.
  Mandatory domain code lives under `firmware/core/`, narrow cross-subsystem infrastructure under
  `firmware/shared/`, product services under `firmware/services/`, and output/API projections under
  `firmware/presentation/`. Optional sensor-family components live under `firmware/drivers/<family>/`,
  while helpers shared only by drivers live under `firmware/drivers/common/`. Do not add a redundant
  project prefix to a driver directory/component name. `firmware/main/station/` owns product composition,
  `firmware/main/platform/` owns private ESP-IDF adapters, and `firmware/main/diagnostics/` owns target-only
  diagnostic facilities.
- Do not create empty project-level hardware, enclosure, service, or asset directories. Add a new root
  subtree when it owns maintained non-firmware artifacts, and keep firmware manifests/generated state
  inside `firmware/`.
- C++ headers use `.h`; implementations use `.cpp`. Header-only code is limited to templates, constexpr
  data/functions, and genuinely trivial inline accessors.
- ESP-IDF components use `idf_component_register(SRC_DIRS ...)` for project source discovery. Standalone
  host libraries use `file(GLOB ... CONFIGURE_DEPENDS)`. Adding a source file requires `idf.py reconfigure`
  if the current build tree does not reconfigure automatically.
- Test executable entry points and acceptance profiles remain explicitly listed so adding code cannot
  silently create or skip a test.
- Global C++ namespaces, public include paths, and Kconfig symbols use the `enenra` project prefix to avoid
  collisions. Driver component names and subsystem log tags use the concise sensor/family name.

## Build-time features

Board-owned sensor drivers remain drivers for functional selection, but are not environmental providers.
The explicit `local_system` role in `DRIVER_INTEGRATION.md` retains source-exclusion/host/reference checks
without environmental capacity metadata, inventory slots, or registration functions.

- Functional inclusion settings are limited to positive `ENENRA_DRIVER_*` sensor-family booleans.
  HMAC project-NVS protection is a separate security profile,
  not a functional module selector. Do not add a switch for a mandatory product service.
- Every `ENENRA_DRIVER_*` sensor component declares all five hidden
  `ENENRA_CAPACITY_<FAMILY>_*` contributions required by the configured sensor
  profile. It satisfies every integration point in `DRIVER_INTEGRATION.md`. The project-owned analyzer
  enforces the mechanical portion; do not replace it with an exponential matrix of arbitrary flag
  combinations.
- A component that owns runtime settings declares a hidden `ENENRA_CAPACITY_<COMPONENT>_SETTINGS`
  contribution, statically owns every descriptor key/option token, and registers exactly that many
  descriptors when enabled. The configured sum sizes core storage; disabling the component removes its
  registration and contribution rather than leaving a dormant runtime entry.
- Disabling an option excludes its implementation source directories, registrations, and product
  composition calls from the target image. ESP-IDF v1 discovers `REQUIRES` before Kconfig is loaded, so a
  disabled component may still make SDK dependency libraries part of the build graph; unreferenced code
  must not enter the linked image. A disabled required domain is not reported as a failed runtime device.
- Core contracts, registries, configuration validation, aggregation, and pipeline infrastructure are not
  optional. Do not use Kconfig to create incompatible copies of their public contracts.
- Add flags when an implementation or maintained build profile exists. Do not add placeholder MQTT/UI/etc.
  switches that select no code; reserve the name and add the option with the feature.

## Code and API documentation

- Write code, identifiers, diagnostics, logs, schemas and documentation in English. Questions and
  working documents for owner review may be in Russian, including when committed. Record accepted
  requirements and technical decisions in English in their authoritative documents.
- Every production header contains `@file` and `@brief`. Public APIs document the facts that callers cannot
  infer from the type system: ownership and lifetime, units, valid ranges, capacity, timing, thread/task
  context, state preconditions, and failure/status semantics.
- Comments explain intent, invariants, hardware constraints, or non-obvious trade-offs. Do not require or
  add comments that only restate an identifier or line of code.
- Public contracts use project-owned fixed-width and bounded types. ESP-IDF, FreeRTOS, and vendor types stay
  behind target adapters.
- Stable requirement, capability, event, and action identifiers are not renamed casually. Incompatible
  public-contract changes update the SRS/decision record and all implementations/tests in one task.

## Logging

- A log tag names the concise stable owner of the record; an event ID names what happened. Product
  orchestration uses subsystem tags such as `station`, `aggregator`, `evaluator`, and `driver_input`.
  Sensor-owned records use the statically stored `DriverIdentity::driver_type`; common code does not branch
  on a concrete sensor model merely to choose a tag.
- Target platform/resource evidence uses the fixed presentation-neutral diagnostics contract and remains
  outside sensor discovery, aggregation, evaluator metrics, and serial-only periodic logging.
  Station-cycle wall elapsed time includes bounded waits and logging; it may not be renamed or interpreted
  as global or per-core CPU utilization.
- The ordinary firmware emits WARN/ERROR only. WARN reports an actionable degradation or caveat and ERROR
  reports a confirmed internal/device/platform failure requiring stronger attention. Successful lifecycle,
  identity, source-selection, input-application, summary, and other bring-up records are INFO; periodic
  successful pipeline snapshots, raw competing measurements, and high-rate implementation detail are
  DEBUG. INFO/DEBUG shall not be promoted into the ordinary profile to make a local investigation easier.
- Sensor failures use the common stable symbolic status and operation-context vocabulary plus bounded
  numeric detail when it adds protocol or manufacturer evidence. A positive manufacturer-reported
  internal hardware fault is ERROR; failure of a best-effort diagnostic read is WARN and may not replace
  the acquisition or lifecycle error that triggered it. Common logging code shall not branch on a sensor
  model to reinterpret an otherwise common error contract.
- The ordinary image keeps ESP-IDF runtime per-tag level mutation disabled and compiles out INFO/DEBUG call
  sites. A diagnostic image is built with `./tools/idf-debug.sh <tag[,tag...]|all> ...`: one stable tag
  selects one owner, a comma-separated set selects related owners, and `all` compiles every project-owned
  INFO/DEBUG call site. Per-tag control exists only in that diagnostic image. Unselected owners and ESP-IDF
  subsystems remain WARN. Discovered drivers apply their selected `DriverIdentity::driver_type` directly;
  adding a driver shall not add its tag to a common orchestration list. Any future runtime
  configuration surface requires a separate resource/security decision.
- Logs emitted during one orchestration pass use the common zero-padded `cycle` prefix and fixed-width
  `phase` column. Preserve those widths and vocabulary when adding a participating record; never add
  decorative separator-only log records. Startup work uses cycle zero, while normal cycles wrap
  explicitly from the unsigned 64-bit maximum to one.
- Diagnostic text is not a golden-test protocol. Tests cover the typed domain events and state changes
  that produce it; target observation checks usefulness and source association proportionally without
  freezing prose or field order.

## Monotonic arithmetic

- Construct deadlines with `monotonic_deadline_after()`; do not add durations directly to a
  `MonotonicTimeMs`. Evaluate age with `monotonic_elapsed()` when a backward value must become invalid or
  stale. A deliberately guarded subtraction may remain only when its backward-time behavior is explicit.
- Treat the saturated maximum deadline as far-future and bound any conversion to a narrower scheduler or
  peripheral timeout type before conversion. Do not rely on unsigned wrap as a timer technique.

## Web observation and HTTP ownership

- Reuse `observeOperation` for any browser mutation with a receipt and result route. Submit once,
  correlate the client ID and the positive station request ID, and define a hard browser-monotonic deadline
  that covers failures, missing results, and repeated active results. Size it for the station's documented
  maximum execution time. A timeout is an unconfirmed outcome. Cancel the observer on teardown.
- Treat a receipt as admission. For commands that persist data or restart the station, establish the
  outcome from the owning resource after verification or recovery. Keep persistence recovery read-only
  while the result of a write remains unknown.
- Reuse `startVisiblePoll` for periodic visible-page reads. Define cadence, backoff, visibility and
  navigation behavior per resource. Keep the last usable snapshot and accepted cadence on HTTP 304.
  Leave polling timers and visibility listeners to the scheduler. Guard against overlapping reads and
  stale completions. Bulk reads and operation observers that share a displayed resource must share
  its publication order. A superseded response must not be used by the observer for recovery decisions.
- Keep target HTTP read routes, mutation routes and station publication in their owning units. Read routes
  take bounded copies and release snapshot locks before sending. Mutations validate and authorize
  before reserving a command, then use the shared receipt delivery to release or cancel the reservation.
  Reuse the common bounded intake and typed mutation slot. Keep command execution and domain-specific
  validation with the station or service owner. Use private adapter interfaces for shared state.
- Coalesce superseded periodic snapshots. Retain one-shot control states and explicit withdrawals
  until the adapter acknowledges the bounded copy. Retry while the producer is paused as well as running.
- For changes to these boundaries, cover busy and terminal results, missing or interrupted responses,
  repeated active results, and teardown as applicable. Cover hidden/visible transitions and HTTP 304
  when changing periodic reads. Use Chromium fixtures for browser behavior and host tests for mailbox state.

## Mechanical checks

| Check | Enforced property |
|---|---|
| `./tools/check-format.sh` | Repository C/C++ formatting |
| `./tools/check-static.sh` | Analyzer, bug-prone, performance, readability, recursion, ownership, safe virtual destructors, and explicit override diagnostics |
| `./tools/check-embedded.sh` | Header extension/docs and prohibited project-owned allocation facilities |
| Python tool tests in `./tools/check.sh full` | Dependency-free host-tool parsing, evidence, and failure contracts |
| `./tools/check-build-profiles.sh` | Fingerprinted default/sensor-disabled graph exclusion; clean paired attribution in explicit `measure` mode |
| host CMake/CTest commands | Deterministic hardware-independent behavior |
| `./tools/idf.sh build` | Default ESP32-S3 profile, warnings and frame/VLA guards |
| `git diff --check` | Patch whitespace integrity |

Select [checks by scope](../CONTRIBUTING.md#required-checks). Review still checks responsibility and
dependency direction, substitutability, interface size, abstraction cost, bounds, object lifetimes,
algorithmic cost, task stack placement, and whether comments describe the actual contract.
