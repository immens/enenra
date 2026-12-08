# Agent operating contract

This file applies to the entire repository. A more deeply nested `AGENTS.md` may add or override rules
only for its subtree.

## Mission

Build Enenra through small, reviewable, requirement-linked steps using shared repository context.

## Request and context routing

1. Use the supplied instructions or read this file. Read `STATUS.md` and the active `PLAN.md` packet.
   Identify the outcome, affected area, and scope changes.
2. For cold starts, prior decisions, uncertainty, or a memory pointer, search `MEMORY.md` by ID,
   component, or symptom. Open matching sections and follow source links. Apply the same lookup to
   available assistant memory. Verify claims in current project sources or target evidence.
3. Use the narrowest route below. Search by ID or section, then check actual behavior in source or
   runtime. Flag unverified facts, material ambiguity, and conflicts with prior decisions before acting.

| Task | Required context |
|---|---|
| Product behavior or clarification | Relevant `docs/SRS.md` sections/IDs, matching `docs/OPEN_QUESTIONS.md` and `docs/DECISIONS.md` entries |
| Architecture/data flow/public contract | Relevant SRS IDs, `docs/ARCHITECTURE.md` sections, then implementation |
| Web or display design | `PRODUCT.md`, relevant UI/Web route, agreed mockup when applicable |
| Production code or build change | `docs/CODING_STANDARD.md`, `CONTRIBUTING.md`, and affected component files |
| Sensor driver change | Above plus `docs/DRIVER_INTEGRATION.md`, relevant driver/SRS sections, and hardware profile when target behavior matters |
| Web/API/network-security change | Relevant `WEB-*`/`SEC-*`/`NET-*` SRS IDs, `docs/WEB_API.md`, matching architecture/baseline sections, then affected implementation |
| Toolchain/dependency/engineering policy | Relevant `docs/ENGINEERING_BASELINE.md` section and accepted decision |
| Hardware/wiring/selected-target work | `docs/HARDWARE_POC.md` and relevant SRS/open-question entries |
| Planning or task transition | `PLAN.md` phase/queue and packet template |
| Deferred-scope evaluation | `docs/ROADMAP.md` only when explicitly evaluating or promoting deferred work |
| Prior change or regression | Search `docs/WORK_HISTORY.md` by ID, symptom, or date, then linked evidence or archive |

## Authority

When documents disagree, use this order:

1. `docs/SRS.md` — sole normative product requirements for the current iteration.
2. Accepted owner answers already incorporated into the SRS.
3. `docs/DECISIONS.md` — rationale and traceability.
4. `docs/ENGINEERING_BASELINE.md` — accepted implementation constraints, not product behavior.
5. `MEMORY.md` — concise durable working facts.
6. `PLAN.md` and `STATUS.md` — execution state only.
7. `docs/ROADMAP.md`, archives, explanatory notes, and chat history — non-normative.

`docs/OPEN_QUESTIONS.md` is not normative. An unanswered `Q-*` is not permission to choose an answer. If
it can materially change interfaces, hardware, stored data, security, or acceptance, stop and surface it.

## Execution workflow

For a substantive repository change, work on one bounded `PLAN.md` item at a time. Read-only analysis,
status answers, and a truly trivial non-contract edit do not require task-packet/status churn; they still
follow document authority and validation proportional to their impact.

1. Identify the task, SRS IDs, dependencies, and blocking `Q-*` items.
   At task selection, check `docs/audits/README.md` for a due dependency review and follow baseline `DEC-180`.
2. Before substantively implementing reusable platform, protocol, driver, UI-runtime, storage, security, or
   build infrastructure that could reasonably have an established implementation, inspect the exact pinned
   ESP-IDF sources/examples and relevant official Espressif Component Registry entries. Record candidates
   and `use`/`adapt`/`reject` in the task packet. Tiny local transformations and project-only orchestration
   with no plausible registry facility are exempt; search manufacturer/third-party sources when warranted.
