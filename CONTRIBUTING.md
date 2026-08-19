# Contributing

Changes should be small, requirement-linked, reproducible, and suitable for review by both human
contributors and local coding models.

## Before changing code

Read `AGENTS.md`, `STATUS.md`, `MEMORY.md`, the active packet in `PLAN.md`,
`docs/ENGINEERING_BASELINE.md`, and `docs/CODING_STANDARD.md`. Resolve or surface any applicable open
`Q-*` item instead of inventing product behavior.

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
- Put reusable mandatory code in `components/`, optional sensor components in `drivers/`, and product
  composition in `main/`.
- Use `.h` for headers and `.cpp` for implementations. Keep private driver headers beside their sources;
  expose only genuine cross-component contracts through `include/`.
- Use fixed-capacity storage and explicit status handling. Production code may not introduce dynamic
  allocation or an unbounded task, queue, loop, retry, registry, or history.
- Add a positive Kconfig option with an implemented optional feature and prove that disabling it removes
  its code from the target graph.
- Use concise sensor-family component names under `drivers/`. Retain the `aqi` prefix for global C++
  namespaces, public include paths, and Kconfig symbols, but do not repeat it in component names/log tags.
- Evaluate optional-feature size through `./tools/check-build-profiles.sh`; do not call the complete
  enabled-versus-disabled image delta the size of one driver.
- Add or update host tests, requirement traceability, decisions, and handoff documents in the same change.

Host tests mirror the production tree at subsystem granularity: mandatory domain tests go in
`tests/host/core/`, optional driver tests in `tests/host/drivers/<family>/`, and shared support code is
created only after it is genuinely reused. The nested CMake file for the subsystem explicitly lists each
test executable; production source discovery remains automatic.

Write host tests as named doctest `TEST_CASE` entries. Prefer separate `CHECK`/`CHECK_EQ` observations over
one compound boolean so failures identify the source line and compared values. Keep the framework
host-only and use the pinned offline copy documented in `tests/host/third_party/doctest/README.md`; do not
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

The full gate includes the normal and ASan/UBSan host profiles, formatting, embedded-policy checks,
Clang-Tidy, shell syntax, patch whitespace, the static sensor-driver integration contract, and clean
default/no-sensors target builds with size attribution. Run a focused `tools/check-*.sh` script directly
when diagnosing its output; do not replace
the complete handoff gate with an undocumented subset.

For target-only diagnosis, compile one stable driver/subsystem tag, a comma-separated set of tags, or
all project-owned call sites at DEBUG without enabling runtime tag-level machinery or ESP-IDF subsystem
DEBUG:

```sh
./tools/idf-debug.sh scd41 build
./tools/idf-debug.sh scd41,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

This isolated profile is diagnostic evidence, not a replacement for `./tools/check.sh full`. Keep raw or
high-rate records at DEBUG so they remain absent from the ordinary INFO firmware; do not golden-test log
prose when the underlying typed event/state contract is testable instead.

Hardware-dependent work additionally records the exact board/profile, firmware build, observed identity,
test duration, and acceptance boundary in `STATUS.md`. Do not commit, push, rewrite history, or discard
unrelated changes unless the project owner explicitly asks.
