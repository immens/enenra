# Enenra

**Indoor environment monitoring station.**

Enenra is native ESP-IDF firmware for the standalone indoor-environment station specified in
[`docs/SRS.md`](docs/SRS.md). The current sensor-first development profile includes one SCD4x family driver
for SCD40/SCD41/SCD42/SCD43 plus family-level SHT4x, SCD30, BME280/BMP280, SGP30, and SPS30 drivers; the available hardware
has verified SCD41, SCD30, SHT4x, BME280, SGP30, and SPS30. It provides profile-derived fixed-capacity
provider/input/lifecycle contracts, composition-owned source-preference aggregation,
canonical pressure compensation for SCD4x and SCD30, evaluator-derived absolute-humidity compensation for SGP30,
CO2/PM/HCHO/VOC/NOx/comfort attention, one bounded multi-device current station view, optional fixed 24-hour
volatile trends, an optional generated read-only local Web status page, and a bounded diagnostic
profile with console UART and serial monitor fixed at 576000 baud. Native USB Serial/JTAG remains
independent of that UART rate. Display/input selection remains deferred.

The station-owned ordinal `overall_attention` is presented as **Room condition**, not as a formal AQI,
IAQI, GO IAQS, or WHO guideline result. Future named external references remain separate versioned
projections.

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

- ESP-IDF v6.0.3
- target `esp32s3`
- native `idf.py` only; PlatformIO is not a project frontend
- C++20 for project-owned code, with exceptions and RTTI disabled

On macOS, the supported environment installer is the official Espressif Installation Manager:

```sh
brew tap espressif/eim
brew trust espressif/eim
brew install eim cmake
eim install -i v6.0.3 -t esp32s3 -n true --do-not-track true --cleanup true
```

The checked-in wrapper activates the default EIM installation when needed and rejects any ESP-IDF
version other than 6.0.3. It selects Ninja by default, so target compilation uses Ninja's native parallel
scheduler without a repository-owned machine-specific job count:

```sh
./tools/idf.sh --version
./tools/idf.sh set-target esp32s3
./tools/idf.sh build
```

Do not use the ESP-IDF copy embedded in a PlatformIO installation. Its version and Python/tool
environment are managed independently from this project.

## Host tests

The [VEML7700 driver](firmware/drivers/veml7700/README.md) lives outside environmental inventory and
publishes local-system light diagnostics. Its host tests live under `firmware/tests/host/drivers/veml7700/`.

The [BMP58x driver](firmware/drivers/bmp58x/README.md) covers BMP580/BMP581 pressure and temperature.
Its host tests live under `firmware/tests/host/drivers/bmp58x/`.

The [SGP4x driver](firmware/drivers/sgp4x/README.md) is tested under
`firmware/tests/host/drivers/sgp4x/` and included in the target catalogue, with index-based Room-condition
assessment and tVOC fallback. Physical acceptance remains pending; compilation is not hardware verification.

The [SFA4x driver](firmware/drivers/sfa4x/README.md) is tested under
`firmware/tests/host/drivers/sfa4x/` and exposes SFA40 formaldehyde as its own measurement. The independent
HCHO Room-condition domain uses the bounded profile in `AQI-021`; formaldehyde is never classified as VOC.

The host suite compiles the same hardware-independent core, provider registry, protocol, driver,
aggregator, and evaluator sources used by the target application:

```sh
./tools/check-host.sh normal
./tools/check-host.sh sanitized
```

