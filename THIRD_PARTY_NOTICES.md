# Third-party notices

Last updated: 2026-12-15

This file records third-party software that is incorporated into this repository or is a pinned direct
build/runtime dependency. It does not relicense that material. The corresponding upstream or retained
license terms govern each item. See the [project license](README.md#license) for Enenra's own work.

## Shared icon artwork and host renderer

- MDI SVG 7.4.47, selected non-brand icons including navigation arrows, Wi-Fi, Wi-Fi off and access point from Pictogrammers/Templarian MaterialDesign-SVG.
  Apache-2.0; source package notice and complete licence are retained under
  `firmware/presentation/icons/licenses/MDI.txt` and `APACHE-2.0.txt`.
- Erik Flowers Weather Icons 2.0.12, selected SVG artwork. The upstream credits Lukas Bischoff for
  original designs and Erik Flowers for subsequent artwork. Icons use SIL OFL 1.1; the upstream README
  declares documentation CC BY 3.0. Retained `WEATHER-README.txt` contains the original credits/terms,
  and `OFL-1.1.txt` contains the complete icon licence.
- `@resvg/resvg-wasm` 2.6.2, an unchanged host-only renderer under MPL-2.0. Its exact distribution is
  integrity-pinned in the icon-tool lockfile. The full licence is retained as `RESVG-MPL-2.0.txt`.
  The renderer and its WASM are build tools; generated resources contain only selected icon artwork.

The semantic catalogue pins upstream archives and every retained vendor SVG. Derived sprites and alpha
masks are generated from these originals. Library sources and licence texts are linked in the icon README.

## ESP-IDF 6.1.1

- **Use:** external target SDK, build framework, and runtime dependency.
- **Source:** <https://github.com/espressif/esp-idf/tree/v6.1.1>
- **Pin:** `firmware/main/idf_component.yml` and `firmware/dependencies.lock` record the exact SDK release.
- **Location:** installed separately; ESP-IDF source is not vendored in this repository.
- **Terms:** the ESP-IDF top-level distribution uses the Apache License 2.0, while included components
  may carry their own license notices. See the
  [upstream ESP-IDF licence file](https://github.com/espressif/esp-idf/blob/v6.1.1/LICENSE) and the
  license metadata/notices accompanying the installed SDK and its components.

The ESP32-S3 ordinary image links prebuilt radio archives from the SDK. The linker map
identifies code from `libcore.a`, `libespnow.a`, `libmesh.a`, `libnet80211.a` and `libpp.a`
under `components/esp_wifi/lib/esp32s3`, and `libbtbb.a` and `libphy.a` under
`components/esp_phy/lib/esp32s3`. Both installed library directories carry Apache-2.0
terms. The [Wi-Fi library repository](https://github.com/espressif/esp32-wifi-lib)
distributes these Wi-Fi archives in object form. Review the actual linked archives,
their notices and source obligations for each [binary release](docs/ROADMAP.md#ota-release-proposal).

## IANA Time Zone Database 2026f

- **Use:** authoritative build-time source for the checked-in IANA-name/POSIX-rule snapshot compiled
  into the system-time catalogue; `tzcode` is used only by the explicit updater and is not shipped.
- **Source:** <https://www.iana.org/time-zones/releases/2026f> (`tzdata2026f.tar.gz` and
  `tzcode2026f.tar.gz`).
- **Pin and integrity:** exact URLs and SHA-256 values are recorded in
  `tools/update-time-zones.py` and `firmware/services/system_time/data/iana_posix_tz.csv`.
- **Location:** the reviewed CSV is retained in the repository; generated C++ is build output.
- **Terms:** IANA tz code and data are public domain unless a listed file says otherwise. The retained
  upstream notice is `firmware/services/system_time/data/LICENSE-IANA-TZDB`; none of the named
  BSD-derived files are incorporated into the snapshot or firmware.

## doctest 2.5.3

- **Use:** host-test-only single-header test framework; absent from the ESP32 target graph.
- **Source:** <https://github.com/doctest/doctest/tree/v2.5.3>
- **Pin and integrity:** [`firmware/tests/host/third_party/doctest/README.md`](firmware/tests/host/third_party/doctest/README.md)
  records the release and file hashes.
- **License:** MIT; the required text is retained in
  [`firmware/tests/host/third_party/doctest/LICENSE.txt`](firmware/tests/host/third_party/doctest/LICENSE.txt).
- **Copyright:** Copyright (c) 2016-2023 Viktor Kirilov.

## Bosch Sensortec BME280 SensorAPI-derived formulas

- **Use:** BME280/BMP280 calibration and compensation formulas adapted in the optional `bme280_bmp280`
  driver; no Bosch type is exposed through the project core contracts.
- **Source:** Bosch Sensortec BME280 SensorAPI, as recorded in
  [`firmware/drivers/bme280_bmp280/README.md`](firmware/drivers/bme280_bmp280/README.md).
- **License:** BSD-3-Clause; the required attribution and disclaimer are retained in
  [`firmware/drivers/bme280_bmp280/LICENSE-BOSCH-SENSORAPI`](firmware/drivers/bme280_bmp280/LICENSE-BOSCH-SENSORAPI).
- **Copyright:** Copyright (c) 2020 Bosch Sensortec GmbH. All rights reserved.

## Espressif mDNS 1.16.1

- **Use:** runtime responder for stable local hostname discovery.
- **Source:** <https://github.com/espressif/esp-protocols/tree/890f820c0d7768fe561adc9d3e39591a160d86b6/components/mdns>
- **Pin:** `firmware/main/platform/network/idf_component.yml` and `firmware/dependencies.lock` select
  exactly 1.16.1 from the Espressif Component Registry.
- **Location:** resolved into the ignored `firmware/managed_components/` directory by the ESP-IDF
  component manager; upstream source is not committed.
- **License:** Apache License 2.0; the resolved component includes its `LICENSE`, and the same terms are
  available in the linked upstream source.
- **Copyright:** Espressif Systems (Shanghai) CO LTD; per-file years and notices remain in the resolved
  component source.

## Espressif ESP-MQTT 1.2.0

- **Use:** MQTT 3.1.1 client, QoS/retained publication, Last Will, target task, and bounded-outbox runtime
  behind Enenra's project-owned telemetry adapter.
- **Source:** <https://github.com/espressif/esp-mqtt/tree/b520bf48cd1753b2192e15491099d8ecadc16320>
- **Pin:** `firmware/main/platform/mqtt_adapter/idf_component.yml` and
  `firmware/dependencies.lock` select exactly 1.2.0 from the Espressif Component Registry; the lock file
  also records the resolved component hash.
- **Location:** resolved into the ignored `firmware/managed_components/` directory by the ESP-IDF
  component manager; upstream source is not committed.
- **License:** Apache License 2.0; the resolved component includes its `LICENSE`, and the same terms are
  available in the linked upstream source.
- **Copyright:** Espressif Systems (Shanghai) CO LTD; per-file years and notices remain in the resolved
  component source.

## Espressif ST7796 LCD driver 1.5.0

- **Use:** SPI controller driver for the selected Waveshare 29318 display behind Enenra's target-only
  hardware bring-up adapter; no third-party type crosses into the StationModel or presentation contracts.
- **Source:** <https://github.com/espressif/esp-bsp/tree/c6ba1648c17c8c7faadbfed657b9d50f88474bc6/components/lcd/esp_lcd_st7796>.
- **Pin:** `firmware/main/idf_component.yml` and `firmware/dependencies.lock` select exactly 1.5.0 from
  the Espressif Component Registry.
- **Location:** resolved into ignored `firmware/managed_components/`; upstream source is not committed.
- **License:** Apache License 2.0; the resolved component carries its upstream license and per-file
  notices.

## Espressif FT6336U touch driver 0.1.0

- **Use:** exact-controller I2C identity and coordinate driver for the selected Waveshare 29318 touch
  panel behind Enenra's target-only hardware bring-up adapter.
- **Source:** <https://github.com/espressif/esp-iot-solution/tree/262d0b6ee0388c3322b36b602a65f71ed6c5594f/components/display/lcd_touch/esp_lcd_touch_ft6336u>.
- **Pin:** `firmware/main/idf_component.yml` and `firmware/dependencies.lock` select the exact upstream
  commit and component path; its public dependency on `esp_lcd_touch` is resolved by Component Manager.
- **Location:** resolved into ignored `firmware/managed_components/`; upstream source is not committed.
- **License:** Apache License 2.0; the resolved component carries its upstream license and per-file
  notices.

## LVGL 9.6.1 and Espressif LVGL port 2.9.3

- **Use:** embedded GUI runtime plus ESP-IDF display, touch, timer, locking, and task integration for the
  selected Waveshare 29318 local UI. LVGL types remain inside the presentation/target boundary.
- **Sources:** <https://github.com/lvgl/lvgl/tree/a57f5f6880774798fed780267f0c7f7ed28e4973> and
  <https://github.com/espressif/esp-bsp/tree/5ab09d5dce729c48297fd62beb820808db54765d/components/esp_lvgl_port>.
- **Pin:** `firmware/main/idf_component.yml` and `firmware/dependencies.lock` select exactly LVGL 9.6.1
  and `esp_lvgl_port` 2.9.3 from the Espressif Component Registry.
- **Location:** resolved into ignored `firmware/managed_components/`; upstream source is not committed.
- **License:** LVGL uses the MIT License. Espressif's `esp_lvgl_port` uses the Apache License 2.0.
  Their resolved distributions retain the upstream license texts and copyright notices.

## Espressif touch interface and build utilities

- **Runtime:** [esp_lcd_touch 1.2.1](https://components.espressif.com/components/espressif/esp_lcd_touch/versions/1.2.1)
  supplies the common touch interface used by the FT6336U driver and LVGL port.
- **Build:** [cmake_utilities 1.4.1](https://components.espressif.com/components/espressif/cmake_utilities/versions/1.4.1)
  supplies component build helpers. The main manifest overrides both display components' 0.x ranges.
- **Pin and license:** `firmware/dependencies.lock` selects both packages. Each resolved package
  in `firmware/managed_components/` includes the Apache License 2.0 in `license.txt`.

## Montserrat display font subsets

- **Use:** decimal digits at 40 px for the local Wi-Fi setup code and larger Status headings, prose
  and readings. The source is Montserrat Medium and the matching Montserrat Bold fixture from
  [LVGL 9.5.0](https://github.com/lvgl/lvgl/tree/v9.5.0/scripts/generators/built_in_font).
- **Build input:** `firmware/presentation/display/display/wifi_passphrase_font.c` and the three
  `status_*_font.c` files in the same directory. Generate each using
  [lv_font_conv 1.5.3](https://github.com/lvgl/lv_font_conv) with `--format lvgl --bpp 4 --no-compress
  --no-prefilter --force-fast-kern-format --lv-include lvgl.h`. The setup code uses size 40 and range
  `0x30-0x39`. Status uses size 32 and range `0x20,0x21,0x2d-0x2e,0x30-0x39,0x41-0x5a,0x61-0x7a`,
  size 40 and range `0x2d-0x39`, and Bold size 48 with `--symbols 'Good Fair Poor Very poor Starting
  Unavailable Warming'`. The Status reading font centers digits in fixed 27-pixel advances with
  kerning disabled. The subsets retain the corresponding built-in fonts' baseline and line height.
- **License:** [SIL Open Font License 1.1](firmware/presentation/display/fonts/Montserrat-OFL.txt).

## Preact 11.3.0

- **Use:** runtime component/rendering library incorporated into the optional locally served Web client.
- **Source:** <https://github.com/preactjs/preact/tree/11.3.0>
- **Pin:** exact direct dependency in `firmware/web/package.json` and resolved `firmware/web/package-lock.json`.
- **License:** MIT; the required text is retained in
  [`firmware/web/licenses/PREACT.txt`](firmware/web/licenses/PREACT.txt).
- **Copyright:** Copyright (c) 2015-present Jason Miller.

## uPlot 1.6.32

- **Use:** runtime chart renderer incorporated behind the bundled Web client's one history-chart component.
- **Source:** <https://github.com/leeoniya/uPlot/tree/1.6.32>
- **Pin:** exact direct dependency in `firmware/web/package.json` and resolved `firmware/web/package-lock.json`.
- **License:** MIT; the required text is retained in
  [`firmware/web/licenses/UPLOT.txt`](firmware/web/licenses/UPLOT.txt).
- **Copyright:** Copyright (c) 2022 Leon Sorokin.

## Web build toolchain

- **Use:** development/build-only TypeScript checking and deterministic client bundling; these packages do
  not become ESP-IDF APIs or project runtime services.
- **Pins:** TypeScript 7.0.2 and Vite 8.4.4 are exact direct development
  dependencies in `firmware/web/package.json`. The lock file fixes the complete npm graph, including
  Rolldown 1.5.1, Nano ID 6.0.2 and source-map-js 1.3.0.
- **Sources and terms:** [Nano ID](https://github.com/ai/nanoid/tree/6.0.2)
  and [Vite](https://github.com/vitejs/vite/tree/v8.4.4) use MIT terms. The resolved transitive releases
  [Rolldown](https://github.com/rolldown/rolldown/tree/v1.5.1) and
  [source-map-js](https://github.com/7rulnik/source-map-js/tree/v1.3.0) use MIT and BSD-3-Clause, respectively.
  [TypeScript](https://github.com/microsoft/TypeScript/tree/v7.0.2) uses Apache-2.0 terms. Their package
  licenses are installed into the ignored `firmware/web/node_modules/` tree by `npm ci`; build-tool code
  is not embedded into the firmware image merely by running those tools.

## Tailwind CSS / @tailwindcss/vite 4.3.5 and daisyUI 5.8.3

- **Use:** build-time generation of the optional Web client's utility CSS and stock UI components; no
  JavaScript framework runtime or external asset request is added to the device.
- **Sources:** [Tailwind CSS and its Vite plugin](https://github.com/tailwindlabs/tailwindcss/tree/v4.3.5) and
  [daisyUI](https://github.com/saadeghi/daisyui/tree/v5.8.3).
- **Pins:** exact direct development dependencies in `firmware/web/package.json`; the resolved lock file
  fixes their complete npm graph.
- **License:** MIT; the required texts are retained in
  [`firmware/web/licenses/TAILWINDCSS.txt`](firmware/web/licenses/TAILWINDCSS.txt) and
  [`firmware/web/licenses/DAISYUI.txt`](firmware/web/licenses/DAISYUI.txt).
- **Copyright:** Copyright (c) Tailwind Labs, Inc.; Copyright (c) 2020 Pouya Saadeghi.

## Sensirion Gas Index Algorithm (floating point)

- Source: [Sensirion/gas-index-algorithm](https://github.com/Sensirion/gas-index-algorithm/tree/12188f5618ca7c68d22252ea7e61bb54830cd168).
- Pinned revision: `12188f5618ca7c68d22252ea7e61bb54830cd168`, upstream release 3.2.2.
- Incorporated files: `firmware/drivers/sgp4x/vendor/`, unchanged floating-point C implementation and header.
- License: BSD-3-Clause; retained in that directory's `LICENSE` and source headers.
- Scope: VOC/NOx signal processing behind the SGP4x driver. No baseline persistence or vendor HAL is imported.

## Maintenance rule

When third-party code is added, removed, or updated, the same change shall update this register, retain
the required license/notice text, record a reproducible version or source pin, and keep the material
outside the firmware graph when it is development-only. Manufacturer datasheets and external projects
used only as implementation or product research are references, not incorporated software, and are not
listed here unless their material is copied or distributed with the project.
