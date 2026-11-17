# Catalogue-driven Web and display summaries

Task: `CATALOG-SUMMARY-RENDERING-01` — `UI-040`, `UI-038`, `WEB-012`, `DEC-199`.

## Scope and component assessment

Replace fixed summary slots and independent UI membership lists with the shared catalogue's eligible
collection and groups. Keep the existing measured-CO2/eCO2 and VOC-Index/tVOC alternatives, independent
pollutants, expected/unavailable readings, source quality, hardware faults and evaluator results.
Diagnostics, history storage/retention, assessment, acquisition, MQTT and persistent settings are unchanged.

Use the existing pinned LVGL 9.5.0 flex, scrolling, label and chart facilities, reviewed in its
`examples/layouts/flex` and `src/core/lv_obj_scroll.h`; the
[official registry entry](https://components.espressif.com/components/lvgl/lvgl/versions/9.5.0)
confirms the existing dependency. The esp_lvgl_port 2.9.0 target adapter and ESP-IDF 6.0.3 remain unchanged.
Use the existing Preact/daisyUI cards/badges and uPlot rather than another UI framework. Catalogue
orchestration is project-specific; no registry component can own Enenra's capability and assessment policy.
No dependency or functional build flag is added. The dependency checkpoint remains current until 2026-12-10.

## Implementation and ownership

- [Catalogue](../../firmware/presentation/environment_summary/include/enenra/presentation/metric_presentation.h)
  is now constexpr so eligible totals, per-group capacities and offsets follow the same table at compile
  time. It checks completeness, order and group validity. No independent metric maximum is maintained.
- [Shared selector](../../firmware/presentation/environment_summary/environment_summary/environment_summary.cpp)
  walks eligible entries in catalogue order, deduplicating the existing alternative chains. Its bounded
  collection replaces eight named fields. A new eligible observed/expected numeric capability joins its
  group without another membership list; labels, units and assessment/history disposition still require
  explicit integration. Expected unavailable readings keep their identity. A hidden reading is not removed
  from the complete model or unrelated consumers.
- The same component exposes the existing contributing per-reading assessment lookup, previously private
  to Web serialization. It returns a borrowed evaluator result rather than computing thresholds.
- [Web Status](../../firmware/web/src/StatusSummary.tsx) consumes the selected array and explicit group-name
  mapping. Larger groups span the desktop grid, reading columns wrap at responsive breakpoints, and
  source-quality/proxy/hardware cues remain separate from assessment. Compact trend requests depend on
  selected gas/particle entries supported by history, without a per-metric whitelist. The selected
  24-hour chart remains unchanged.
- [Display projection](../../firmware/presentation/display/display/display_main_projector.cpp) fills group
  spans from the same selection, including independent HCHO. A card's tone uses the worst existing
  current contributing assessment; this is a presentation cue, not a new exposure/overall score.
- [Display view](../../firmware/presentation/display/include/enenra/presentation/display_main_view.h)
  stores one flat bounded metric array and one flat trend array. Group spans are computed from owned
  storage, so queue copies contain no borrowed pointers. The previous 2,048-byte target view guard is
  retained instead of increasing it to accommodate four padded arrays.
- [LVGL composition](../../firmware/presentation/display/display/display_ui.cpp) creates only groups with
  nonzero catalogue capacity. Native column flex compacts hidden groups, two columns accommodate multiple
  reading rows, and native vertical scrolling retains content beyond the portrait viewport. Existing
  fixed objects are updated rather than recreated each generation. A smaller uniform reading/header
  layout avoids wrapping the overall status into the recommendation.

The private station API now uses `summary: null` during startup and otherwise a catalogue-ordered array
of `{metric, group, proxy}`. Firmware and bundled Web change together; no legacy reader or compatibility
schema is retained. `metrics[]` remains complete and keeps the static metadata added in the previous change.
The current NVS configuration schema is unchanged.

## Resource estimate and checks

The initial estimate allowed a few KiB of fixed view/mailbox data and a similar number of bounded LVGL
labels. Flattening the view avoids reserving the largest group capacity in every card: the 64-bit host
view is 1,832 bytes, and the target's existing 2,048-byte compile-time guard passes. Queue depth, task
placement, cadence and PSRAM ownership are unchanged. No project-owned allocation or new task is added.

The simulator reports approximately 26.5 KiB incremental UI-pool use and 32.8–33.1 KiB total use across
ordinary/startup/sparse/fallback/fault/overflow fixtures. These are host observations, not measurements
of target heap or a final hardware acceptance. The maintained target's 64 KiB LVGL pool is unchanged.

Existing host suites cover generic collection/fallback/deduplication/order, expected/hidden readings,
per-reading assessment serialization, independent display HCHO and copied group-span ownership. The
existing Web test covers an additional history-supported gas without extending a metric whitelist.

The production Web component was checked in a real browser at 390 and 1,280 px with built local SVG
assets. Full, fallback, stale/device-fault, sparse, empty and startup fixtures retained correct labels
and cues without horizontal overflow. Six supported pollutant charts loaded; comfort had no chart.
The generic grid replaced the old subgrid that stretched rows and neighboring cards.

Portrait SDL fixtures rendered full, startup, sparse, fallback, fault and capacity-bound overflow states.
An offscreen test used public LVGL scroll APIs on the overflowing container: its 54-pixel range was
reachable, with final scroll position 54 pixels. No production test-only seam was introduced. Physical
touch/display acceptance remains for the next owner-authorized deployment; this task does not flash.

`./tools/check.sh full --metrics` passed all 14 stages, including 38 normal/sanitized host suites,
Clang-Tidy, byte-identical Web/icon generation, the incremental ordinary/protected target checks and
fingerprinted driver/OLED exclusion evidence. Profile resource variants were not rebuilt for size
comparison; the following comparison is between ordinary images only.

- Ordinary image: 1,787,472 bytes, down 69,872 bytes from the preceding checked catalogue image
  (1,857,344 bytes). Removing the unused 40-pixel font accounts for the dominant saving; the previous
  linked map attributed 70,177 allocated bytes to that font.
- Embedded compressed Web assets: 92,456 bytes, down 49 bytes from 92,505.
- Gate elapsed: 86.6 seconds; captured output: 1,983 bytes. Context audit and patch whitespace passed.

The prepared image has not been flashed. Physical touch/scroll, final display readability and sustained
target resources remain deployment checks; the browser and offscreen evidence does not replace them.