The sanitized profile runs the same CTest registrations with AddressSanitizer and
UndefinedBehaviorSanitizer. Host tests must not require ESP-IDF peripheral types, FreeRTOS handles, or
physical hardware. They use a pinned offline doctest single header only in the host graph; dependency
metadata and update rules live in `firmware/tests/host/third_party/doctest/README.md`.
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
./tools/idf-debug.sh scd4x build
./tools/idf-debug.sh scd4x,aggregator -p <serial-port> flash monitor
./tools/idf-debug.sh all -p <serial-port> flash monitor
```

Current owner tags are `station`, `aggregator`, `evaluator`, `driver_input`, `scd4x`, `scd30`,
`bme280_bmp280`, `sgp30`, and `sps30`. Platform/resource evidence is available through the typed Web
Diagnostics view rather than a serial-only DEBUG owner.
Only tags with DEBUG call sites produce additional records; selecting a set does not raise unrelated
owners above their ordinary level. The special `all` selector cannot be combined with other tags and
enables every project-owned DEBUG call site, but intentionally does not enable noisy ESP-IDF subsystem
DEBUG output. Repeated records carry a zero-padded `cycle` and fixed-width `phase`, allowing raw,
canonical, input, evaluation, and snapshot records to line up without decorative separator lines. Use
the normal `./tools/idf.sh build` or maintained profile scripts for release/resource evidence.

## Dependencies

ESP-IDF component requirements live in the owning component's `idf_component.yml`. The manifests pin
ESP-IDF itself to exactly 6.0.3 and U8g2 to one exact revision for the temporary OLED. Resolved versions
are checked into `firmware/dependencies.lock`; commit lock-file changes, but do not commit
`firmware/managed_components/`. The separate Web toolchain/runtime graph is pinned by
`firmware/web/package.json` and `package-lock.json`; generated npm and Web output remains ignored.

Host-test-only dependencies are vendored separately below `firmware/tests/host/third_party/` with their license,
source pin, integrity hashes, and update procedure. They never enter the ESP-IDF component graph.

[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) is the repository-wide attribution register. It covers
external target/runtime/build dependencies, the vendored host-only doctest header, and the Bosch
SensorAPI-derived compensation formulas. Update that register and retain the applicable license
text whenever third-party material is added, removed, or changed.

Adding a registry component does not require maintaining a second package file. Run the command
from the repository root to add it to `firmware/main/idf_component.yml`, then review the manifest and lock:

```sh
./tools/idf.sh add-dependency "namespace/component^1.2.3"
./tools/idf.sh build
```

To intentionally re-resolve dependencies after reviewing manifest changes:

```sh
./tools/idf.sh update-dependencies
./tools/idf.sh build
```

Review the resulting `firmware/dependencies.lock` diff before accepting an update. Do not edit the lock file
or downloaded managed components manually.

## Repository layout

```text
firmware/             self-contained ESP-IDF project and its host tests
  main/               application entry point and product composition
    station/          startup/discovery, scheduler, and fixed composition profile
    platform/         private ESP-IDF I2C and NVS adapters
    diagnostics/      target resource diagnostics and cycle-log layout
  core/               mandatory hardware-independent domain contracts and processing
  shared/             narrow reusable infrastructure such as the complementary JSON codec
  services/           mandatory network, time, location, history, authentication, and weather policy
  presentation/       RGB, temporary OLED, and Web/API projections
  drivers/            optional sensor families plus driver-only common protocol support
  web/                human-readable Preact/uPlot client and deterministic asset generator
  profiles/           additive Kconfig defaults for maintained variants
  tests/host/         deterministic host-test root mirroring production ownership
tools/                staged and focused build, test, analysis, and size entry points
docs/                 normative SRS, decisions, hardware record, and engineering guidance
  archive/             dated non-normative history excluded from default task context
```

Public cross-component API uses `include/`; private driver headers remain beside their `.cpp` files.
Project headers use `.h`. ESP-IDF production source directories are discovered through `SRC_DIRS`, so run
`./tools/idf.sh reconfigure` if an existing build tree does not notice a newly added source file.
Host-test executable entry points remain explicit in the owning nested CMake file; see
`firmware/tests/host/README.md` for the layout contract and
[`firmware/README.md`](firmware/README.md) for the firmware source map.

See [`docs/DRIVER_INTEGRATION.md`](docs/DRIVER_INTEGRATION.md) for the complete sensor-driver addition
checklist and the deliberately non-combinatorial profile-test strategy.
See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) for the implemented startup/runtime data flow,
driver-input feedback path, class hierarchy, and static/non-owning ownership map.

The SCD41, SCD30, SHT4x, BME280, SGP30, and SPS30 slices are verified on the AI-S3 sensor bus using SDA GPIO5
and SCL GPIO6. Product composition in `firmware/main/station` positively identifies all six through static registration seams,
schedules them with the bounded dependency graph, selects canonical sources by one ordered per-capability product profile, applies
paced canonical pressure to SCD41 and SCD30, derives absolute humidity from canonical SHT4x temperature/RH
and applies it to SGP30, evaluates CO2/PM/HCHO/VOC/NOx/comfort, and emits bounded presentation-neutral metrics,
attention, and device health through one complete current `StationSnapshot`; periodic USB/UART snapshot
diagnostics consume that same object. Hardware runs confirmed all six devices, their expected warm-up
paths, and expected SCD30 CO2 selection after its 120-second gate. The station-view composition is host-tested,
target-built, and observed on the reference hardware. The ordinary profile now retains only WARN/ERROR;
deliberately selected project tags provide INFO/DEBUG diagnostics in isolated build trees.
See [`STATUS.md`](STATUS.md) for exact evidence and limits. Accepted-inventory persistence, boot-time
reconciliation, and the first fixed-capacity persisted runtime setting (`indicator.brightness_level`) are
implemented; the Web client also exposes the complete currently enabled registry through a secret-redacted
ordinary/expert Settings view. The separately explained station-network mutation is implemented; atomic
mutation of the remaining non-disruptive enabled settings, the
final common I2C contract, and final display/input remain later work.
