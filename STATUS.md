# Project status

Last updated: 2026-08-18

Stage: requirements refinement after verified repository scaffold

Active item: `REQ-ROUND-03`

## Current focus

Obtain explicit acceptance or revision of the documented AI-S3 display/touch wiring, then continue the minimum metric/quality/timing contract needed for the SCD41 walking skeleton.

## Completed

- Consolidated the original 105-file draft into `docs/SRS.md` v0.3 with stable requirement IDs.
- Initially separated 125 unresolved decisions into `docs/OPEN_QUESTIONS.md`; after limiting the normative baseline to PoC, 57 remain active, 18 are recorded as closed, and post-PoC questions are preserved in `docs/ROADMAP.md`.
- Recovered and recorded 36 accepted decisions in `docs/DECISIONS.md`.
- Added the repository-level agent contract, durable memory, phase plan, and handoff status.
- Confirmed an open-source personal/DIY project for home enthusiasts with no commercial, serial-production, certification, or medical/regulatory goal.
- Limited SRS v0.7 to high-quality standalone drivers, algorithms, local display, settings, diagnostics, and USB recovery; external integrations and optional features are non-normative roadmap candidates.
- Confirmed the physical test matrix as SCD41, SCD30, SPS30, SGP30, and a BME280/BMP280-family breakout. The Bosch variant must be identified by chip ID and exposes humidity only when identified as BME280.
- Accepted the initial summary/domain-card UI hierarchy while leaving thresholds and action rules for the data/evaluator round.
- Fixed the PoC reference to ESP32-S3-WROOM-1-N16R8 and ESP-IDF v6.0.2.
- Fixed the temporary display/input to a 3.5-inch 480 × 320 SPI ILI9488 module with an integrated XPT2046 resistive-touch controller; calibration/orientation remains a bring-up selection.
- Fixed one non-hot-plug I2C bus, no same-model duplicate requirement, and an open breadboard/bench assembly.
- Accepted walking-skeleton delivery: first an ILI9488/XPT2046 hardware-confidence spike, then an SCD41 end-to-end slice before broad horizontal framework expansion.
- Accepted a host-testable C++20 core without exceptions/RTTI, monotonic internal time, bounded diagnostic events/runtime structures, reproducibly pinned dependencies, and an established GUI stack instead of a custom one.
- Recorded `esp_lcd` plus LVGL v9 as the leading UI runtime and Lopaka as optional reviewed authoring/code generation only.
- Selected native ESP-IDF `idf.py` v6.0.2 as the sole canonical build/test frontend; PlatformIO is excluded from the first scaffold.
- Installed and verified the official ESP-IDF v6.0.2 toolchain for `esp32s3` through Espressif Installation Manager; the repository wrapper rejects mismatched IDF versions.
- Added the minimal native project, N16R8 flash/PSRAM defaults, board-profile seam, project-owned `aqi_core` C++20 component, host smoke test, formatting/static checks, and ignored generated state.
- Added `main/idf_component.yml` and checked-in `dependencies.lock`; dependencies are resolved by ESP-IDF Component Manager and `managed_components/` stays generated.
- Completed an ESP32-S3 target build after selecting the AI-S3 profile. `esp32_aqi_station.bin` is 0x29730 bytes and the default 1 MiB application partition has 84% free in this scaffold state.
- Identified the reference carrier as the owner-confirmed AI-S3 board with ESP32-S3-DevKitC-1-compatible headers; recorded its native-USB/UART constraints and a conflict between the published RGB pinout and schematic.
- Documented a review-only PoC GPIO proposal that preserves USB, UART0, strapping, octal-PSRAM, debug, and ambiguous RGB pins; no wiring choice was silently accepted or claimed as bench-verified.
- Added a literal 14-pin display-module-to-AI-S3 wiring table covering VCC, GND, backlight, ILI9488, XPT2046, explicit LCD `SDO` no-connect, shared clock/MOSI wiring, and unused microSD connections.
- Added the literal AI-S3 contact markings printed beside the headers (`10`, `14`, `9`, `11`, `12`, `8`, `13`, `7`, and power labels) to the display wiring table; positional header numbering is intentionally excluded.

## Blocked or not yet available

- The SRS is not baselined; implementation-critical P0 questions remain open.
- The proposed carrier GPIO map is not yet owner-approved or bench-verified; I2C electrical/timing parameters, XPT2046 calibration, RGB pin, and physical USB connector/recovery behavior remain open.
- The fitted Bosch die on the BME280/BMP280-family breakout has not yet been read by chip ID.
- Capability/metric catalog, sampling and quality semantics, and AQI/comfort model are incomplete.
- No firmware has been flashed by this task; real display, touch, sensor, USB-recovery, and acceptance behavior remains unverified.
- CI and a real-hardware acceptance matrix do not exist yet.

## Next actions

1. Accept or revise the literal ILI9488/XPT2046 wiring table and CH343P developer-path default.
2. Continue `REQ-ROUND-03` with the minimum metric/quality/timing contract needed for the SCD41 walking skeleton.
3. After the affected questions close, convert the display/input confidence spike into one bounded local-model task packet.

## Validation record

- `./tools/idf.sh --version` — passed, exactly `ESP-IDF v6.0.2`.
- Clean `./tools/idf.sh set-target esp32s3` followed by `./tools/idf.sh build` — passed with the native Xtensa GCC toolchain.
- `cmake --fresh -S tests/host -B build-host -G Ninja`, build, and CTest — passed, 1/1 test.
- `./tools/check-format.sh` — passed with the EIM-provided Clang formatter.
- `./tools/check-static.sh` — passed with no project-owned diagnostics; ESP-IDF-only header diagnostics are suppressed.
- `bash -n tools/idf.sh tools/check-format.sh tools/check-static.sh` — passed.
- Documentation/consistency checks — passed: 57 active and 18 closed questions, unique decision/requirement IDs, valid local Markdown paths, `git diff --check`, and working-tree diff review.
- AI-S3 source review — reference pinout and schematic inspected; fixed USB/UART connections recorded, RGB GPIO47/GPIO48 conflict left open, and no real-hardware behavior claimed.
- Display-interface review — matching LCDWiki 14-pin definition checked; the wiring uses a 5 V module supply, 3.3 V backlight input, and leaves ILI9488 `SDO` disconnected to avoid sharing two slave outputs on MISO.
- AI-S3 contact-label review — every display wire is mapped to the label visible on the owner-provided board pinout, separately from the firmware GPIO name.
