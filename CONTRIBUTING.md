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

Follow [request and context routing](AGENTS.md#request-and-context-routing) to locate the active work,
durable memory, and applicable requirements. Use the [recording rules](docs/README.md#recording-rules)
when recording a decision, verification result, or handoff.

### Assess existing components before implementing infrastructure

Complete the [existing-component assessment](docs/ENGINEERING_BASELINE.md#dependencies-and-reproducibility)
before implementing reusable platform, protocol, driver, UI-runtime, storage, security or build infrastructure.
Check the pinned ESP-IDF sources/examples and relevant official Component Registry entries first, then
manufacturer and mature third-party alternatives where relevant.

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

For browser observers and target HTTP routes, follow the
[observation and ownership checklist](docs/CODING_STANDARD.md#web-observation-and-http-ownership).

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
- Add a positive Kconfig option only for a sensor-driver family and prove
  that disabling it removes its code from the target graph. Do not add functional inclusion flags for
  mandatory product services.
- Use concise sensor-family component names under `firmware/drivers/`. Use the `enenra` project prefix for global C++
  namespaces, public include paths, mandatory core names, and Kconfig symbols, but do not repeat it in
  sensor-component names or log tags.
- Evaluate driver feature size through `./tools/check-build-profiles.sh`; do not call the complete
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

Install ripgrep (`rg`) with multiline and PCRE2 support on the check host.
The quick and full gates check whitespace in both unstaged and staged changes.

Choose checks by what could break (`DEC-220`). A focused pass is enough for a local change. Reuse
results for unchanged inputs. After a failure, retry the failing case, then any checks affected by
the fix. Skip a separate `quick` when running `full`.

| Change | Ordinary verification |
|---|---|
| Documentation only | `git diff --check` and `./tools/check-context.sh` for live links and budgets |
| Local C++ behavior | Affected host tests and a target build for target-specific code. Use `./tools/check.sh quick` for broader host coverage. |
| Web | Type-check and exercise the changed flow. Add viewports for layout changes and captive checks for affected setup flows. Use the double build when generation or dependencies change. |
| Panel or hardware | Exercise the affected scenario. Check physical behavior on the device when simulation cannot establish it. |
| Tooling | Run the changed command and relevant tool tests. Check portability for scripts and `bash -n` for changed shell files. |
| Authorized bench deployment | Build the ordinary app once, verify the written image and check the affected behavior. Preserve settings. |
| Shared build graph, SDK, dependency batch or broad changes across subsystems | Run `./tools/check.sh full` once on the combined change. Include relevant security, storage and recovery tests when these contracts change. |
| Release sign-off | Run `./tools/check.sh full --clean` under `TEST-008`. It includes fresh profile measurements. |

Use the simulator suite, extra profiles and diagnostic builds when the change affects those paths
or requires their evidence. Record any unverified hardware or contract behavior.

ESP-IDF retains values in existing local `sdkconfig` files. If a stale configuration fails a capacity
check, save local overrides and regenerate it using the checked-in defaults through the cleanup flow below.

A fresh ESP-IDF Component Manager configure on macOS can fail under the sandbox when `psutil`
calls process-discovery `sysctl()`. Use narrow host approval for the checked-in configure/build command.
Keep Component Manager enabled and the installed SDK environment intact.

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

The simulator opens Status with synthetic data. Use `capture --page network` to inspect Network
or `run --smoke` to check navigation and recovery.

See the [simulator guide](firmware/ui_simulator/README.md) for pages, example failure states and limits.

`capture` writes an inspection BMP below the ignored simulator build directory. Use the simulator
to test layout and input. Verify color, clipping, touch mapping,
flush behavior, resource placement and readability on the physical panel.

Repository tooling follows `DEC-131`: independent work uses the pinned tool's native parallel scheduler
when deterministic and safe, while dependency-bearing stages remain ordered. Successful automation returns
a bounded result/resource summary; verbose compiler/test/search/package progress is opt-in diagnostic data.
Failures preserve their status and, where practical, a complete temporary log plus a bounded visible tail.
Constrained hosts use documented local worker overrides rather than a repository-wide job count.
Repository-owned host tools support both macOS/BSD and Linux/GNU userlands and retain compatibility with
the macOS system Bash 3.2 language level. Where common command-line utilities expose incompatible flags,
use Python 3 standard-library facilities or one explicitly tested compatibility adapter rather than an
OS-specific command. `mktemp` templates must honor `TMPDIR` and end in `XXXXXX`; the full gate checks these
and other known portability hazards. A release still needs the complete gate exercised on both host families.

The default `quick` runs normal host tests, formatting, embedded and context policy, and patch
whitespace. `full` adds tool portability, Python regressions, shell syntax, sanitizers, Clang-Tidy,
reproducible Web assets, the ordinary target and profile checks.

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

Metrics report elapsed time per stage and overall. Compare similar hosts and profiles.

Profile checks reuse matching configurations and run incremental builds to refresh evidence.
On refresh, the driver check can use the ordinary image
when its resolved configuration and compiler inputs match the reference. Local overrides that
change those inputs select an isolated build. Use `./tools/check-build-profiles.sh measure` for
a fresh isolated size comparison.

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

For protected-storage changes, use `./tools/check-protected-target.sh incremental` if the change
falls outside the profile fingerprint. Reuse an up-to-date build from the full command. Reserve
`clean` for fresh sign-off or stale-profile diagnosis.

Run `./tools/clean.sh --dry-run` to list the cleanup targets and `./tools/clean.sh` to free the space.
This removes complete target, host, and simulator build trees, recognized SDK migration backups, Web output,
local npm installs, managed components, and tool bytecode. The next configure regenerates `firmware/sdkconfig`
from the checked-in defaults. Save any local configuration edits before cleaning. The build restores local
dependencies from the lock files. The shared SDK and package caches remain available.

For Web iteration, run `npm run check` in `firmware/web` and exercise the affected path.
`./tools/check-web-assets.sh` installs the locked dependencies, type-checks, runs Web regressions
and compares two independent production bundles. The full command already includes this step.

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

After a local fix, retry one source with the existing compilation database, for example
`./tools/check-static.sh firmware/main/station/sensor_station.cpp` from the repository root.
Use the no-argument command to prepare or refresh the database and analyze all sources when flags,
generated inputs or shared headers change. A single-file retry covers only that translation unit.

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
station/overview/platform/driver-input/significant-event checkpoints only at the start, end, and sensor error or
lifecycle changes. It never stores the target URL. Each JSON line is independently complete, so an
interrupted file remains usable through its last complete line; mention the interruption in the issue.
After at least one successful sample, one timeout, truncated response body, or peer disconnect is recorded as a
bounded `sample_failed` line and monitoring continues at the next interval; startup still fails if no complete
baseline can be obtained. A transport failure therefore remains visible without discarding later recovery evidence.
The command prints only start, change/failure, and final summaries instead of every successful poll.
Compact samples retain available station, HTTP, MQTT, weather and GUI stack evidence, internal heap,
loop timing, reset reason, full ELF identity and reported MQTT session usability when enabled.
Device rows come from the diagnostics overview. Missing rows make the sample incomplete.
An explicit unavailable task or pending station window is a valid observation.
The host times each existing diagnostic read including decoding. No extra requests are issued.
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

## Build and monitor comparisons

Take a snapshot before editing and another after the change. Each invocation runs the ordinary
incremental build and ESP-IDF component accounting through `tools/idf.sh`. Choose a fresh output
name each time. The snapshot contains sizes, identifiers and host measurements. Keep raw logs local.

```sh
python3 tools/analyze-evidence.py snapshot .evidence/before.json
# Apply the change under test.
python3 tools/analyze-evidence.py snapshot .evidence/after.json
python3 tools/analyze-evidence.py report .evidence/before.json .evidence/after.json
```

The offline report accepts one file or a before/after pair. Use the monitor described above to
collect JSONL on an authorized target. Record the workload, board and deliberate interruptions
alongside the files. To combine both measurements, supply one monitor log per build in the same
order. Pairing requires matching full ELF hashes. Use the current capture format for both
standalone and paired analysis. Each sample needs the full ELF hash, monotonic elapsed time
and fetch durations for all five endpoints.

```sh
python3 tools/analyze-evidence.py report .evidence/run.jsonl
python3 tools/analyze-evidence.py report .evidence/before.json .evidence/after.json \
  --runs .evidence/before.jsonl .evidence/after.jsonl
```

- NFR-008 compares the binary size with each maintained 4 MiB OTA slot. IDF section, region and
  archive contributions overlap. Archive deltas group equal short names across all regions.
  Host timing and lines containing `warning:`
  cover the current build and size invocation only. Cache state affects both.
- For NFR-009 compare the minimum free bytes of each stack with the deepest paths exercised.
  Check free heap and the largest free block against peak allocation needs. Sampling can miss
  bursts. The SDK low-water aggregate can combine different instants. Stack minima and loop
  maxima can predate the run. Review regressions against equivalent workloads.
- A successful exit means the report was generated. Check its warnings and missing fields.
  Interrupted logs retain complete samples. Uptime drops indicate discontinuity. A reboot between
  polls may escape detection. Device returns to operational and positive counter increments cover
  observed transitions only. Inspect the checkpoints and independent service evidence for TEST-020.
  Workload, observation window and sustained acceptance remain subject to Q-NFR-011.

## Context health and recurring audit

`./tools/check-context.sh` warns when live documents approach or exceed their word budgets.
Broken local links, completed tasks in the queue, multiple active tasks and an implementation
snapshot in `MEMORY.md` still fail the check. It covers tracked and non-ignored working-tree
Markdown outside `docs/archive/`. Run the read-only report when reviewing context.

```sh
./tools/check-context.sh audit
```

The report lists word and byte counts, the size of the default reading list, the ten largest
documents, lines over 300 columns and repeated paragraphs after whitespace normalization.
Review long rows and duplicates by hand. Tables and safety warnings may need them.

Use the [DEC-132 workflow](docs/ENGINEERING_BASELINE.md#developer-and-agent-workflow) to review authority,
contradictions, routing and archiving decisions. Record material reviews with their baseline and results
in `docs/archive/`.

For target-only diagnosis, compile one stable driver/subsystem tag, a comma-separated set of tags, or
all project-owned call sites through DEBUG. The isolated diagnostic image enables per-tag control only to
raise that build-selected project set; unselected project owners and ESP-IDF subsystems remain WARN:

```sh
./tools/idf-debug.sh scd4x build
./tools/idf-debug.sh scd4x,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

This isolated profile supplies diagnostic evidence. Verify deployment with the ordinary image. Keep raw or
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

For hardware work, record the board/profile, image, observed identity, duration and acceptance boundary
in the test evidence. Link the current result from Status.
