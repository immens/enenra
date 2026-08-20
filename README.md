# ESP32 Indoor Air Quality Station

Native ESP-IDF firmware for the standalone indoor air-quality station specified in
[`docs/SRS.md`](docs/SRS.md). The current sensor-first headless profile includes hardware-verified SCD41,
SCD30, BME280, SGP30, and SPS30 drivers, profile-derived fixed-capacity
provider/input/lifecycle contracts, priority aggregation,
canonical pressure compensation for SCD41 and SCD30, evaluator-derived absolute-humidity compensation for SGP30,
CO2/PM/TVOC/comfort attention, one bounded multi-device current station view, and a bounded diagnostic
profile with console UART and serial monitor fixed at 576000 baud. Native USB Serial/JTAG remains
independent of that UART rate. Display/input selection remains deferred.

> [!WARNING]
> This is an experimental DIY monitor, not a certified safety, medical, occupational, regulatory, or
> control instrument. Measurements and suggested actions can be wrong, delayed, stale, or unavailable;
> do not rely on them as the sole basis for decisions affecting health, safety, people, or property. Read
> the full [safety and use disclaimer](DISCLAIMER.md).

## License

Copyright 2026 Enenra contributors

Enenra's original firmware, Web app, tools, tests, artwork and documentation are licensed under
the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). Commercial use and
modification are welcome. If you distribute a modified version, keep the covered work under
GPLv3. If you distribute binaries, provide the corresponding source as described in section 6.
[Third-party materials](THIRD_PARTY_NOTICES.md) retain their own licenses.

Enenra is provided **AS IS, without warranty**. You use it at your own risk. Warranty exclusions
and limitations of liability apply to the extent permitted by law. See sections 15–17 of the
[license](LICENSE) and the [safety and use disclaimer](DISCLAIMER.md).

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
version other than 6.0.2. It selects Ninja by default, so target compilation uses Ninja's native parallel
scheduler without a repository-owned machine-specific job count:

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
Host compilation and CTest execution request native parallel scheduling by default.

## Quality checks

Use one staged repository entry point. The quick gate is intended for normal iteration; the full gate is
the maintained pre-handoff check:

```sh
./tools/check.sh quick
./tools/check.sh full
```

The quick gate composes normal host tests, formatting, embedded/context policy, shell syntax, and patch-whitespace
checks. The full gate adds ASan/UBSan, project-owned Clang-Tidy analysis, and clean default and no-sensors
target profiles with resource attribution. A static driver-integration contract checks every optional
component and its capacity metadata without building all flag combinations. Focused `tools/check-*.sh` scripts remain
available for diagnosis; the staged entry point keeps people and coding agents on the same command graph.

The root [`.editorconfig`](.editorconfig) supplies UTF-8/LF, final-newline, trailing-whitespace,
160-column editor, and language-specific indentation defaults to EditorConfig-aware IDEs such as CLion
and VS Code. C/C++ auto-formatting still follows the stricter 100-column [`.clang-format`](.clang-format).
Generated builds, local IDE state, logs, caches, and temporary files are covered by the root
[`.gitignore`](.gitignore); do not force-add them as project inputs.

See [`docs/CODING_STANDARD.md`](docs/CODING_STANDARD.md) for resource, stack, documentation, source-layout,
and build-option rules, and [`CONTRIBUTING.md`](CONTRIBUTING.md) for the complete local gate.

## Focused target diagnostics

The ordinary firmware is an INFO profile: ESP-IDF runtime per-tag mutation is disabled and raw DEBUG
call sites are omitted. To investigate one driver/subsystem or a related set, build in an isolated
directory with one stable tag or a comma-separated tag set:

```sh
./tools/idf-debug.sh scd41 build
./tools/idf-debug.sh scd41,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh system -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

Current owner tags are `station`, `aggregator`, `evaluator`, `driver_input`, `system`, `scd41`, `scd30`,
`bosch_env`, `sgp30`, and `sps30`. The `system` owner adds startup platform/reset data and a bounded
30-second heap/PSRAM/station-stack/scheduler snapshot with byte counts and rounded utilization
percentages. Its station-cycle wall timing and window share include waits and logging and are not
presented as global CPU utilization.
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

[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) is the repository-wide attribution register. It
currently covers the external ESP-IDF 6.0.2 dependency, the vendored host-only doctest header, and the
Bosch SensorAPI-derived compensation formulas. Update that register and retain the applicable license
text whenever third-party material is added, removed, or changed.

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
components/sensirion_i2c/ shared host-tested Sensirion CRC word codec
drivers/scd4x/        optional host-tested SCD4x protocol and SCD41 driver
drivers/scd30/        optional host-tested SCD30 protocol and runtime driver
drivers/bosch_env/    optional host-tested BME280/BMP280 protocol and driver
drivers/sgp30/        optional host-tested SGP30 protocol and runtime driver
drivers/sps30/        optional host-tested SPS30 protocol and runtime driver
profiles/             additive Kconfig defaults used to prove maintained build variants
tests/host/           deterministic host-test root and shared host build policy
  components/         shared component protocol tests
  core/               mandatory core, aggregation, and evaluator tests
  drivers/scd4x/      SCD4x protocol and SCD41 provider/driver tests
  drivers/scd30/      SCD30 protocol/provider/driver tests
  drivers/bosch_env/  Bosch protocol/driver and SCD41-input integration tests
  drivers/sgp30/      SGP30 protocol/provider/driver tests
  drivers/sps30/      SPS30 protocol/provider/driver tests
  support/            shared host-test executable support
  third_party/        pinned licensed host-only test dependencies
tools/                staged and focused build, test, analysis, and size entry points
docs/                 normative SRS, decisions, hardware record, and engineering guidance
  archive/             dated non-normative history excluded from default task context
```

Public cross-component API uses `include/`; private driver headers remain beside their `.cpp` files.
Project headers use `.h`. ESP-IDF production source directories are discovered through `SRC_DIRS`, so run
`./tools/idf.sh reconfigure` if an existing build tree does not notice a newly added source file.
Host-test executable entry points remain explicit in the owning nested CMake file; see
`tests/host/README.md` for the layout contract.

See [`docs/DRIVER_INTEGRATION.md`](docs/DRIVER_INTEGRATION.md) for the complete sensor-driver addition
checklist and the deliberately non-combinatorial profile-test strategy.
See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for the implemented startup/runtime data flow,
driver-input feedback path, class hierarchy, and static/non-owning ownership map.

The SCD41, SCD30, BME280, SGP30, and SPS30 slices are verified on the AI-S3 sensor bus using SDA GPIO5
and SCL GPIO6. Product composition in `main` positively identifies all five through static registration seams,
schedules them with the bounded dependency graph, selects canonical sources by fixed priority, applies
paced canonical pressure to SCD41 and SCD30, derives absolute humidity from canonical BME280 temperature/RH
and applies it to SGP30, evaluates CO2/PM/TVOC/comfort, and emits bounded presentation-neutral metrics,
attention, and device health through one complete current `StationSnapshot`; periodic USB/UART snapshot
diagnostics consume that same object. Hardware runs confirmed all five devices, their expected warm-up
paths, and SCD30 priority selection after its 120-second gate. The station-view composition is host-tested,
target-built, and observed in the ordinary INFO profile on the reference hardware.
See [`STATUS.md`](STATUS.md) for exact evidence and limits. Accepted-inventory persistence and boot-time
reconciliation are implemented and verified; controlled rescan/recovery presentation, the final common
I2C contract, configuration UI, and display/input remain later work.