3. Put the item in progress in `PLAN.md`/`STATUS.md` before substantive implementation.
4. Define observable acceptance checks.
5. Implement the smallest coherent vertical slice without unrelated cleanup or speculative framework.
6. Run narrow checks while iterating and the required broader gate before handoff.
7. Update traceability and every document made stale by the change.
8. Record outcome, checks, remaining risks, and exact next action in `STATUS.md`.

Treat execution time and returned context as finite resources:

- Use a tool's native parallel scheduler for independent work when deterministic and safe; keep dependent
  stages ordered and use the documented local worker limit on a constrained host.
- Default to compact stage/result/resource summaries. Preserve full output in a temporary log and surface a
  bounded tail on failure; request native verbose output only to diagnose that stage.
- Keep repository-owned host tooling compatible with both macOS/BSD and Linux/GNU userlands using Bash
  3.2-compatible syntax. Prefer Python's standard library where common CLI tools have incompatible flags;
  literal `mktemp` templates must honor `TMPDIR` and end in `XXXXXX`.
- Before a broad `rg`, `sed`, build, package-manager, or monitor call, obtain counts/paths/headings/top-N or
  otherwise bound its returned output. Expand only the exact files, IDs, sections, or time window needed.
- Do not forward successful compiler/test progress as evidence; record the command, result, compact metrics,
  and relevant warnings instead.
- Run `./tools/check-context.sh audit` at the `DEC-132` phase/task-count/authority/budget/incident/release
  triggers. Treat long lines and exact duplicates as review candidates; only a context-aware review may
  decide semantic conflict, document ownership, routing value, or archive/split changes.

For local-model delegation, supply exactly one task packet using the `PLAN.md` template. Require changed
files, checks/results, unresolved assumptions, risks, and a short handoff; review it against the SRS.

## Engineering guardrails

- Link implementation/tests to stable SRS IDs. Do not silently resolve a TBD or open question.
- Preserve the SRS architecture: drivers acquire/validate; the aggregator selects canonical sources;
  evaluators derive results; presentation consumes complete contracts.
- Apply SRS `ARCH-017`: correctness and accepted behavior first, cohesive clarity second, proportionate
  measured MCU efficiency third. Do not add a layer merely to demonstrate SOLID or a pattern.
- Estimate a proposed MCU cost before building measurement variants: bound operations and cadence, static
  storage, stack/ownership, and dependency closure first. Measure on target only when the estimate is near
  a budget, uncertain/nonlinear, behaviorally relevant, or required for final acceptance.
- Follow `docs/CODING_STANDARD.md`. Project production code uses fixed-capacity ownership and no project-
  owned dynamic allocation, owning dynamic STL, recursion, or dynamically created recurring RTOS objects.
- Use composition by default and fixed non-owning runtime polymorphism only at accepted replaceable seams.
  Do not introduce RTTI, deep concrete hierarchies, service locators, or test-only exposure of internals.
- Native ESP-IDF through `./tools/idf.sh` is the sole target build frontend. The firmware manifest
  selects the exact SDK and its toolchain. Project application/
  domain code is C++20 with exceptions and RTTI disabled.
- Public core contracts remain host-testable and do not expose FreeRTOS handles, ESP-IDF peripheral types,
  or third-party sensor/display types.
- Cross-sensor compensation uses declared capability-based driver inputs supplied from canonical/derived
  metrics. Drivers do not call each other, consume another raw source, select provenance, or make an
  ordinary runtime input persistent.
- Use monotonic time for ordering, freshness, timeout, retry, and hysteresis. Wall time is optional metadata.
- Optional drivers/evaluators/services use positive Kconfig flags and disappear from the source graph when
  disabled. Sensor-path fixed storage derives from driver-owned profile metadata.
- Use `.h` for project headers. Public cross-component APIs live under `include/`; private driver headers
  stay beside their `.cpp` files under `firmware/drivers/`. Firmware composition, target adapters, and
  diagnostics live under `firmware/main/{station,platform,diagnostics}` respectively.
