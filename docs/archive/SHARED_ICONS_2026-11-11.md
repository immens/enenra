# Shared presentation icons

`SHARED-ICONS-01` implements `UI-039`, `UI-010`, `UI-026` and `WEB-004` under `DEC-196`.
The owner accepted MDI plus Weather Icons, outline variants where available, original/custom SVG
sources and deterministic generation. No new metric, quality meaning or screen layout is introduced.

## Sources and component assessment

- Use selected MDI SVG 7.4.47 artwork and Erik Flowers Weather Icons 2.0.12 artwork. Retain original
  files, upstream archive/file SHA256 pins, source credits and applicable licence texts.
- Use the exact-lockfile `@resvg/resvg-wasm` 2.6.2 host renderer. It has no npm runtime dependencies;
  its WebAssembly, SVG decoder and font support are absent from firmware and browser assets.
- Adapt existing Vite/gzip embedding and CMake resource hooks. Web uses a local SVG sprite;
  the display uses normal LVGL 9.5.0 A8 image descriptors and stock image widgets.
- Inspect the pinned Espressif `esp_lvgl_port` 2.9.0 image helper before implementation. Reject its
  conversion helper because configure installs unpinned `pypng`/`lz4` packages. LVGL's Python
  converter also imports those packages for this uncompressed use. A short template extracts the
  ready renderer's alpha plane; it does not implement an SVG renderer.
- The November 10 dependency review is due again on December 10. Only the pinned host
  renderer and selected artwork were added.

## Structure and initial integration

[`firmware/presentation/icons/`](../../firmware/presentation/icons/README.md) owns `catalog.json`,
`sources/{mdi,weather,custom}`, `licenses/` and shared generation hooks. There are 41 semantic names
and 34 original SVGs. Aliases share a single sprite symbol and raster mask. Custom artwork has a
documented source/provenance path; no generated binary array is checked in.

The generator rejects invalid paths/hashes/sizes, colliding names, external references, executable SVG
content and non-monochrome paint. Root outline paint and upstream optical padding are preserved.
Generation writes only changed outputs, and ordinary generation never downloads source artwork.
The explicit source-fetch utility verifies both pinned archives and each selected SVG before replacement.

Web consumes metric, quality and weather icons through one typed presentation component/map. Text
remains visible, so current SVG uses are decorative for assistive technology. The primary display
starts with the four existing group headings. Colours follow existing presentation tokens.
Daytime-specific weather artwork is illustrative until a reliable day/night context is supplied.

## Resource estimate and observed build result

The pre-implementation estimate was four 24-pixel alpha masks: 4 × 24 × 24 = 2,304 const bytes,
plus descriptors and four stock LVGL image widgets. Other catalogue masks need not enter the image.
No recurring RTOS object, on-device renderer or full icon font is added.

The ordinary linker map and ELF symbols confirm exactly four pixel arrays, each 576 bytes in const
read-only data. Weather/status masks are absent from the linked display resources.

| Output | Size | Change from the preceding ordinary icon-free image |
|---|---:|---:|
| Ordinary application | 1,852,992 B | +16,784 B |
| Protected-storage application | 1,861,968 B | — |
| No-sensors application | 1,778,448 B | — |
| Combined gzip Web assets | 90,099 B | +14,119 B |

Most application growth is the Web sprite and its typed name mapping. The totals include all
changes and build metadata.

## Acceptance

- `python3 -m unittest discover -s tools/tests -p test_icons.py`: five tests passed, including source
  integrity, alias deduplication, SVG rejection, custom outlines and unchanged-output timestamps.
- `./tools/check-web-assets.sh`: byte-identical Web assets, semantic exports and display headers from
  two independent build roots.
- `./tools/check.sh full --metrics`: all 14 stages passed, including normal/sanitized host tests,
  formatting/policy, Clang-Tidy, Web assets, ordinary/protected-storage builds and driver/OLED profiles.
  Gate elapsed 322 seconds; captured stage output 3,065 bytes.
- Real-browser source preview at 1280 × 900 and 390 × 850: metric/quality artwork rendered with visible
  labels and no horizontal overflow. A temporary catalogue page rendered all 41 semantic names.
  This did not exercise a successful live provider response or change target settings.
- `./tools/display-simulator.sh capture`: portrait 320 × 480 screen rendered all four group icons.
  Screenshot capture previously read SDL's undefined post-present backbuffer and returned black.
  Capture now reads the configured single RGB565 LVGL buffer through its public API.
- `./tools/idf.sh build`: the settled no-change rebuild retained both the application SHA256 and
  generated image timestamp. Source/header changes still trigger normal incremental regeneration.
- `./tools/check-context.sh audit` and `git diff --check` passed. The live-context total is
  4,417 of 4,600 words; no exact duplicate-prose candidate was reported.

Fresh Clang-Tidy preparation now materializes both generated token and icon headers. Build/clean hooks
track source SVGs and remove generated outputs. Node dependency directories are excluded from image
timestamp inputs.

The icon and Web grouping changes were flashed together. The real LAN browser rendered
metric, quality and weather artwork; [target evidence](WEB_STATUS_GROUPS_2026-11-11.md#target-deployment-and-acceptance)
records the matching application and bounded resource observations. Physical-panel size/readability
and sustained resources remain part of display/assembly acceptance.
