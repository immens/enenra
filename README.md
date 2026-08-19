# ESP32 Indoor Air Quality Station

Native ESP-IDF firmware for the standalone indoor air-quality station specified in
[`docs/SRS.md`](docs/SRS.md). The current repository is an intentionally small scaffold: it
now includes a hardware-verified SCD41 walking skeleton from positive identification through raw and
canonical metrics to CO2/comfort attention and a bounded UART model. The active reference profile
remains sensor-first and headless; display/input selection is deferred.

## Toolchain

- ESP-IDF v6.0.2
- target `esp32s3`
- native `idf.py` only; PlatformIO is not a project frontend
- C++20 for project-owned code, with exceptions and RTTI disabled

On macOS, the supported environment installer is the official Espressif Installation Manager:

```sh
brew tap espressif/eim
brew trust espressif/eim
brew install eim cmake
eim install -i v6.0.2 -t esp32s3 -n true --do-not-track true --cleanup true
```

The checked-in wrapper activates the default EIM installation when needed and rejects any ESP-IDF
version other than 6.0.2:

```sh
./tools/idf.sh --version
./tools/idf.sh set-target esp32s3
./tools/idf.sh build
```

Do not use the ESP-IDF copy embedded in a PlatformIO installation. Its version and Python/tool
environment are managed independently from this project.

## Host tests

The host suite compiles the same hardware-independent core, provider registry, protocol, driver,
aggregator, and evaluator sources used by the target application:

```sh
./tools/check-host.sh normal
./tools/check-host.sh sanitized
```

The sanitized profile runs the same CTest registrations with AddressSanitizer and
UndefinedBehaviorSanitizer. Host tests must not require ESP-IDF peripheral types, FreeRTOS handles, or
physical hardware. They use a pinned offline doctest single header only in the host graph; dependency
metadata and update rules live in `tests/host/third_party/doctest/README.md`.

## Quality checks

Use one staged repository entry point. The quick gate is intended for normal iteration; the full gate is
the maintained pre-handoff check:

```sh
./tools/check.sh quick
./tools/check.sh full
```

The quick gate composes normal host tests, formatting, embedded policy, shell syntax, and patch-whitespace
checks. The full gate adds ASan/UBSan, project-owned Clang-Tidy analysis, and clean default and
sensor-disabled target profiles with resource attribution. Focused `tools/check-*.sh` scripts remain
available for diagnosis; the staged entry point keeps people and coding agents on the same command graph.

See [`docs/CODING_STANDARD.md`](docs/CODING_STANDARD.md) for resource, stack, documentation, source-layout,
and build-option rules, and [`CONTRIBUTING.md`](CONTRIBUTING.md) for the complete local gate.

## Dependencies

Component requirements live in the owning component's `idf_component.yml`. The initial manifest
pins ESP-IDF itself to exactly 6.0.2 and currently contains no third-party display or sensor dependency.
The resolved versions are checked into `dependencies.lock`; commit lock-file changes, but do not
commit `managed_components/`.

Host-test-only dependencies are vendored separately below `tests/host/third_party/` with their license,
source pin, integrity hashes, and update procedure. They never enter the ESP-IDF component graph.

Adding a registry component does not require maintaining a second package file. Run the command
from the repository root to add it to `main/idf_component.yml`, then review the manifest and lock:

```sh
./tools/idf.sh add-dependency "namespace/component^1.2.3"
./tools/idf.sh build
```

To intentionally re-resolve dependencies after reviewing manifest changes:

```sh
./tools/idf.sh update-dependencies
./tools/idf.sh build
```

Review the resulting `dependencies.lock` diff before accepting an update. Do not edit the lock file
or downloaded managed components manually.

## Repository layout

```text
main/                 ESP-IDF application entry point and product-level build manifest
components/aqi_core/  hardware-independent project code
drivers/scd4x/        optional host-tested SCD4x protocol, SCD41 driver, and target adapter
profiles/             additive Kconfig defaults used to prove maintained build variants
tests/host/           deterministic host-test root and shared host build policy
  core/               mandatory core, aggregation, and evaluator tests
  drivers/scd4x/      SCD4x protocol and SCD41 provider/driver tests
  support/            shared host-test executable support
  third_party/        pinned licensed host-only test dependencies
tools/                staged and focused build, test, analysis, and size entry points
docs/                 normative SRS, decisions, hardware record, and engineering guidance
```

Public cross-component API uses `include/`; private driver headers remain beside their `.cpp` files.
Project headers use `.h`. ESP-IDF production source directories are discovered through `SRC_DIRS`, so run
`./tools/idf.sh reconfigure` if an existing build tree does not notice a newly added source file.
Host-test executable entry points remain explicit in the owning nested CMake file; see
`tests/host/README.md` for the layout contract.

`SCD41-WALK-01` is verified on the AI-S3 sensor bus using SDA GPIO5 and SCL GPIO6. The target
positively identifies the SCD41, runs the accepted non-blocking lifecycle, publishes bounded common
metrics, selects canonical sources by fixed priority, executes the evaluator DAG, and emits a
presentation-neutral snapshot over USB/UART. An uninterrupted hardware run confirmed the transition
from `degraded/warming_up` to `valid/none` after the specified 120-second warm-up. See `STATUS.md`
for the evidence and validation boundary; inventory persistence, other sensor drivers, PM/VOC
evaluation, and display/input remain later work. Current target composition obtains the enabled SCD41
implementation through the fixed-capacity common provider registry; that integration is host- and
build-verified but has not been reflashed.

## License

Copyright 2026 Enenra contributors

Licensed under the [GNU General Public License, version 3 only](LICENSE) (GPL-3.0-only).
