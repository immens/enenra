# Enenra

**Indoor environment monitoring station · Alpha**

Enenra runs on ESP-IDF. It selects a source for each reading, uses readings from other sensors
for compensation, rates room conditions and keeps 24 hours of history in RAM.
See [supported sensors](docs/SRS.md#61-driver-support-matrix).

The prototype has a touchscreen. Open the web app over LAN or the setup network
for status, history, diagnostics and settings. MQTT and weather are optional.
See [project status](STATUS.md) for hardware and display test results.

**Room condition** (`overall_attention`) is Enenra's assessment of the room.
It does not represent a formal air quality index or a WHO guideline result.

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

## AI-first development

The maintainer sets product goals, decides [product and design boundaries](AGENTS.md#authority)
and evaluates the physical station.
AI agents can revise internal designs and try reversible alternatives within those goals.
They share meaningful technical choices early so the maintainer can weigh in. The
[decision log](docs/DECISIONS.md) explains significant choices. The [verification record](docs/WORK_HISTORY.md)
distinguishes local tests, station measurements and checks still awaiting hardware or owner feedback.

## Toolchain

- ESP-IDF release declared in [the firmware manifest](firmware/main/idf_component.yml)
- target `esp32s3`
- Node.js and npm for embedded Web assets. Use the [Web manifest](firmware/web/package.json) engine range.
- native `idf.py` only; PlatformIO is not a project frontend
- C++20 for project-owned code, with exceptions and RTTI disabled

On macOS, the supported environment installer is the official Espressif Installation Manager:

```sh
brew tap espressif/eim
brew trust espressif/eim
brew install eim cmake
eim install -i "$(./tools/idf.sh --pinned-version)" -t esp32s3 -n true --do-not-track true --cleanup true
```

The checked-in wrapper activates the matching EIM installation when needed and verifies the SDK against
the manifest. It selects Ninja by default, so target compilation uses Ninja's native parallel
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
metadata and update rules live in `firmware/tests/host/third_party/doctest/README.md`.
Host compilation and CTest execution request native parallel scheduling by default.

## Quality checks

Use the [smallest check that covers the change](CONTRIBUTING.md#required-checks).
`./tools/check.sh quick` covers routine host work. Use `full` for broad changes and `full --clean`
for release sign-off.

For targeted logging, see [firmware diagnostics](CONTRIBUTING.md#target-diagnostics).

## Dependencies

ESP-IDF component requirements live in the owning component's `idf_component.yml`. The manifests pin
the exact SDK release. Resolved versions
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

## Project guides

- [Hardware and wiring](docs/HARDWARE_POC.md) includes the reference I2C buses and [DIY indicator options](docs/HARDWARE_POC.md#diy-status-indicator).
- [Firmware source map](firmware/README.md) and [host tests](firmware/tests/host/README.md) show where to work.
- [Architecture](docs/ARCHITECTURE.md) explains how readings reach the display, Web and MQTT.
- [Driver integration](docs/DRIVER_INTEGRATION.md) covers adding sensors.
- [Documentation index](docs/README.md) links the requirements, design decisions and bench evidence.
