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

`SRC_DIRS` and host `CONFIGURE_DEPENDS` source discovery intentionally avoid per-file production lists.
After adding a source file, run `./tools/idf.sh reconfigure` when an existing build tree does not notice it.

## Required checks

```sh
./tools/idf.sh build
./tools/check-build-profiles.sh

source "$HOME/.espressif/tools/activate_idf_v6.0.2.sh"
cmake --fresh -S tests/host -B build-host -G Ninja
cmake --build build-host
ctest --test-dir build-host --output-on-failure

./tools/check-format.sh
./tools/check-static.sh
./tools/check-embedded.sh
bash -n tools/idf.sh tools/check-format.sh tools/check-static.sh \
  tools/check-embedded.sh tools/check-build-profiles.sh
git diff --check
```

Hardware-dependent work additionally records the exact board/profile, firmware build, observed identity,
test duration, and acceptance boundary in `STATUS.md`. Do not commit, push, rewrite history, or discard
unrelated changes unless the project owner explicitly asks.
