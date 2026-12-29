# Dependency review, 2026-12-29

Reviewed `c8d7ab9a` under [DEC-180](../ENGINEERING_BASELINE.md#scheduled-dependency-maintenance-dec-180).
The [manifests and locks](../../CONTRIBUTING.md#updating-dependencies) and
[notices](../../THIRD_PARTY_NOTICES.md) remain authoritative. The initial trials
used isolated copies. [Adoption](#adoption) records the subsequent changes and checks.

## Update the host component manager

The ESP-IDF environment initially used IDF Component Manager 3.1.2. The
[3.1.3 release](https://github.com/espressif/idf-component-manager/releases/tag/v3.1.3)
fixes archive extraction, validation of all downloaded files against the lock,
configuration selection and manifest hashing. These operations run on the build host.
The cached constraints stopped at 3.1.2. The current
[Espressif 6.1 constraints](https://dl.espressif.com/dl/esp-idf/espidf.constraints.v6.1.txt)
allow 3.1.3. Refresh the SDK environment through its installer and verify the
resolved version on each builder, including CI. Avoid a manual SDK source patch.

- Verified the [PyPI wheel](https://pypi.org/project/idf-component-manager/3.1.3/)
  against its published SHA-256 and loaded it from a temporary directory on Python
  3.15.3. Its full-directory validator accepted all seven installed Registry
  components against `dependencies.lock`. All 3,422 listed file checksums also matched.
- In a fresh checkout, `./tools/idf.sh build` and
  `./tools/check-ordinary-target.sh --require-defaults` passed. The locks, generated
  configuration, embedded Web arrays and 1,887,600-byte image size matched the
  ordinary baseline at `ef85db18`.
  Trial ELF SHA-256 was `eb0d2e087a78debc5dd6cd4e1c6ddcb7cd5b7db7efc75457a0b36f62197b5778`.

## Retain firmware inputs

- [ESP-IDF 6.1.1](https://github.com/espressif/esp-idf/releases/tag/v6.1.1)
  matched the latest stable release and its tag commit. All 28 recursive submodules
  matched the checkout. The ordinary link map includes Wi-Fi, PHY, supplicant,
  lwIP, ESP-TLS and Mbed TLS. Retain the SDK's forks and tool versions together.
  The reviewed [SDK notices](https://github.com/espressif/esp-idf/security/advisories)
  include a [DNS advisory](https://github.com/espressif/esp-idf/security/advisories/GHSA-ch63-jxm5-vmvf)
  listing older affected SDK versions. Bluetooth, Thread and TEE are outside
  the active station paths. Check the next SDK patch and new advisories under DEC-180.
- Seven [Registry](https://components.espressif.com/) records matched the latest
  versions and lock hashes. The 13 files of the FT6336U Git component matched both
  the pin and upstream master. Keep the existing CMake override while the two LCD
  manifests still request 0.x. Recheck with the next display component change.
  The map confirms linked mDNS, MQTT, LVGL, port, panel and touch objects.
  The [mDNS fix](https://github.com/espressif/esp-protocols/security/advisories/GHSA-7fpr-vjw5-2c86)
  predates the pin. The four December [LVGL notices](https://github.com/lvgl/lvgl/security/advisories)
  list the installed 9.6.1 as patched.
- The [Sensirion](https://github.com/Sensirion/gas-index-algorithm/tree/3.2.2)
  C, header and licence blobs matched the tag. The [Bosch source](https://github.com/boschsensortec/BME280_SensorAPI)
  still points to the reviewed revision. Keep the adapted formulas, the font
  inputs, MDI, Weather Icons and renderer. The existing icon hashes passed the
  double build. [IANA](https://www.iana.org/time-zones) still lists 2026f.
  Revisit on upstream changes or the next DEC-180 review.

## Web and host tools

**Retain** Preact, uPlot, Tailwind, its Vite plugin, daisyUI and the icon renderer.
Their exact versions matched npm latest. Verified the optional
[Tailwind WASI archive](https://registry.npmjs.org/@tailwindcss/oxide-wasm32-wasi/4.3.5)
against the locked SHA-512 and all six embedded versions. Four helpers trail
npm latest. The archive owns wasi-threads, wasm-runtime, wasm-util and tslib.
Recheck at the next Tailwind release. These are build inputs.

[Vite 8.4.6](https://github.com/vitejs/vite/blob/v8.4.6/packages/vite/CHANGELOG.md)
includes asset handling fixes and changes the bundler to
[Rolldown 1.6](https://github.com/rolldown/rolldown/releases/tag/v1.6.0).
The December [legacy plugin notice](https://github.com/vitejs/vite/security/advisories/GHSA-5wmx-27cc-3x7g)
concerns an absent plugin.

- Tested Vite 8.4.6, Rolldown 1.6.0, its required OXC types 0.164.0 and
  magic-string 1.5.4 on Node 26.15.1. Compressed arrays changed from 109,072 to
  108,898 bytes. The JavaScript and HTML changed. CSS and SVG files matched.
- Separately tried [TypeScript 7.1.2](https://github.com/microsoft/TypeScript/releases/tag/v7.1.2).
  Type checking passed with both compilers. Adding 7.1.2 left the new arrays
  byte-identical. The combined candidate passed `./tools/check-web-assets.sh`,
  including fixtures and two reproducible builds.
- Retain the SDK-recommended GCC, ESP Clang, CMake, Ninja and OpenOCD installations,
  the current CI action majors and host doctest 2.5.3 (header and licence hashes
  matched). Keep CI formatting on the SDK's Clang major. Defer npm 12 because
  its Node minimum exceeds supported 22.13.0. Reconsider host pins at the next
  SDK or Node baseline review.

## Coverage limits

Matched names, versions and SemVer intervals locally against the
[public npm OSV archive](https://osv-vulnerabilities.storage.googleapis.com/npm/all.zip)
(234,942 records, SHA-256 `150ffe3bd0bee0e8dee2280bbfbae0cb12bdbcccf3d7665ac1dd1c1f77d01280`).
No active matches for the 99 original or 100 updated entries across both locks.
Public advisory coverage is incomplete. Private notices, opaque radio internals
and unrelated host software were outside scope. No hardware run took place.
The [checkpoint](README.md#dependency-review-checkpoint) retains the network trials.

## Adoption

Refreshed the local ESP-IDF 6.1.1 Python environment under Espressif's constraints.
Only Component Manager changed, from 3.1.2 to 3.1.3. `pip check` passed. The SDK
and firmware component lock stayed unchanged. The successful [CI run for
`238e2ea2`](https://github.com/immens/enenra/actions/runs/52622371611) also
installed Component Manager 3.1.3.

Updated Vite from 8.4.4 to 8.4.6 and TypeScript from 7.0.2 to 7.1.2 with the
reviewed Rolldown, OXC and magic-string versions above. Both
[clean firmware profiles](../RELEASE_EVIDENCE.md#clean-build-resources) passed.

- `./tools/check-web-assets.sh` produced identical output on repeated builds
  within each Node version. The five gzip streams totalled 109,256 bytes on
  Node 22.13.0 and 108,898 bytes on 26.15.1. All five decompressed files
  matched byte for byte across versions.
- Chromium 160 at 1440 × 900 and WebKit 27.2 at 390 × 844 rendered the built
  assets with synthetic station and history responses. Both showed summary
  trends and interval details on the daily CO₂ chart by click or tap.
  Navigation and the Expert switch worked with other API routes returning 503.
  No uncaught page errors or horizontal overflow appeared.
- The [station check](../WORK_HISTORY.md#web-bundle-on-the-station) covers the
  deployed bundle and a browser tab opened before the update.
