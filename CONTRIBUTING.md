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

### Keep dependencies maintained

When selecting the next task, check the [dependency review checkpoint](docs/audits/README.md). Follow the
[scheduled maintenance policy](docs/ENGINEERING_BASELINE.md#scheduled-dependency-maintenance-dec-180): review
every 30 days during active work and on earlier security/exposure/release triggers; update in small validated
batches. Record reviewed scope and deferrals. Normal builds neither search for updates nor change pins.
After an idle period, the owner only needs to resume work; the contributor performs the due review before
selecting another ordinary feature slice.

## Source changes

Do not copy owner-specific deployment or host-environment values into documentation, fixtures, status, or
handoffs. Replace real SSIDs, credentials, IP/MAC identities, serial-port paths, host paths, and live
configuration with typed placeholders or secret-free outcome summaries. Product constants and explicitly
synthetic test vectors are not owner-environment disclosures.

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
- Keep firmware-owned code and build inputs below `firmware/`: domain contracts in `firmware/core/`, narrow
  shared infrastructure in `firmware/shared/`, mandatory services in `firmware/services/`, projections in
  `firmware/presentation/`, optional sensor components and driver-only helpers in `firmware/drivers/`, product
  composition in `firmware/main/station/`, and private ESP-IDF adapters in `firmware/main/platform/`.
- Use `.h` for headers and `.cpp` for implementations. Keep private driver headers beside their sources;
  expose only genuine cross-component contracts through `include/`.
- Use fixed-capacity storage and explicit status handling. Production code may not introduce dynamic
  allocation or an unbounded task, queue, loop, retry, registry, or history.
- Add a positive Kconfig option only for a sensor-driver family or the temporary OLED adapter and prove
  that disabling it removes its code from the target graph. Do not add functional inclusion flags for
  mandatory product services.
- Use concise sensor-family component names under `firmware/drivers/`. Use the `enenra` project prefix for global C++
  namespaces, public include paths, mandatory core names, and Kconfig symbols, but do not repeat it in
  sensor-component names or log tags.
- Evaluate driver/OLED feature size through `./tools/check-build-profiles.sh`; do not call the complete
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

Civil-time rule updates are deliberate dependency changes, not ordinary build steps. Update the pinned
IANA release URLs/hashes in `tools/update-time-zones.py`, run that script to replace the reviewed CSV, and
review the version, row/rule shape, retained upstream notice, generated host tests, and target-size impact.
Normal CMake builds use only the checked-in CSV and `tools/generate-time-zone-table.py` without network I/O.

## Required checks

ESP-IDF retains values in existing local `sdkconfig` files. When moving a configured build to the
current network defaults, set `CONFIG_LWIP_MAX_SOCKETS=12`, `CONFIG_MQTT_USE_CUSTOM_CONFIG=y`
and `CONFIG_MQTT_EVENT_QUEUE_SIZE=2` in the local configuration before building. Fresh configurations
inherit these values. The checks reject insufficient capacity.

The HTTP transport host regression binds an ephemeral loopback port to exercise the SDK-style dual-stack
address contract. A sandbox that denies local socket binding needs a narrowly approved host-test invocation;
do not replace the port with a fixed value or silently skip the assertion. No external service is required.

For screen palette changes, edit `firmware/presentation/design_tokens/tokens.json`; see its
[consumer/generation guide](firmware/presentation/design_tokens/README.md). Normal Web/target builds
regenerate the CSS/theme/header automatically. For a standalone display-side export, run
`python3 tools/generate-design-tokens.py --output build-design-tokens`. Do not check generated outputs in.

For shared icons, edit `firmware/presentation/icons/catalog.json` and the selected SVG sources following
the [icon guide](firmware/presentation/icons/README.md). Web, target and simulator builds generate their
resources automatically. `check-web-assets.sh` verifies reproducible Web and LVGL output together.

The display workbench builds the same `DisplayUi` source as the target at the exact portrait 320 by 480 resolution.
It requires CMake, `pkg-config`, and SDL2 (`brew install sdl2 pkgconf` on macOS or
`sudo apt install libsdl2-dev pkg-config` on Debian/Ubuntu):

```sh
./tools/display-simulator.sh build
./tools/display-simulator.sh run
./tools/display-simulator.sh capture
./tools/display-simulator.sh clean
```

The shared production display UI can use synthetic diagnostic data for navigation/layout checks:

```sh
./tools/display-simulator.sh run --prototype
./tools/display-simulator.sh capture --prototype --page network
```

See the [prototype guide](firmware/ui_simulator/README.md) for pages, example failure states and limits.

`capture` writes an inspection BMP below the ignored simulator build directory. Use the simulator
to test layout and input. Verify color, clipping, touch mapping,
flush behavior, resource placement and readability on the physical panel.

Use the quick gate during normal iteration:

```sh
./tools/check.sh quick
```

Repository tooling follows `DEC-131`: independent work uses the pinned tool's native parallel scheduler
when deterministic and safe, while dependency-bearing stages remain ordered. Successful automation returns
a bounded result/resource summary; verbose compiler/test/search/package progress is opt-in diagnostic data.
Failures preserve their status and, where practical, a complete temporary log plus a bounded visible tail.
Constrained hosts use documented local worker overrides rather than a repository-wide job count.
Repository-owned host tools support both macOS/BSD and Linux/GNU userlands and retain compatibility with
the macOS system Bash 3.2 language level. Where common command-line utilities expose incompatible flags,
use Python 3 standard-library facilities or one explicitly tested compatibility adapter rather than an
OS-specific command. `mktemp` templates must honor `TMPDIR` and end in `XXXXXX`; the quick gate checks these
and other known portability hazards. A release still needs the complete gate exercised on both host families.

Run the complete maintained handoff gate before declaring production-code, build/dependency, toolchain, or
release/sign-off work complete:

```sh
./tools/check.sh full
```

`full` is the ordinary incremental handoff gate. For release/sign-off, a suspected stale build tree, or an explicit
fresh-path audit, use the same entry point with cleanup:

```sh
./tools/check.sh full --clean
```

For documentation/plan/status-only changes, `quick` is sufficient unless the changed contract or task packet
requires generated, target, dependency, or resource evidence. A focused check may accelerate iteration but
does not replace the applicable final gate.

Both commands print one line per successful stage. On failure, they print the last 120 lines
and the path to the complete temporary log. To stream the full output, run

```sh
./tools/check.sh full --verbose
```

Measure gate cost without streaming child output:

```sh
./tools/check.sh quick --metrics
./tools/check.sh full --metrics
```

Metrics add elapsed time per stage and report how many child-output bytes the concise boundary captured
instead of forwarding. They are workflow evidence, not a performance benchmark; compare similar hosts and
profiles only.

The full gate includes the normal and ASan/UBSan host profiles, formatting, embedded/context-policy checks,
dependency-free Python tool regressions, Clang-Tidy, shell syntax, patch whitespace, byte-identical generated Web
assets, the incremental ordinary target, and the static sensor-driver integration contract. Protected-storage and
inverse no-sensors/OLED targets rebuild only when their profile-sensitive fingerprint changes; otherwise validated
evidence is reused. `full --clean` runs `./tools/clean.sh` first and forces the complete fresh path.
Run
`./tools/check-build-profiles.sh measure` to force clean paired builds for release/sign-off or a
size-sensitive acceptance decision. Run a focused `tools/check-*.sh` script directly when diagnosing its
output; do not replace the complete handoff gate with an undocumented subset.

Direct host and ESP-IDF batch commands follow the same concise-output contract:

```sh
./tools/check-host.sh normal
./tools/idf.sh build
```

Successful calls print one bounded summary; failures print a 120-line tail and preserve the complete log
at the reported temporary path. Add `--verbose` to either wrapper to stream native output. `idf.sh`
automatically streams interactive `monitor`, `menuconfig`, debugger, help, and version commands. Ordinary
host/target checks and `check.sh full` are incremental; `check.sh full --clean` is the one-command clean-build contract.

The protected-storage profile compile-checks the protected project-NVS path but does not authorize or perform
eFuse provisioning. Never add an automated key-generation/eFuse-write call to build, boot, test, flash,
factory-reset, or recovery flow. Any real key provisioning requires the separately accepted owner-run
`Q-SEC-003` procedure and explicit hardware authorization.

HMAC selection does not gate ordinary connected development. The mandatory Network/History/Web graph may
persist credentials in explicitly reported plaintext project NVS in a local development image; that image
must not be described as providing at-rest protection or as a maintained release. `protected-storage` and
`no-sensors` are verification profiles, not product variants.

Run `./tools/check-protected-target.sh` after changing protected project-NVS code, its Kconfig/CMake or dependency
boundary, and before release/sign-off. Its default `auto` mode reuses validated evidence when the protected-profile
fingerprint is unchanged and otherwise rebuilds incrementally. Use `incremental` to force that profile alone or
`clean` only for release/sign-off or stale-profile diagnosis. It is not required after documentation, host-only, or
unrelated code changes.

Use `./tools/clean.sh` when build outputs alone must be discarded. It delegates recognized ESP-IDF trees
to `idf.py fullclean`, invokes generated host CMake clean targets, and removes reproducible Web output.
ESP-IDF `fullclean` also removes managed-component material so the next target configure verifies locked
dependency restoration. The command does not remove source, SDK configuration, lock files, npm packages,
or unrecognized directories. If a configure was interrupted before creating `CMakeCache.txt`, cleanup may
remove only an explicitly enumerated repository build root; wildcard diagnostic paths still fail closed.

After changing `firmware/web/` sources, dependencies, or build configuration, run the focused check while
iterating. It installs exactly from the lock file, type-checks, performs two independent production
bundles, and requires byte-identical distribution and embedded output:

```sh
./tools/check-web-assets.sh
```

Node.js must satisfy the exact engine range in `firmware/web/package.json`. Do not edit or commit
`node_modules`, `dist`, `build-web-assets`, or generated C++ arrays.

Clang-Tidy and this focused GCC check share
`firmware/profiles/protected-storage.sdkconfig.defaults` so the HMAC path receives its real target flags,
include paths, and dependencies. It is a compile/analysis input, not another supported product profile.

The checked-in ESP-IDF wrapper selects Ninja unless an explicit generator is supplied. Host CMake build
and CTest steps also request native parallel scheduling. Do not hard-code a repository-wide job count;
use the build tool's documented local override when a constrained machine needs one. Clang-Tidy uses the
pinned `run-clang-tidy -j 0` runner, where zero selects all logical CPUs; a constrained machine may set
`ENENRA_CLANG_TIDY_JOBS` to a positive limit.

The focused static-analysis command is concise by default and follows the same bounded-tail/preserved-log
failure contract as the aggregate gate. Use `./tools/check-static.sh --verbose` only when the native
per-translation-unit runner output is useful.

## Reporting a hardware or firmware issue

Open one GitHub issue per independently reproducible problem. State the observed and expected behavior,
the shortest reproduction sequence, relevant board/sensor/module revisions and power/wiring conditions,
whether the failure survives reset or power removal, and the approximate first-observed time. Do not
combine an electrical experiment, a firmware regression, and a UI preference into one report merely
because they were noticed during the same session.

For an immediate or current-state failure, capture one complete bounded diagnostic bundle:

```sh
./tools/capture-soak-evidence.py capture \
  --base-url http://<device-address> \
  --output .evidence/enenra-issue.json
```

For an intermittent failure, leave the target image, wiring, and power arrangement unchanged and run the
monitor separately from the serial console:

```sh
./tools/capture-soak-evidence.py monitor \
  --base-url http://<device-address> \
  --output .evidence/enenra-issue.jsonl \
  --duration 24h \
  --interval 1m
```

The checked-in ignore rules protect the recommended `.evidence/` location and root-level `enenra-*.json[l]`
files from accidental staging. The standalone script does not require Git or restrict the caller-selected output
location. The monitor uses host monotonic scheduling. It writes one compact sample per interval and complete
station/platform/driver-input/significant-event checkpoints only at the start, end, and sensor error or
lifecycle changes. It never stores the target URL. Each JSON line is independently complete, so an
interrupted file remains usable through its last complete line; mention the interruption in the issue.
After at least one successful sample, one timeout, truncated response body, or peer disconnect is recorded as a
bounded `sample_failed` line and monitoring continues at the next interval; startup still fails if no complete
baseline can be obtained. A transport failure therefore remains visible without discarding later recovery evidence.
The command prints only start, change/failure, and final summaries instead of every successful poll.
When recurring-task diagnostics are present, compact samples retain the Weather worker's stack reserve and
core/priority placement; captures from older images remain readable and report that evidence as unavailable.
The interval is also the incident-resolution bound: a counter delta still reveals multiple errors between
samples, but the station contract retains only their latest detailed cause. Select a shorter interval when
the exact clustering matters; do not increase polling merely to collect more data.

Attach the resulting `.json` or `.jsonl` file and paste the command's final compact summary. Before making
a public report, still inspect attachments for deployment-specific context. Never attach configuration
exports, NVS/flash dumps, browser password drafts, credentials, private network names/addresses, or an
unbounded raw serial log. If a serial excerpt materially establishes ordering, include only the bounded
interval around the failure and retain exact symbolic status/context/I/O-operation fields. The evidence
bundle intentionally includes firmware build identity and sensor instance identities needed to compare
runs; point this out if the report's privacy context makes those identities sensitive.

## Context health and recurring audit

`./tools/check-context.sh`, included in the quick gate, enforces cheap objective invariants: live-context
word budgets, valid local links in active Markdown, no completed task in the live queue, at most one active
task, and no fast-changing implementation snapshot in `MEMORY.md`. Run its bounded read-only audit report
without loading archive/generated trees:

```sh
./tools/check-context.sh audit
```

The report lists word and byte counts, the size of the default reading list, the ten largest
documents, lines over 300 columns and repeated paragraphs after whitespace normalization.
Review long rows and duplicates by hand. Tables and safety warnings may need them.

A human owner or context-aware agent must still review semantic ownership and contradictions, whether task
routing opens the minimum useful pack, whether long tables remain the right representation, and whether
content should remain live, be split, or move to the archive. Perform that review:

- at each phase boundary;
- after five to ten completed substantive tasks since the previous review;
- whenever an authority/routing document is added or removed;
- when the task-closed live set reaches 85% of a checked context budget;
- after repeated need to load documents outside the routed pack, context compaction, or oversized tool output;
- before a release/sign-off audit.

Record a material review and its baseline/results under `docs/archive/`; never raise a budget or delete/
split content merely to make a metric pass. Exact token counts are model-dependent, so repository gates use
reproducible word and UTF-8 byte counts instead.

For target-only diagnosis, compile one stable driver/subsystem tag, a comma-separated set of tags, or
all project-owned call sites through DEBUG. The isolated diagnostic image enables per-tag control only to
raise that build-selected project set; unselected project owners and ESP-IDF subsystems remain WARN:

```sh
./tools/idf-debug.sh scd4x build
./tools/idf-debug.sh scd4x,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

This isolated profile is diagnostic evidence, not a replacement for `./tools/check.sh full`. Keep raw or
high-rate records at DEBUG so they remain absent from the ordinary WARN firmware; do not golden-test log
prose when the underlying typed event/state contract is testable instead.

Common ESP-IDF defaults and the ordinary/debug logging choices are separate checked-in fragments. Use
`./tools/idf.sh` for the ordinary WARN profile and `./tools/idf-debug.sh` for the diagnostic overlay; do
not pass both logging fragments manually or edit generated `sdkconfig`. The full clean gate removes that
generated file before reconstruction. Clang-Tidy deliberately analyzes protected storage plus `all`
project diagnostics so code excluded from ordinary firmware is still checked.

Use the root `.editorconfig` in VS Code, CLion, or another EditorConfig-aware editor. It owns common
UTF-8/LF, final-newline, trailing-whitespace, 160-column editor, and indentation defaults; `.clang-format`
remains authoritative for C/C++ and keeps its stricter 100-column limit. Do not commit IDE metadata,
generated build trees, logs, caches, temporary files, or local secrets covered by `.gitignore`.

Hardware-dependent work additionally records the exact board/profile, firmware build, observed identity,
test duration, and acceptance boundary in `STATUS.md`. Do not commit, push, rewrite history, or discard
unrelated changes unless the project owner explicitly asks.
