# December dependency review

`DEC-180` review before clean commissioning. Reviewed the exact SDK and its tool bundle, Component
Registry and Git locks, vendored code, Web and icon-tool locks, stand-alone host tools, fonts, and time
zone data. The manifests, locks, source pins and [third-party notices](../../THIRD_PARTY_NOTICES.md)
own the exact selections.

## Updated

- **Web tooling and CSS.** Vite 8.2.6 → 8.4.2 (Rolldown 1.4.0), Tailwind and its Vite plugin
  4.3.3 → 4.3.5, daisyUI 5.7.28 → 5.8.3, and source-map-js 1.2.2 → 1.3.0 through the lock.
  The existing peer and Node ranges still resolve. All 14 gate stages passed. Compressed Web assets
  are 99,012 bytes with Preact 10 and 99,195 bytes after the Preact upgrade.
  [Vite](https://github.com/vitejs/vite/releases/tag/v8.4.2),
  [Tailwind](https://github.com/tailwindlabs/tailwindcss/releases/tag/v4.3.5),
  [daisyUI](https://daisyui.com/docs/changelog/).
- **Web runtime.** Preact 10.29.8 → 11.3.0 in a separate verification pass. Initial ref values,
  form event types and pixel-valued chart styles now follow the Preact 11 API. Retained the existing
  input element while toggling password visibility. All 14 gate stages passed, including type checking,
  scripted API/observation checks, and byte-identical double bundle generation.
  Chromium fixture verified Status navigation and a 220 px history chart without horizontal overflow
  at 320, 390 and 1,440 px. The 390 px captive fixture opened the Wi-Fi form and checked SSID editing,
  password visibility and the submit control. Both runs completed without JavaScript exceptions.
  [Migration guide](https://preactjs.com/guide/v11/upgrade-guide/).
- **Display.** ST7796 1.4.0 → 1.5.0, LVGL Port 2.9.0 → 2.9.3, and LVGL 9.5.0 → 9.6.0~1.
  The matched ST7796 C source for the ordinary SPI path changes formatting. LVGL Port 2.9.3 handles
  a touch read failure as a release. The maintained config leaves LVGL's new optional external
  codecs out of the resolved graph. U8g2 moves to the exact 2.37.1 commit for the optional OLED.
  The application and simulator use the revised LVGL flag and color-format APIs. When migrating
  an existing local build, save the old generated `firmware/sdkconfig` outside the project and run
  `./tools/idf.sh reconfigure` to remove retired LVGL defaults. Then reapply any local overrides using
  the new Kconfig names. Project defaults generated the same 65,536-byte target pool and retained
  the ordinary project and partition settings. All ten SDL scenario smokes passed.
  [ST7796](https://components.espressif.com/components/espressif/esp_lcd_st7796/versions/1.5.0/readme),
  [LVGL Port](https://components.espressif.com/components/espressif/esp_lvgl_port/versions/2.9.3/readme),
  [LVGL](https://github.com/lvgl/lvgl/releases/tag/v9.6.0),
  [U8g2](https://github.com/olikraus/u8g2/tree/2.37.1).

## Retained or deferred

- **SDK and bundled tooling.** Retain ESP-IDF 6.0.3 and its own compiler, formatter, static
  analysis, CMake/Ninja, OpenOCD, flash tools and Python constraints under `HW-002` and `DEC-181`.
  The current stable alternative is 6.1.1. It is a new minor baseline with its own migration guide.
  The release list still has no 6.0.4 tag. Keep the existing bundled networking/crypto fix follow-up
  open for a tagged 6.0 patch or an approved SDK migration with full target requalification.
  [SDK releases](https://github.com/espressif/esp-idf/releases),
  [6.1 migration guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32s3/migration-guides/release-6.x/6.1/index.html).
- **Network and display transitive components.** mDNS 1.15.1, ESP-MQTT 1.1.0 and base touch 1.2.1
  are current Registry pins. FT6336U retains its commit: the current upstream component tree matches
  the pinned component files. ST7796 still requires `cmake_utilities` 0.x, whose latest allowed
  release is 0.5.3. The next 1.x line requires upstream or manifest compatibility work.
  [Espressif Component Registry](https://components.espressif.com/).
- **Vendor code, artwork and data.** Retain Bosch BME280 SensorAPI 3.5.1 formulas, the Sensirion
  3.2.0 floating-point import, MDI 7.4.47, Weather Icons 2.0.12, `@resvg/resvg-wasm` 2.6.2,
  `lv_font_conv` 1.5.3 and IANA 2026f. Sensirion 3.2.2 has the same C and license bytes and
  removes the C++ linkage guards from the header. The fixed Wi-Fi font retains the recorded source
  and conversion inputs. Artwork and font pins preserve generated assets until reviewed replacements
  exist. [Sensirion](https://github.com/Sensirion/gas-index-algorithm/tree/3.2.2),
  [IANA](https://www.iana.org/time-zones).
- **Host tools and unchanged Web entries.** Keep doctest 2.5.3, uPlot 1.6.32, TypeScript 7.0.2
  and preset-vite 2.10.6 at their current stable releases. The host already has EIM 0.23.2 and
  Node 26.14.0. npm 12.2.3 installed both locks in isolated working directories without changing
  either lock. Its Node minimum exceeds the project's currently supported minimum, so keep the
  existing host-tool ranges. Editor plugins and user-installed skills
  are outside the build graphs. The two repository skills depend on maintained local commands.

## Coverage

The public npm OSV archive was matched locally against 160 distinct package/version pairs in both
locks, including transitive and platform-specific entries. There were zero exact matches in that
snapshot. The project graph stayed local. This check is bounded by the snapshot coverage and excludes
private advisories, binary Wi-Fi/PHY internals and unrelated system packages.

## SDK and remaining pins follow-up

The owner approved ESP-IDF 6.1.1 under `DEC-217` after the initial review above. The native wrapper
and quality tools resolve the SDK from the firmware manifest. EIM supplies the matching tools,
including ESP Clang 21.1.3, the newer OpenOCD and esptool 5.7.0. Xtensa GCC 15.2, CMake 4.0.3
and Ninja 1.12.1 are also the prescribed versions for this release. The fresh ordinary build produced
a byte-identical partition table. Keep the existing bootloader and verify application compatibility on
the connected target with an application-only flash.

The release highlights security fixes in the Wi-Fi supplicant used by the station. It also documents
security changes in HTTPS OTA and TEE, which are outside the ordinary station's active paths. The
bundled lwIP and Mbed TLS submodule revisions match the previous SDK. The tagged HTTP parser still
rejects lengths that exceed its representation, and the project's existing smaller request bounds
remain in force. [ESP-IDF 6.1.1 release](https://github.com/espressif/esp-idf/releases/tag/v6.1.1),
[ESP32-S3 migration guide](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32s3/migration-guides/release-6.x/6.1/index.html).

The new Sensirion 3.2.2 tag has byte-identical floating-point C and license files. The unchanged
manufacturer header from that tag is pinned by SHA-256, with C linkage supplied by the existing C++
adapter. No algorithm, calibration or cadence change is implied by the upstream tag.
[Sensirion 3.2.2](https://github.com/Sensirion/gas-index-algorithm/tree/3.2.2).

The follow-up Registry and npm lookups found the current direct pins at the latest published
compatible versions. The FT6336U public Git component is byte-identical. The latest
`cmake_utilities` 1.4.1 is outside ST7796 1.5.0's declared `0.*` dependency, which resolves to
0.5.3. Revisit when ST7796 publishes compatibility with that major version.
[ST7796 Registry package](https://components.espressif.com/components/espressif/esp_lcd_st7796/versions/1.5.0/readme).

The Web lock refresh updates 31 transitive entries within the existing direct dependency ranges,
including Babel 7 build tools, Prefresh and Browserslist data. The direct manifest, registry
origins and supported Node versions are unchanged. Babel 8 is outside the declared peer range.
Tailwind's WASI package supplies its own bundled runtime. Both lockfiles still have zero exact
matches in the reviewed public npm advisory snapshot. The shipped Web files and their generated
C++ embedding match the previous build byte for byte.

All 14 full-gate stages and the ten SDL scenarios passed. The ordinary, protected-storage and
no-sensors app images are 1,866,976, 1,876,240 and 1,788,464 bytes, respectively. Clang-Tidy's new
readability diagnostics required equivalent preprocessor and expression forms.
