# Dependency review (2026-11-10)

`DEPENDENCY-REVIEW-02` follows `DEC-180`. Check the manifest, lockfile, pinned sources and notices
for the exact dependency list.

## Scope and acceptance

Review exact ESP-IDF and bundled sources, managed target components, incorporated manufacturer/display sources and
algorithms, Web runtime/build packages, host tools, and generated IANA data against official releases and advisories.
For every material candidate record `update`, `retain`, or `defer`, actual reachability, reason, and a bounded follow-up.
Review only. No updates were applied.

Acceptance requires a source-linked decision table, explicit uncovered scope, an updated audit checkpoint, context
and whitespace checks, and an exact next dependency batch or weather handoff. Any update is a separate small packet
with the focused and full validation required by the engineering baseline.

## Firmware and bundled code

- **ESP-IDF 6.0.3 — retain the exact pin for now.** The installed tag is `76f5dedd9950a3012fee8fb7d5586df21fc67802`.
  Its lwIP fork `c6f2f878e7b0f86033214b85547d579be43351e3` passes the address capacity explicitly and
  the maintained config allows one host IP. Espressif lists 6.0.3 as fixed for the DNS-cache overflow.
  It also lists 6.0.3 as fixed for the BLE Mesh and Thread router issues. The generated ordinary ESP32-S3
  configuration and linker map have no active BLE Mesh, Thread or TEE path. The separate TEE advisory includes
  6.0.3 in its affected versions.
  [SDK releases](https://github.com/espressif/esp-idf/releases),
  [lwIP](https://github.com/espressif/esp-idf/security/advisories/GHSA-ch63-jxm5-vmvf),
  [BLE Mesh](https://github.com/espressif/esp-idf/security/advisories/GHSA-rjvf-fxv5-x87j),
  [Thread](https://github.com/espressif/esp-idf/security/advisories/GHSA-c26h-gm53-qg83),
  [TEE](https://github.com/espressif/esp-idf/security/advisories/GHSA-49x8-xqjg-2pjg).
- **SDK network and crypto fixes — defer adoption to a verified tagged release.** The local 6.0.3
  supplicant has the older PMKSA cache lookup and lacks the EAP Request Type length check.
  The 6.1 tag changes the lookup to match the supplicant address, but the inspected fallback still
  omits the network context and the EAP length check is absent. The 6.0 maintenance branch has both checks.
  The application uses Wi-Fi STA with a WPA2-or-better personal credential and does not enable the
  Enterprise client, even though the SDK compiles support for it. PMKSA handling belongs to the active
  station path, so retain the finding for the next patch even without a reproduced failure.
  The same branch contains hardware AES-GCM fixes. AES acceleration is enabled and its GCM object is linked,
  so review those fixes against TLS configuration when selecting the release. The bundled Mbed TLS 4.1.1
  and TF-PSA-Crypto 1.1.1 remain in use. The sampled July certificate and TLS 1.2 notices list 4.1.1 as fixed.
  Keep the upgrade separate from the weather changes and check exact tagged sources, clean target/profile
  builds, STA/AP recovery and outbound HTTPS. As of the review, 6.0.4 is named in an advisory but has no
  published tag. Revisit when a fixed release is tagged, on an applicable advisory, or before release acceptance.
  [PMKSA change on 5.5](https://github.com/espressif/esp-idf/commit/1e7ba70),
  [6.0 EAP change](https://github.com/espressif/esp-idf/commit/81b757631f),
  [6.0 AES-GCM change](https://github.com/espressif/esp-idf/commit/dd816c84e6),
  [6.1 tag](https://github.com/espressif/esp-idf/releases/tag/v6.1),
  [Mbed TLS advisories](https://mbed-tls.readthedocs.io/en/latest/security-advisories/).
- **mDNS 1.11.3 — update to 1.15.1 in its own target batch.** The multicast parser is linked and initialized
  by ordinary network startup. The October name-decompression advisory is already fixed by the installed pin.
  Newer releases fix a debug-only bounds check, which is disabled here, and move packet-dependent SRV/TXT
  collision scratch off the task stack. In the pinned parser the latter requires an existing service.
  Enenra currently registers its hostname and instance name without adding a DNS-SD service, so this is
  defensive maintenance for a reachable parser, with no confirmed exploitable route in the current composition.
  Validate exact dependency changes, ordinary STA and captive AP name resolution, reconnect and heap headroom.
  [Registry release](https://components.espressif.com/components/espressif/mdns/versions/1.15.1/readme),
  [October advisory](https://github.com/espressif/esp-protocols/security/advisories/GHSA-7fpr-vjw5-2c86),
  [parser hardening](https://github.com/espressif/esp-protocols/commit/e594544c),
  [debug bounds fix](https://github.com/espressif/esp-protocols/commit/397820ad).
- **ESP-MQTT 1.1.0 — retain.** It is the latest published upstream release checked. The client is linked
  and used when configured. Revisit on a new relevant release or when repeating broker-loss/resource
  acceptance. [Upstream releases](https://github.com/espressif/esp-mqtt/releases).
- **LCD/touch stack — retain current pins and defer the minor upgrades to physical UI review.** Registry
  candidates are ST7796 1.5.0 and LVGL 9.6.0~1 versus 1.4.0 and 9.5.0. LVGL Port 2.9.0 and the
  esp_lcd_touch 1.2.1 base are still the current Registry releases checked. Keep the FT6336U Git pin and
  the resolved build-only cmake_utilities 0.5.3 while the pinned manifests require `0.*`.
  Revisit on display work with portrait orientation, touch and PSRAM/flush verification. Keep the U8g2
  Git pin for the default-excluded OLED. Tag 2.37.1 is newer, with no observed need to revalidate that
  temporary path until it is used again or an applicable fix appears.
  [ST7796](https://components.espressif.com/components/espressif/esp_lcd_st7796),
  [LVGL](https://components.espressif.com/components/lvgl/lvgl),
  [LVGL Port](https://components.espressif.com/components/espressif/esp_lvgl_port),
  [touch base](https://components.espressif.com/components/espressif/esp_lcd_touch),
  [FT6336U path](https://github.com/espressif/esp-iot-solution/tree/262d0b6ee0388c3322b36b602a65f71ed6c5594f/components/display/lcd_touch/esp_lcd_touch_ft6336u),
  [cmake_utilities](https://components.espressif.com/components/espressif/cmake_utilities),
  [U8g2 tags](https://github.com/olikraus/u8g2/tags).
- **Incorporated sensor code — retain.** The vendored Sensirion floating-point algorithm matches the
  pinned C and header hashes. Upstream tag 3.2.2 has byte-identical C and a different header, so the tag
  number alone establishes no need to change the validated estimator. Bosch BME280 SensorAPI 3.5.1 remains
  the latest published release checked for the adapted compensation math. SFA4x upstream still points at
  the audited protocol revision. Other driver source references are audit inputs rather than linked dependencies.
  Revisit these sources when reopening the associated drivers or when a manufacturer publishes a relevant correction.
  [Sensirion algorithm](https://github.com/Sensirion/gas-index-algorithm/tree/3.2.2),
  [Bosch releases](https://github.com/boschsensortec/BME280_SensorAPI/releases),
  [SFA4x source](https://github.com/Sensirion/embedded-i2c-sfa4x).

## Web, host tooling and data

| Scope | Disposition and verification boundary |
|---|---|
| Vite 8.2.2 | **Update to 8.2.6**, staying on the 8.2 line. The November RCE advisory fixes 8.2 in 8.2.5 with Rolldown 1.2.17. The 8.2.6 manifest requires Rolldown `~1.2.18`. The affected route requires a network-exposed Vite dev server. The maintained command uses `vite build` and the device serves the resulting static bundle. The October server/middleware advisories also include 8.2.2. Verify the resulting lock, TypeScript, deterministic generated assets and the full gate. [November advisory](https://github.com/vitejs/vite/security/advisories/GHSA-p4f5-76q4-ffq7), [October path advisory](https://github.com/vitejs/vite/security/advisories/GHSA-rq7h-c2jc-7f22), [8.2.6 release](https://github.com/vitejs/vite/releases/tag/v8.2.6). |
| Preact 10.29.8 and uPlot 1.6.32 | **Retain.** These are the two browser runtime entries in the lock. No matching public advisory was returned for either exact version. Preact 10.29.8 is the last published stable 10.x version checked. Defer 11.2.0 to a separate compatibility/UI task if a concrete need appears. uPlot 1.6.32 is current. [Preact registry](https://registry.npmjs.org/preact), [uPlot registry](https://registry.npmjs.org/uplot/latest). |
| Web style and build tools | **Retain** preset-vite 2.10.6 and TypeScript 7.0.2, both current in the official registry. **Defer** Tailwind and its Vite plugin 4.3.3 → 4.3.5 and daisyUI 5.7.28 → 5.7.50 until a Web style slice with visual regression checks or a relevant fix. Tailwind and daisyUI generate distributed CSS, so their build-time classification still warrants an asset/UX check. [Preset registry](https://www.npmjs.com/package/@preact/preset-vite), [TypeScript registry](https://registry.npmjs.org/typescript/latest), [Tailwind releases](https://github.com/tailwindlabs/tailwindcss/releases), [daisyUI releases](https://github.com/saadeghi/daisyui/releases). |
| Host tools | **Retain** host-only doctest 2.5.3, the latest upstream release checked. Keep the SDK's recommended Xtensa GCC 15.2, ESP Clang 20.1.1, CMake 4.0.3, Ninja 1.12.1 and OpenOCD 20260703 with the SDK. SDK Python tools follow its requirements and version constraints. esptool 5.6.0 exists upstream but should not be upgraded independently. EIM 0.20.1 is the observed host installer and matches the latest checked release. Node/npm, shell and system Python are host installations, with compatibility governed by the existing workflow. [doctest](https://github.com/doctest/doctest/releases/tag/v2.5.3), [SDK recommendations](https://github.com/espressif/esp-idf/blob/v6.0.3/tools/tools.json), [esptool](https://github.com/espressif/esptool/releases), [EIM](https://github.com/espressif/idf-im-ui/releases). |
| IANA 2026c | **Update to 2026f** in a separate generated-data batch. The checked-in Winnipeg/Canada Central rules still recur on DST while 2026e adopts year-round UTC−05. Verify changed Canadian and Cuba outputs and generated catalogue/resource bounds. Cuba's temporary rule spans the two calendar years, so check what the existing single POSIX footer can represent and record any limitation. UTC, persisted zone IDs, and station weather semantics remain independently owned. [IANA release history](https://www.iana.org/time-zones/releases). |

## Coverage and handoff

Verified the local SDK version, selected pinned-source fixes, generated ordinary config and existing map, managed
and vendor pins, public upstream releases/advisories and npm direct pins. The 174-entry npm lock includes
platform-specific optional packages. The public advisory feed was rate-limited before completing transitive
coverage, and the direct checks cover a subset of the graph. Complete the lock-wide public advisory match in the
Web patch packet. No project lockfile or dependency graph was uploaded. This review also leaves binary Wi-Fi/PHY
internals, a comprehensive system-host audit and unfixed-code runtime reachability outside verified coverage.

Start `DEPENDENCY-WEB-PATCH-02` before `WEATHER-CONTRACT-01`. Apply the mDNS and IANA batches separately
before the next connected acceptance or soak baseline. Track SDK source fixes at the next tagged release.
All target acceptance still requires the ordinary owner-authorized flash step.

Review validation is limited to the context/link audit, exact version and source checks, and diff whitespace.
