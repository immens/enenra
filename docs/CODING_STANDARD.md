# Embedded coding standard

Status: accepted

Last updated: 2026-08-19

This contract applies to project-owned production code under `main/`, `components/`, and `drivers/`.
Host tests may use desktop-only conveniences when they do not leak into production contracts. Product
behavior remains governed by `SRS.md`; numeric release budgets remain open under `Q-NFR-005`.

## Resource ownership

- Project-owned production code does not call `new`, `delete`, C heap functions, ESP heap-allocation
  functions, or dynamic FreeRTOS object-creation APIs. It does not use owning dynamic standard-library
  containers, strings, smart pointers, or type-erased callbacks.
- Storage has a compile-time or build-profile capacity. Capacity exhaustion returns an explicit status,
  counter, or degraded state; it must not silently truncate data that affects product behavior.
- Long-lived and large bounded objects have one explicit owner and static lifetime or another reviewed
  fixed-storage lifetime. They are not placed on a small task stack for convenience.
- Production compilation rejects variable-length arrays and stack frames larger than 1024 bytes. This is
  a per-frame guardrail, not the final task-stack budget. Actual task high-water marks and peak/steady RAM
  remain release evidence required by `Q-NFR-005`.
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

## Source layout

- Public cross-component headers live under `<component>/include/<project namespace>/`.
- Private headers live beside the `.cpp` files that implement the same bounded subsystem. Do not create an
  `include/`/`src/` split inside a private driver family merely for symmetry.
- Reusable non-hardware core components remain under `components/`. An optional sensor-family component
  lives under `drivers/<family>/`; do not add a redundant project prefix to that directory/component name.
  `main/` is the product composition root.
- C++ headers use `.h`; implementations use `.cpp`. Header-only code is limited to templates, constexpr
  data/functions, and genuinely trivial inline accessors.
- ESP-IDF components use `idf_component_register(SRC_DIRS ...)` for project source discovery. Standalone
  host libraries use `file(GLOB ... CONFIGURE_DEPENDS)`. Adding a source file requires `idf.py reconfigure`
  if the current build tree does not reconfigure automatically.
- Test executable entry points and acceptance profiles remain explicitly listed so adding code cannot
  silently create or skip a test.
- Global C++ namespaces, public include paths, and Kconfig symbols retain the `aqi` project prefix to avoid
  collisions. Driver component names and subsystem log tags use the concise sensor/family name.

## Build-time features

- Optional production features are positive Kconfig booleans. Names use `AQI_DRIVER_*`, `AQI_EVALUATOR_*`,
  `AQI_SERVICE_*`, or another reviewed subsystem prefix.
- Disabling an option excludes its implementation source directories, registrations, and product
  composition calls from the target image. ESP-IDF v1 discovers `REQUIRES` before Kconfig is loaded, so a
  disabled component may still make SDK dependency libraries part of the build graph; unreferenced code
  must not enter the linked image. A disabled required domain is not reported as a failed runtime device.
- Core contracts, registries, configuration validation, aggregation, and pipeline infrastructure are not
  optional. Do not use Kconfig to create incompatible copies of their public contracts.
- Add flags when an implementation or maintained build profile exists. Do not add placeholder MQTT/UI/etc.
  switches that select no code; reserve the name and add the option with the feature.

## Code and API documentation

- Code, identifiers, diagnostics, schemas, and commit-ready documentation are English.
- Every production header contains `@file` and `@brief`. Public APIs document the facts that callers cannot
  infer from the type system: ownership and lifetime, units, valid ranges, capacity, timing, thread/task
  context, state preconditions, and failure/status semantics.
- Comments explain intent, invariants, hardware constraints, or non-obvious trade-offs. Do not require or
  add comments that only restate an identifier or line of code.
- Public contracts use project-owned fixed-width and bounded types. ESP-IDF, FreeRTOS, and vendor types stay
  behind target adapters.
- Stable requirement, capability, event, and action identifiers are not renamed casually. Incompatible
  public-contract changes update the SRS/decision record and all implementations/tests in one task.

## Mechanical checks

| Check | Enforced property |
|---|---|
| `./tools/check-format.sh` | Repository C/C++ formatting |
| `./tools/check-static.sh` | Analyzer, bug-prone, performance, readability, recursion, and ownership diagnostics |
| `./tools/check-embedded.sh` | Header extension/docs and prohibited project-owned allocation facilities |
| `./tools/check-build-profiles.sh` | Clean-default versus sensor-disabled source/image selection and component/object resource attribution |
| host CMake/CTest commands | Deterministic hardware-independent behavior |
| `./tools/idf.sh build` | Default ESP32-S3 profile, warnings and frame/VLA guards |
| `git diff --check` | Patch whitespace integrity |

The scripts are minimum gates, not proof of compliance. Review still checks bounds, object lifetimes,
algorithmic cost, task stack placement, and whether comments describe the actual contract.
