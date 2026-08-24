# Contributing

Changes should be small, requirement-linked, reproducible, and suitable for review by both human
contributors and local coding models.

## Distribution status and third-party material

Submit original contributions under the same [GNU GPL version 3 only](LICENSE) terms as
[Enenra](README.md#license). Only contribute material you have the right to submit.
Use `SPDX-License-Identifier: GPL-3.0-only` for project license headers. Preserve existing
copyright notices, third-party terms and the [safety and use disclaimer](DISCLAIMER.md).

Before incorporating third-party code, verify that its terms are compatible with the intended use, pin
its exact source/version, retain every required license and notice, and update
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) in the same change. List research sources as
third-party material only if you copy or distribute their content.

## Before changing code

Read `AGENTS.md` (unless the execution environment already supplied it), `STATUS.md`, and only the active
packet in `PLAN.md`. Then follow the task-specific route in `AGENTS.md`: production changes normally need
`docs/CODING_STANDARD.md` plus the relevant SRS, architecture, hardware, or driver sections; they do not
require loading every project document. Use `MEMORY.md` only for a cold start or when the current task is
ambiguous. Resolve or surface any applicable open `Q-*` item instead of inventing product behavior.

### Assess existing components before implementing infrastructure

For ESP32 platform, protocol, driver, UI-runtime, storage, security, and build-infrastructure work, the
minimum mandatory first check is the relevant official Espressif Component Registry entries plus the
exact pinned ESP-IDF source and examples. Record the result in the active task packet before writing
production code. An empty or post-hoc assessment means the task is not ready for implementation.

Before writing reusable infrastructure or a protocol that is likely to have an established implementation,
complete the existing-component assessment defined in `docs/ENGINEERING_BASELINE.md`. Check the pinned
standard-library/ESP-IDF graph first, then official Espressif or manufacturer repositories/components,
then mature maintained third-party alternatives. Do this before substantive implementation, not as a
post-hoc justification for code that already exists.

The active task packet must name the strongest relevant candidates and exact reviewed versions/sources,
then record `use`, `adapt`, or `reject` with the material reason. Check behavior and edge cases, allocation
and blocking, error propagation, streaming/ownership, target dependency cost, testability, maintenance,
security, license, pinning, and optional-build exclusion. Official provenance does not waive this fitness
review, and the existence of a component does not require adopting it. If project-owned code is selected,
state the concrete gap it fills and test that behavior. Tiny local transformations and trivial adapters do
not require a ceremonial search.

## Source changes

- Follow the architecture boundaries and resource rules in `docs/SRS.md` and
  `docs/CODING_STANDARD.md`.
- Optimize for correctness, clear/cohesive design, and measured MCU efficiency, in that order. SOLID,
  patterns, analyzer counts, and size numbers are evidence and review tools, not goals by themselves. Do
  not add an abstraction or accept a resource cost merely to satisfy a stylistic rule; do not trade away
  behavior or testability for a cosmetic size win.
- Apply MCU-appropriate SOLID at real subsystem seams: prefer composition and value types, depend on
  narrow project-owned interfaces for replaceable/hardware behavior, preserve contract semantics in
  fakes, and keep concrete polymorphic implementations `final`. Do not add RTTI, heap-owned polymorphism,
  deep implementation hierarchies, or abstractions with no current variation point.
- Keep firmware-owned code and build inputs below `firmware/`: reusable mandatory code in
  `firmware/components/`, optional sensor components in `firmware/drivers/`, product composition in
  `firmware/main/station/`, and private ESP-IDF adapters in `firmware/main/platform/`.
- Use `.h` for headers and `.cpp` for implementations. Keep private driver headers beside their sources;
  expose only genuine cross-component contracts through `include/`.
- Use fixed-capacity storage and explicit status handling. Production code may not introduce dynamic
  allocation or an unbounded task, queue, loop, retry, registry, or history.
- Add a positive Kconfig option with an implemented optional feature and prove that disabling it removes
  its code from the target graph.
- Use concise sensor-family component names under `firmware/drivers/`. Use the `enenra` project prefix for global C++
  namespaces, public include paths, mandatory core names, and Kconfig symbols, but do not repeat it in
  sensor-component names or log tags.
- Evaluate optional-feature size through `./tools/check-build-profiles.sh`; do not call the complete
  enabled-versus-disabled image delta the size of one driver.
- Before creating target variants for a resource hypothesis, estimate its order of magnitude from static
  bytes, dependency closure, operations per update, update cadence, and ownership/stack changes. Measure
  only when that bound could affect a budget or design choice, is uncertain/nonlinear, changes physical
  behavior, or is required for final acceptance.
- Add or update host tests, requirement traceability, decisions, and handoff documents in the same change.

