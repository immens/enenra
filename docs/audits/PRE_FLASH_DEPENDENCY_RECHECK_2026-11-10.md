# Dependency recheck before the connected target run

This follow-up under `DEC-180` uses the current manifests, locks and ordinary ESP32-S3 build as
the baseline. It follows the [November review](DEPENDENCY_REVIEW_2026-11-10.md), the
[Web patch](WEB_DEPENDENCY_PATCH_2026-11-10.md), and the mDNS and IANA updates. The review covers
release availability, version constraints, selected source changes and reachability. Candidate
builds and runtime verification belong to their respective update batches.

## Firmware

| Component | Upstream candidate | Disposition |
| --- | --- | --- |
| ESP-IDF 6.0.3 and bundled libraries | 6.1 is published. Exact GitHub tag queries for 6.0.4 and 6.1.1 returned 404. | Retain 6.0.3 for the connected run. The earlier exact-source review of 6.1 still applies to the Wi-Fi fixes. Review the next tagged SDK for PMKSA/EAP and hardware AES-GCM fixes together. The ordinary build has hardware AES/GCM enabled. The TEE advisory names 6.0.4 as fixed, and the current ESP32-S3 build has no TEE path. [SDK releases](https://github.com/espressif/esp-idf/releases), [TEE advisory](https://github.com/espressif/esp-idf/security/advisories/GHSA-49x8-xqjg-2pjg). |
| LVGL 9.5.0 | 9.6.0~1 in the Registry, from the 9.6 release line. LVGL Port accepts `>=8,<10`. | Evaluate during physical display review. The release changes the software renderer, argument validation and configuration generation. Verify ESP32-S3 RGB565 output, portrait touch, PSRAM/flush behavior, CPU and image size. Review the Registry's FreeType, JPEG, PNG and LZ4 dependency closure against the disabled options in the ordinary build. [Registry package](https://components.espressif.com/components/lvgl/lvgl/versions/9.6.0~1/readme), [9.6 changelog](https://github.com/lvgl/lvgl/blob/v9.6.0/docs/src/changelog/CHANGELOG.mdx), [Port dependency range](https://components.espressif.com/components/espressif/esp_lvgl_port/versions/2.9.0/dependencies?language=en). |
| ST7796 1.4.0 | 1.5.0. The constructor signature and component CMake are compatible in the inspected sources. The SPI implementation adds a panel sleep operation. | Evaluate with display work. Enenra initializes the panel and switches display output on, so the new sleep API has no current caller. Test orientation, color order and transfer after the update. [Registry package](https://components.espressif.com/components/espressif/esp_lcd_st7796/versions/1.5.0/readme), [SPI implementation](https://raw.githubusercontent.com/espressif/esp-bsp/c6ba1648c17c8c7faadbfed657b9d50f88474bc6/components/lcd/esp_lcd_st7796/esp_lcd_st7796_general.c). |
| ESP LVGL Port 2.9.0, LCD touch base 1.2.1 and FT6336U Git pin | The two Registry pins match their current releases. The upstream FT6336U directory has the same file and tree hashes as the pinned directory. | Retain. [LVGL Port](https://components.espressif.com/components/espressif/esp_lvgl_port), [touch base](https://components.espressif.com/components/espressif/esp_lcd_touch), [FT6336U](https://github.com/espressif/esp-iot-solution/tree/master/components/display/lcd_touch/esp_lcd_touch_ft6336u). |
| cmake_utilities 0.5.3 | 1.3.0 is available. The newest `0.*` is 0.5.3. | Retain the compatible build dependency. FT6336U and ST7796 1.5.0 both require `0.*`. [Registry versions](https://components.espressif.com/components/espressif/cmake_utilities/versions/1.3.0/versions?language=en), [ST7796 constraints](https://components.espressif.com/components/espressif/esp_lcd_st7796/versions/1.5.0/dependencies?language=en). |
| ESP-MQTT 1.1.0, mDNS 1.15.1 and IANA 2026f | The current official versions match the project pins. | Retain. [MQTT](https://components.espressif.com/components/espressif/mqtt), [mDNS](https://components.espressif.com/components/espressif/mdns), [IANA](https://www.iana.org/time-zones). |
| U8g2 Git pin | Tag 2.37.1 is 97 commits ahead of the pin. | Revisit with the temporary OLED. The ordinary build excludes the OLED. [Upstream tag](https://github.com/olikraus/u8g2/tree/2.37.1). |
| Sensirion Gas Index Algorithm and Bosch BME280 compensation | Sensirion 3.2.2 has a byte-identical C implementation. Its header removes the C++ linkage guard used by Enenra's C++ wrapper. Bosch SensorAPI 3.5.1 is still current. | Retain the incorporated versions. [Sensirion tag](https://github.com/Sensirion/gas-index-algorithm/tree/3.2.2), [Bosch releases](https://github.com/boschsensortec/BME280_SensorAPI/releases). |

## Web and host tools

| Component | Candidate and disposition |
| --- | --- |
| Tailwind and its Vite plugin 4.3.3, daisyUI 5.7.28 | Update candidates are 4.3.5 and 5.7.50. Treat them as one Web style batch. Compare the generated CSS/assets and wide, narrow, expert and captive views before adoption. [Tailwind](https://github.com/tailwindlabs/tailwindcss/releases/tag/v4.3.5), [daisyUI](https://github.com/saadeghi/daisyui/releases/tag/v5.7.50). |
| Vite 8.2.6, Rolldown 1.2.18 | Vite 8.3.7 keeps the Node engine range and requires Rolldown `~1.2.18`. Both Vite lines have the November dev-server fix. 8.2.6 is the newest 8.2 patch. Retain for the connected run and evaluate the 8.3 minor separately. [8.3.7 release](https://github.com/vitejs/vite/releases/tag/v8.3.7), [advisory and fixed versions](https://github.com/vitejs/vite/security/advisories/GHSA-p4f5-76q4-ffq7). |
| Preact 10.29.8, uPlot 1.6.32, preset-vite 2.10.6 and TypeScript 7.0.2 | Preact 10.29.8 is the last stable 10.x version checked. 11.2.0 is a separate major upgrade with browser behavior to retest. The other pins match their current npm releases. [Preact](https://registry.npmjs.org/preact), [uPlot](https://registry.npmjs.org/uplot/latest), [preset-vite](https://registry.npmjs.org/@preact%2fpreset-vite/latest), [TypeScript](https://registry.npmjs.org/typescript/latest). |
| Host tools | doctest 2.5.3 and EIM 0.20.1 match the published releases. The SDK owns the compiler, CMake, Ninja, OpenOCD and Python tool constraints. esptool 5.6.0 is published and belongs to SDK compatibility review. [doctest](https://github.com/doctest/doctest/releases/tag/v2.5.3), [EIM](https://github.com/espressif/idf-im-ui/releases/tag/v0.20.1), [SDK tool pins](https://github.com/espressif/esp-idf/blob/v6.0.3/tools/tools.json), [esptool](https://github.com/espressif/esptool/releases/tag/v5.6.0). |

Public npm `dist-tags` were checked for all 160 unique names in the 174-entry lock. For 99 names,
`latest` exceeds every locked version, including platform variants. Compared with the highest
locked version per name, those tags represent 42 major, 25 minor and 32 patch differences.
This is a release inventory, and compatible resolution still depends on parent ranges. The prior
local OSV match covers this exact Web lock. Requests fetched public metadata by package name.

Use the current built firmware for connected acceptance. The review found no additional update
required for that run. The next independent candidates are the display and Web style batches.
Reopen SDK adoption when a tagged release has the targeted fixes or an applicable advisory changes
the priority.
