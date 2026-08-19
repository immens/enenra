# ESP32 Indoor Air Quality Station

Native ESP-IDF firmware for the standalone indoor air-quality station specified in
[`docs/SRS.md`](docs/SRS.md). The current sensor-first headless profile includes hardware-verified SCD41
and BME280 drivers, fixed-capacity provider/input/lifecycle contracts, priority aggregation, SCD41
pressure compensation from canonical BME280 pressure, CO2/comfort attention, and a bounded UART model.
Display/input selection remains deferred.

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
checks. The full gate adds ASan/UBSan, project-owned Clang-Tidy analysis, and clean default and no-sensors
target profiles with resource attribution. A static driver-integration contract checks every optional
component without building all flag combinations. Focused `tools/check-*.sh` scripts remain
available for diagnosis; the staged entry point keeps people and coding agents on the same command graph.

See [`docs/CODING_STANDARD.md`](docs/CODING_STANDARD.md) for resource, stack, documentation, source-layout,
and build-option rules, and [`CONTRIBUTING.md`](CONTRIBUTING.md) for the complete local gate.

## Focused target diagnostics

The ordinary firmware is an INFO profile: ESP-IDF runtime per-tag mutation is disabled and raw DEBUG
call sites are omitted. To investigate one driver/subsystem or a related set, build in an isolated
directory with one stable tag or a comma-separated tag set:

```sh
./tools/idf-debug.sh scd41 build
./tools/idf-debug.sh scd41,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

Current owner tags are `station`, `aggregator`, `evaluator`, `driver_input`, `scd41`, and `bosch_env`.
Only tags with DEBUG call sites produce additional records; selecting a set does not raise unrelated
owners above their ordinary level. The special `all` selector cannot be combined with other tags and
enables every project-owned DEBUG call site, but intentionally does not enable noisy ESP-IDF subsystem
DEBUG output. Repeated records carry a zero-padded `cycle` and fixed-width `phase`, allowing raw,
canonical, input, evaluation, and snapshot records to line up without decorative separator lines. Use
the normal `./tools/idf.sh build` or maintained profile scripts for release/resource evidence.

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
drivers/scd4x/        optional host-tested SCD4x protocol and SCD41 driver
drivers/bosch_env/    optional host-tested BME280/BMP280 protocol and driver
profiles/             additive Kconfig defaults used to prove maintained build variants
tests/host/           deterministic host-test root and shared host build policy
  core/               mandatory core, aggregation, and evaluator tests
  drivers/scd4x/      SCD4x protocol and SCD41 provider/driver tests
  drivers/bosch_env/  Bosch protocol/driver and SCD41-input integration tests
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

See [`docs/DRIVER_INTEGRATION.md`](docs/DRIVER_INTEGRATION.md) for the complete sensor-driver addition
checklist and the deliberately non-combinatorial profile-test strategy.

`BOSCH-ENV-01` is verified on the AI-S3 sensor bus using SDA GPIO5 and SCL GPIO6. Product composition in
`main` positively identifies SCD41 and BME280 through their static registration seams, schedules both
with the bounded dependency graph, selects canonical sources by fixed priority, applies paced canonical
pressure to SCD41, executes the evaluator DAG, and emits a presentation-neutral snapshot over USB/UART.
An uninterrupted hardware run confirmed both operational lifecycles, repeated pressure application, and
the SCD41 `degraded/warming_up` to `valid/none` transition. See `STATUS.md` for exact evidence and limits;
final I2C discovery/recovery, inventory persistence, remaining sensors, PM/VOC evaluation, and
display/input remain later work.

## License

Copyright 2026 Enenra contributors

Licensed under the [GNU General Public License, version 3 only](LICENSE) (GPL-3.0-only).
