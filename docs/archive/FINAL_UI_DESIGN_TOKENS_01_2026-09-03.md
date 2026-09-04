# Shared presentation tokens — delivery evidence

Date: 2026-09-03. Requirements: `WEB-004`, `UI-026`, `UI-033`; accepted scope: `DEC-164`.
No new product decision or SRS revision. No target access, configuration mutation or flash.

## Result and boundaries

- `firmware/presentation/design_tokens/tokens.json` owns 40 existing screen colors, six alpha overlays,
  five current Web corner radii and the future Daisy theme bindings/geometry. Existing close-but-distinct
  shades are preserved, not silently redesigned. Its adjacent guide is the maintenance entry point.
- A flat Python-standard-library emitter validates input and generates CSS variables, a custom Daisy
  theme and dependency-free RGB888 C++ constants. It has no reference graph, theme inheritance, expression
  evaluator, plugin system or browser runtime. Unchanged files retain their timestamps.
- Current CSS consumes generated variables; uPlot resolves its three colors from the same stylesheet
  when constructing a chart. Vite generation and target CMake dependencies include the source and emitter.
  Independent Web builds generate independent token trees. Standalone display exports use the same tool.
- No Tailwind/Daisy dependency or class migration occurred. The generated Daisy theme is not yet compiled
  by Daisy; that integration and its exact pins/licenses belong to `WEB-UI-TAILWIND-DAISY-01`.
- RGB physical drive/gamma values and OLED are unchanged. Screen tokens do not select final display layout,
  fonts, transport, pixel format or physical contrast/readability. `Q-UI-001` / `Q-UI-003` remain open.

## Existing-component assessment

Completed before implementation:

- **Use:** pinned ESP-IDF v6.0.2 CMake dependency flow and existing Vite/CSS facilities. SDK
  `tools/cmake/utilities.cmake::target_add_binary_data` and the `http_server/file_serving` example embed
  existing data; they do not translate project tokens. Existing compressed HTTP embedding is unchanged.
- **Reject for this task:** official
  [Espressif esp_lvgl_port 2.9.0](https://components.espressif.com/components/espressif/esp_lvgl_port/versions/2.9.0/readme)
  owns LVGL display/input runtime and tasks, not host-side Web/display token translation. It remains a
  candidate for the actual display task, not a dependency of this data-export step.
- **Reject for this flat source:** [Style Dictionary formats](https://styledictionary.com/reference/hooks/formats/)
  provide reference/transform graphs and CSS export, but custom Daisy/C++ output still needs project formats.
  The [reviewed manifest](https://github.com/style-dictionary/style-dictionary/blob/main/package.json)
  identified 5.5.2 with Node >=22, exceeding the current Web Node minimum. A flat emitter avoids a new host
  package graph without implementing those general facilities. Reassess for imported/aliased multi-theme
  sources; do not grow a substitute framework.
- **Adapt format only:** the official [Daisy theme contract](https://daisyui.com/docs/themes/) supplies the
  required theme-property names. No upstream implementation/assets were copied and no package was added.

## Verification and cost

- Six new Python tool tests are part of the existing quick/full gate. They cover invalid types/ranges,
  duplicate keys, missing/unknown bindings, C++ name collisions, stable generation/timestamps, source-change
  propagation to all outputs, exported Web references and ordinary text/content contrast pairs.
- The generated header compiles independently with C++20, warnings as errors, exceptions/RTTI disabled;
  every exported constant is compared against the source by `static_assert`.
- Expanding all token substitutions reproduces the complete prior `style.css` values exactly. No geometry
  or state-selector behavior was changed. The Web double build compares both token trees and compressed
  distributions byte-for-byte.
- `./tools/check.sh full` passed from cleanup through normal/sanitized host tests, formatting/policy/tool
  tests, Clang-Tidy, protected target, Web and fresh default/no-sensors profile builds.
- Embedded Web: **65,413 bytes**, +495 versus 64,918. Default/protected/no-sensors images:
  **1,386,576 / 1,395,280 / 1,285,344 bytes**, +496 each. No new MCU task, buffer, allocation, request,
  runtime palette table or recurring computation. Unused constexpr display colors are not linked.
- Synthetic Chromium browser checks covered 1280/390 px, chart/gap, valid/degraded/unavailable tiles,
  all diagnostic tones, focused input, select, disabled/pending/error feedback and expanded maintenance
  controls. Both before/after full-page PNG pairs were byte-identical; no horizontal overflow.
  Across 98 elements, computed-style comparisons found only two equivalent `background-position`
  serializations (`0% 0%` versus `0px 0px`). Screenshots were also visually inspected.
- Initial synthetic data omitted a required device address; that fixture was corrected before acceptance.
  The in-app automation binding was unusable; QA used a temporary headless Chromium through Playwright CLI.
  This is not physical iOS captive-browser, final-display, or live-station acceptance.
- Preview servers now bind loopback port `0` and report the selected port. No fixed `8080` remains in
  maintained tooling. The preview server and Playwright session were stopped after QA.

Next: the separately planned bounded Tailwind/Daisy migration. Deploy only after owner authorization.
