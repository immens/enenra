# Agent operating contract

This file applies to the entire repository. A more deeply nested `AGENTS.md` may add or override instructions only for its own subtree.

## Mission

Build the ESP32 Indoor Air Quality Station described by `docs/SRS.md` through small, reviewable, requirement-linked steps. The workflow must remain usable by cloud agents and open local coding models; do not depend on hidden conversation context.

## Read before acting

Read these files in order:

1. `AGENTS.md` — working rules and document precedence.
2. `STATUS.md` — current stage, active item, and blockers.
3. `MEMORY.md` — durable project facts and accepted constraints.
4. `PLAN.md` — phase order, gates, and task-packet format.
5. `docs/ENGINEERING_BASELINE.md` — accepted implementation constraints and open tooling selections.
6. `docs/ARCHITECTURE.md` — implemented data flow, class hierarchy, ownership, and deferred boundaries.
7. `docs/CODING_STANDARD.md` and `CONTRIBUTING.md` for production code or build changes; also read
   `docs/DRIVER_INTEGRATION.md` when adding or changing a sensor driver.
8. `docs/README.md` and the relevant sections of `docs/SRS.md`.
9. Relevant entries in `docs/OPEN_QUESTIONS.md` and `docs/DECISIONS.md`.

Read `docs/ROADMAP.md` only when a task explicitly evaluates or promotes post-PoC scope.

Read only the SRS sections needed for the active task after the initial orientation. Do not treat chat history as the only source of a requirement or decision.

## Document authority

When documents disagree, use this order:

1. `docs/SRS.md` — the sole normative product requirements specification for the current PoC.
2. Accepted user answers already incorporated into `docs/SRS.md`.
3. `docs/DECISIONS.md` — rationale and decision traceability.
4. `docs/ENGINEERING_BASELINE.md` — accepted implementation constraints; it must not redefine product behavior.
5. `MEMORY.md` — concise working context; it must agree with the documents above.
6. `PLAN.md` and `STATUS.md` — execution state, not product requirements.
7. `docs/ROADMAP.md`, explanatory notes, and chat history — non-normative until selected work is promoted into the SRS.

`docs/OPEN_QUESTIONS.md` is not normative. An unanswered question is not permission to choose an answer. If a missing answer can materially change interfaces, hardware, stored data, security, or acceptance criteria, stop that task and surface the relevant `Q-*` item.

## Current project stage

The repository has a verified native ESP-IDF v6.0.2 scaffold and completed SCD41, SCD30, Bosch BME280,
SGP30, and SPS30 vertical slices. It enforces embedded coding/build-profile and outcome-led MCU design
contracts, has a structured host-test tree with pinned host-only doctest diagnostics, normal and
ASan/UBSan host profiles, one staged quick/full validation entry point, and fixed-capacity
provider-registry, lifecycle, driver-input, aggregation, evaluator, and station-model contracts. The
current target composition positively identifies all five physical devices, selects canonical sources
by fixed priority, supplies canonical pressure to SCD41 and SCD30, derives absolute humidity from canonical
BME280 temperature/RH for SGP30, publishes all ten SPS30 outputs, and evaluates
CO2/particulate/TVOC/comfort. This integrated path has been flashed and observed on the reference
hardware. UART output has stable per-owner tags, separate device/canonical/evaluator records, correlated
fixed-width cycle/stage fields, and isolated compile-time tag-set or all-project DEBUG profiles; console
UART and monitor defaults are fixed at 576000, while the ordinary firmware remains INFO-only without
runtime tag-level machinery. Numeric metric diagnostics resolve canonical units from the shared
versioned capability catalog for raw, canonical, and derived values without duplicating units in runtime
`Metric` storage. `docs/ARCHITECTURE.md` maps this implemented flow, its interface hierarchy, and its
static/non-owning ownership boundaries. The target now rebuilds one transactional fixed-capacity
multi-device `StationSnapshot` after each successful evaluator cycle; this composition is host-tested,
target-built, and observed in the ordinary INFO profile on the reference hardware. `DIAG-SYSTEM-01` adds an isolated build-time `system`
diagnostic owner for bounded MCU platform/resource evidence; it remains outside sensor/evaluator
contracts and the ordinary INFO image, and the all-DEBUG profile has been flashed and observed on the
reference hardware. Sensor-path fixed storage is now derived from enabled-driver provider, instance,
endpoint, source, and input metadata, with default/no-sensors target-profile evidence. Sensor failures
retain a fixed-size symbolic status/context/detail contract. Runtime I2C lifecycle failures also preserve
the adapter-native numeric result behind a portable category; SPS30 adds one safe status read when recovery
begins and exact reason/index/raw-bit evidence for rejected complete frames. Checked-in target and host
workflows request native parallel scheduling by default. No new task is active. The host suite contains
fourteen CTest executables.
`REQ-I2C-01` remains blocked until the final populated-bus timing/electrical/recovery contract is
accepted; the working per-endpoint bench profiles are evidence, not that final contract. `Q-SENS-015` is
deferred to its P1 persistence/inventory slice, and display/input selection remains deferred. Do not
extend the hardware result into unverified assembled-device accuracy, recovery guarantees, SCD30
long-duration stability, SPS30 long-duration fan behavior, or long-duration SGP30 stability.

