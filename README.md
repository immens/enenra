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
source "$HOME/.espressif/tools/activate_idf_v6.0.2.sh"
cmake --fresh -S tests/host -B build-host -G Ninja
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

Host tests must not require ESP-IDF peripheral types, FreeRTOS handles, or physical hardware.

## Quality checks

The checked-in scripts load the pinned EIM toolchain when it is not already active:

```sh
./tools/check-format.sh
./tools/check-static.sh
./tools/check-embedded.sh
./tools/check-build-profiles.sh
```

The static-analysis script configures a separate `build-clang/` tree and treats diagnostics in
project-owned C++ as errors. Diagnostics originating only in ESP-IDF headers are suppressed. The embedded
policy check rejects `.hpp`, missing header file documentation, direct dynamic allocation, owning dynamic
STL facilities, and dynamic FreeRTOS object creation in production code. The build-profile check compiles
clean default and sensor-disabled profiles, verifies that SCD41 sources occur only in the enabled target
graph, and reports the whole dependency-closure delta separately from SCD4x component/object flash,
read-only-data, and static-RAM contributions.

See [`docs/CODING_STANDARD.md`](docs/CODING_STANDARD.md) for resource, stack, documentation, source-layout,
and build-option rules, and [`CONTRIBUTING.md`](CONTRIBUTING.md) for the complete local gate.

## Dependencies

Component requirements live in the owning component's `idf_component.yml`. The initial manifest
pins ESP-IDF itself to exactly 6.0.2 and currently contains no third-party display or sensor dependency.
The resolved versions are checked into `dependencies.lock`; commit lock-file changes, but do not
commit `managed_components/`.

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
tests/host/           deterministic host tests for hardware-independent code
docs/                 normative SRS, decisions, hardware record, and engineering guidance
```

Public cross-component API uses `include/`; private driver headers remain beside their `.cpp` files.
Project headers use `.h`. ESP-IDF production source directories are discovered through `SRC_DIRS`, so run
`./tools/idf.sh reconfigure` if an existing build tree does not notice a newly added source file.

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