Put domain tests in `firmware/tests/host/core/` and optional driver tests in
`firmware/tests/host/drivers/<family>/`. Share helpers only when another test uses them.
List each test executable in the subsystem's CMake file. Production sources are discovered automatically.

Write host tests as named doctest `TEST_CASE` entries. Prefer separate `CHECK`/`CHECK_EQ` observations over
one compound boolean so failures identify the source line and compared values. Keep the framework
host-only and use the pinned offline copy documented in `firmware/tests/host/third_party/doctest/README.md`; do not
add a package-manager fetch, a second test main, or framework types to production contracts.

`SRC_DIRS` and host `CONFIGURE_DEPENDS` source discovery intentionally avoid per-file production lists.
After adding a source file, run `./tools/idf.sh reconfigure` when an existing build tree does not notice it.

## Required checks

Use the quick gate during normal iteration:

```sh
./tools/check.sh quick
```

Run the complete maintained handoff gate before declaring a task complete:

```sh
./tools/check.sh full
```

The full gate includes the normal and ASan/UBSan host profiles, formatting, embedded/context-policy checks,
Clang-Tidy, shell syntax, patch whitespace, byte-identical generated Web assets, the static sensor-driver
integration contract, and the target profile contract. Profile-sensitive Kconfig/CMake/composition/toolchain inputs are fingerprinted. When
unchanged, the gate incrementally builds the default profile and reuses previously validated no-sensors
exclusion evidence; when changed, it rebuilds both profiles and refreshes exact size attribution. Run
`./tools/check-build-profiles.sh measure` to force clean paired builds for release/sign-off or a
size-sensitive acceptance decision. Run a focused `tools/check-*.sh` script directly when diagnosing its
output; do not replace the complete handoff gate with an undocumented subset.

The all-optional profile compile-checks the protected project-NVS path but does not authorize or perform
eFuse provisioning. Never add an automated key-generation/eFuse-write call to build, boot, test, flash,
factory-reset, or recovery flow. Any real key provisioning requires the separately accepted owner-run
`Q-SEC-003` procedure and explicit hardware authorization.

HMAC selection does not gate ordinary connected development. A local development build may enable the
complete Network/History/Web graph and persist credentials in explicitly reported plaintext project NVS;
it must not be described as providing at-rest protection or as a maintained release. Verification profiles
such as `all-optional` and `no-sensors` are build evidence, not product variants.

Run `./tools/check-optional-target.sh` after changing optional production code, its Kconfig/CMake or
dependency boundary, and before release/sign-off. It is not required after documentation, host-only, or
unrelated mandatory-code changes. The default mode reconfigures and incrementally GCC-builds one
all-optional ESP32-S3 profile; use its `clean` mode only for release/sign-off or stale-profile diagnosis.

After changing `firmware/web/` sources, dependencies, or build configuration, run the focused check while
iterating. It installs exactly from the lock file, type-checks, performs two independent production
bundles, and requires byte-identical distribution and embedded output:

```sh
./tools/check-web-assets.sh
```

Node.js must satisfy the exact engine range in `firmware/web/package.json`. Do not edit or commit
`node_modules`, `dist`, `build-web-assets`, or generated C++ arrays.

Clang-Tidy and this focused GCC check share `firmware/profiles/all-optional.sdkconfig.defaults` so every
implemented optional source receives its real target flags, include paths, and dependencies. Keep new
optional components enabled there; it is a compile/analysis input, not another supported product profile.

The checked-in ESP-IDF wrapper selects Ninja unless an explicit generator is supplied. Host CMake build
and CTest steps also request native parallel scheduling. Do not hard-code a repository-wide job count;
use the build tool's documented local override when a constrained machine needs one.

For target-only diagnosis, compile one stable driver/subsystem tag, a comma-separated set of tags, or
all project-owned call sites at DEBUG without enabling runtime tag-level machinery or ESP-IDF subsystem
DEBUG:

```sh
./tools/idf-debug.sh scd4x build
./tools/idf-debug.sh scd4x,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

This isolated profile is diagnostic evidence, not a replacement for `./tools/check.sh full`. Keep raw or
high-rate records at DEBUG so they remain absent from the ordinary INFO firmware; do not golden-test log
prose when the underlying typed event/state contract is testable instead.

Use the root `.editorconfig` in VS Code, CLion, or another EditorConfig-aware editor. It owns common
UTF-8/LF, final-newline, trailing-whitespace, 160-column editor, and indentation defaults; `.clang-format`
remains authoritative for C/C++ and keeps its stricter 100-column limit. Do not commit IDE metadata,
generated build trees, logs, caches, temporary files, or local secrets covered by `.gitignore`.

Hardware-dependent work additionally records the exact board/profile, firmware build, observed identity,
test duration, and acceptance boundary in `STATUS.md`. Do not commit, push, rewrite history, or discard
unrelated changes unless the project owner explicitly asks.