## Execution workflow

Work on one bounded item from `PLAN.md` at a time.

1. Identify the task, applicable SRS requirement IDs, dependencies, and open `Q-*` blockers.
2. Put the item in progress in `STATUS.md` before a substantive implementation change.
3. Define observable acceptance checks before or together with implementation.
4. Implement the smallest coherent vertical slice. Do not mix unrelated cleanup or speculative framework work into it.
5. Run the narrowest relevant checks, then the broader required checks once they exist.
6. Update requirements traceability and affected documentation in the same change.
7. Record the outcome, checks run, remaining risks, and exact next action in `STATUS.md`.

For work delegated to a local model, give it one task packet using the template in `PLAN.md`. The model must return changed files, checks run, unresolved assumptions, and a short handoff. Review its output against the SRS before starting the next packet.

## Implementation guardrails

- Do not silently resolve a `TBD` or an open `Q-*` item.
- Link implementation and tests to stable SRS IDs; do not use section prose alone as the contract.
- Preserve the architecture boundaries in SRS section 4: drivers acquire data, the aggregator selects canonical sources, evaluators add derived results, and the UI consumes contracts.
- Apply SRS `ARCH-017` before named design heuristics: preserve correctness and accepted contracts first,
  choose the clearest cohesive design next, and optimize MCU resource cost with proportional reproducible
  evidence. Do not create or retain a layer merely to demonstrate SOLID, a pattern, or a tool metric.
- Follow `docs/CODING_STANDARD.md`: project-owned production code uses fixed-capacity ownership and no dynamic allocation, owning dynamic STL, recursion, or dynamically created recurring RTOS objects. Keep stack placement and per-step computational cost explicit.
- Apply SRS `ARCH-016` and the coding-standard design rules proportionally: prefer composition; use
  non-owning fixed runtime polymorphism only at accepted replaceable seams; keep interfaces cohesive and
  substitutable; do not expose internals for tests or introduce RTTI, deep concrete hierarchies, or
  speculative abstractions.
- Use ESP-IDF v6.0.2 facilities and component boundaries where practical. The reference hardware is the ESP32-S3-WROOM-1-N16R8 AI-S3 carrier with an ESP32-S3-DevKitC-1-compatible header; unverified GPIO/wiring selections belong in the board profile and `docs/HARDWARE_POC.md`.
- Native `idf.py` v6.0.2 is the sole canonical build frontend. Do not create parallel native/PlatformIO dependency graphs or silently use a different ESP-IDF version.
- Use C++20 for project-owned application/domain code with exceptions and RTTI disabled. Use explicit status/result handling for expected failures.
- Keep hardware-dependent behavior behind interfaces that can be exercised with host-side tests or fakes. Public core contracts must not expose FreeRTOS handles or ESP-IDF peripheral types.
- Manufacturer-supported cross-sensor compensation shall use declared capability-based driver inputs
  supplied from canonical/derived metrics by common orchestration. Drivers may not call each other,
  consume another source's raw metric directly, select their input source, or turn an ordinary runtime
  input into a persistent calibration write.
