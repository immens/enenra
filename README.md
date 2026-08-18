# ESP32 Indoor Air Quality Station

Native ESP-IDF firmware for the standalone indoor air-quality station specified in
[`docs/SRS.md`](docs/SRS.md). The current repository is an intentionally small scaffold: it
proves the target build, project-owned C++20 component boundary, and host-test path before
display or sensor dependencies are selected.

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

The initial host test compiles the same pure `aqi_core` source used by the target application:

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
```

The static-analysis script configures a separate `build-clang/` tree and treats diagnostics in
project-owned C++ as errors. Diagnostics originating only in ESP-IDF headers are suppressed.

## Dependencies

Component requirements live in the owning component's `idf_component.yml`. The initial manifest
pins ESP-IDF itself to exactly 6.0.2 and intentionally contains no display or sensor dependency.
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
tests/host/           deterministic host tests for hardware-independent code
docs/                 normative SRS, decisions, hardware record, and engineering guidance
```

The next implementation slice is the display/input confidence spike from `PLAN.md`; the AI-S3
carrier is identified, while the proposed GPIO map and UI dependencies remain unset until the
display/touch wiring is accepted and verified.

## License

Copyright 2026 Enenra contributors

Licensed under the [GNU General Public License, version 3 only](LICENSE) (GPL-3.0-only).