- Pin dependencies reproducibly; do not edit or commit generated dependency directories. Keep
  `THIRD_PARTY_NOTICES.md` synchronized with incorporated material.
- The official-component check in the execution workflow is a mandatory pre-implementation gate, not a
  post-hoc review. Apply the complete assessment in `docs/ENGINEERING_BASELINE.md` when reusable
  infrastructure or an established protocol is involved. Official provenance does not override
  bounded-memory, error, streaming, testability, dependency, license, or exclusion fit. Project-owned
  code requires a concrete recorded mismatch, not an unsearched assumption.
- Use established UI facilities behind project boundaries; do not create a custom widget/event framework.
- For Web changes, follow [shared observation and HTTP ownership](docs/CODING_STANDARD.md#web-observation-and-http-ownership) before adding polls, command observers, or routes.
  Do not add runtime plugins, downloaded executable modules, non-I2C environmental buses, or unbounded
  local history to the current iteration.
- Code, identifiers, schemas, logs, and commit-ready documentation are English. Owner clarification may be Russian.
- Do not commit, push, rewrite history, or discard unrelated work unless explicitly requested.

## File and repository safety

Preserve user changes in a dirty tree. Use `apply_patch` for deliberate edits, `rg`/`rg --files` for
search, and non-destructive Git commands. Do not reset, checkout away, or broadly delete work. Generated
build output remains untracked/ignored.

## Document upkeep

Follow the [recording rules](docs/README.md#recording-rules) for repository and assistant context.

| Trigger | Update |
|---|---|
| Accepted product decision | SRS, decisions, questions, then memory if the fact is durable |
| Task starts/completes/blocks | `PLAN.md`, `STATUS.md` |
| Work milestone or scope change | `docs/WORK_HISTORY.md` |
| Requirement implemented/verified | Traceability, plan, status |
| Architecture/public contract changes | Normative decision/SRS first when needed, then architecture, code, memory |
| Tooling/build command changes | Baseline/decision when applicable, contributor docs, status |
| Driver integration changes | Driver integration guide, affected SRS/architecture, tests, status |

Keep `STATUS.md` current and disposable, not a diary. Keep `MEMORY.md` short and non-duplicative. Move
long completed-task narratives and older evidence to `docs/archive/`; archives never define current state.

## Validation

Canonical target commands:

```sh
./tools/idf.sh --version
./tools/idf.sh set-target esp32s3
./tools/idf.sh build
```

On macOS under the filesystem/process sandbox, a fresh ESP-IDF Component Manager configure calls
`psutil` process discovery and macOS `sysctl()`, which the sandbox denies. Run fresh target configure/build
gates with the narrow host approval for the exact checked-in command instead of first retrying them inside
the sandbox. This is an execution-environment permission boundary, not a project dependency failure; do
not patch the installed ESP-IDF Python environment or disable Component Manager to bypass it.

Focused target DEBUG is build-time selected without runtime tag machinery:

```sh
./tools/idf-debug.sh scd4x build
./tools/idf-debug.sh scd4x,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

Host and repository gates:

```sh
./tools/check-host.sh normal
./tools/check-host.sh sanitized
./tools/check.sh quick
./tools/check.sh full
```

`check.sh quick` covers normal host tests, formatting, embedded/context policy, shell syntax, and patch whitespace.
`check.sh full` adds sanitizers, Clang-Tidy, an incremental default target build, and cached or fresh
default/no-sensors exclusion evidence selected by a profile-sensitive fingerprint. Use
`./tools/check-build-profiles.sh measure` to force clean paired builds and exact resource attribution at
release/sign-off or after an estimate identifies a material uncertainty. Neither gate implies flashing
hardware.

The aggregate gates are concise by default under `DEC-131`. On failure, inspect the bounded tail and preserved
complete temporary log; use `./tools/check.sh <mode> --verbose` or the named focused check only when its native
output is needed.