- Use monotonic time for ordering, freshness, timeout, retry, and hysteresis. Keep optional wall-clock metadata separate.
- Pin runtime dependencies reproducibly. Do not edit or commit generated dependency directories.
- Keep `THIRD_PARTY_NOTICES.md` synchronized with incorporated or pinned third-party material and retain
  its required license/notice text.
- Use established display/UI facilities behind project boundaries; do not introduce a custom widget/event framework. Lopaka output, if used, is reviewed checked-in code and is never a required build tool or owner of product logic.
- Do not add runtime plugins, downloaded executable modules, non-I2C environmental sensor buses, or unbounded local history to PoC iteration 1.
- Code, identifiers, schemas, commit-ready documentation, and logs should be in English. Requirements clarification with the project owner may be in Russian.
- Use `.h` for project headers. Keep public cross-component API under `include/`; keep private driver headers beside their `.cpp` files under `drivers/`.
- Optional drivers/evaluators/services use positive Kconfig flags and must be absent from the target source graph when disabled. Do not add empty placeholder flags.
- Every optional sensor driver owns hidden provider/instance/endpoint/source/input capacity metadata;
  common sensor-path storage is derived from those values rather than an unrelated global maximum.
- Do not commit, push, rewrite history, or discard unrelated working-tree changes unless the user explicitly requests it.

## Required document upkeep

Update these files as part of the change that makes them stale:

| Trigger | Required update |
|---|---|
| User accepts or changes a product decision | `docs/SRS.md`, `docs/DECISIONS.md`, `docs/OPEN_QUESTIONS.md`, and `MEMORY.md` |
| Phase/task starts, finishes, or becomes blocked | `PLAN.md` and `STATUS.md` |
| Build/test command becomes real or changes | `AGENTS.md` and `STATUS.md` |
| Requirement is implemented or verified | traceability section/file, `PLAN.md`, and `STATUS.md` |
| Architecture, data flow, ownership, or public contract changes | SRS/decision log first when normative, then `docs/ARCHITECTURE.md`, implementation, and memory |
| Accepted implementation/tooling decision changes | `docs/ENGINEERING_BASELINE.md`, `docs/DECISIONS.md`, `PLAN.md`, `STATUS.md`, and `MEMORY.md` |

Keep `MEMORY.md` short and durable. Do not paste transcripts, temporary debugging logs, or the full SRS into it. Keep `STATUS.md` disposable and current; replace stale handoff information instead of accumulating a diary.

## Validation commands

The supported macOS bootstrap uses the official Espressif Installation Manager:

```sh
brew tap espressif/eim
brew trust espressif/eim
brew install eim
brew install cmake
eim install -i v6.0.2 -t esp32s3 -n true --do-not-track true --cleanup true
```

The checked-in wrapper activates the default EIM installation when necessary and rejects other ESP-IDF versions:

```sh
./tools/idf.sh --version
./tools/idf.sh set-target esp32s3
./tools/idf.sh build
```

The wrapper selects Ninja unless the caller explicitly supplies another generator. Target compilation,
host CMake compilation, and host CTest execution request native parallel scheduling without a checked-in
machine-specific worker count.

Compile target DEBUG diagnostics for one stable project tag, a comma-separated set of tags, or all
project-owned call sites, in a separate build tree without enabling runtime per-tag machinery, noisy
ESP-IDF subsystem DEBUG, or changing the ordinary INFO profile:

```sh
./tools/idf-debug.sh scd41 build
./tools/idf-debug.sh scd41,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh system -p <serial-port> flash monitor
./tools/idf-debug.sh scd41 -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

Run the hardware-independent host suite through its checked-in normal or sanitized profile:

```sh
./tools/check-host.sh normal
./tools/check-host.sh sanitized
```

Use the quick gate while iterating and the full gate before handoff:

```sh
./tools/check.sh quick
./tools/check.sh full
```

`check.sh quick` composes normal host tests, formatting, embedded policy, shell syntax, and patch-whitespace
checks. `check.sh full` additionally runs the ASan/UBSan host profile, Clang-Tidy, and clean default and
no-sensors target profiles with resource attribution. A static integration-contract check covers every
driver without building the exponential flag matrix. The focused scripts remain directly runnable when
diagnosing a failure. No on-device test or flash command is implied by either gate.
