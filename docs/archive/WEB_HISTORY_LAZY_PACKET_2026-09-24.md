# Lazy full-day Web history

Completed: 2026-09-24

Requirements: `HIST-001` through `HIST-008`, `WEB-004`, `WEB-006`, `WEB-009`, and `TEST-028`.

## Scope and disposition

The fixed ten-column, 288-bucket PSRAM history ring remains unchanged. A query-free `GET /api/history`
now returns only the fixed metric catalogue and retained-sample availability. Exactly one
`metric=<stable-id>` selects that metric's complete retained 24-hour series; optional
`buckets=1..288` retains the bounded suffix facility. The bundled Status client waits for a ready model,
loads the catalogue, chooses the highest-ranked available metric, and lazily fetches only that series.
Selection changes and page/visibility transitions cancel superseded work; the active series refreshes no
more often than every five minutes. Historical-only choices remain visible and wholly empty capabilities
remain hidden.

This project-specific projection reuses the allocation-free JSON writer, synchronous ESP-IDF chunk
transport, Preact `fetch`/`AbortController` path, and pinned uPlot renderer. No plausible Espressif registry
component owns this private projection, so no dependency, task, route family, cache, allocation, storage,
or persistence mechanism was added.

## Resource estimate and result

Storage remains ten fixed columns by 288 five-minute buckets. A catalogue request reads at most 2,880
fixed aggregate headers; a selected response reads and encodes at most 288 aggregates. The browser retains
one selected series. The embedded Web bundle is 73,632 bytes, 780 bytes larger than the preceding bundle.

## Acceptance evidence

- `./tools/check.sh full` passed all 38 normal and sanitized host tests, formatting, policy/portability,
  Clang-Tidy, deterministic Web assets, ordinary/protected-storage targets, and driver/OLED profiles.
- Images: ordinary 1,816,720 bytes; protected storage 1,825,216 bytes; no sensors 1,741,184 bytes.
- The ordinary image was flashed through `<serial-port>` without erasing NVS and booted normally.
- On target, catalogue response: HTTP 200, 847 bytes, `series:null`; selected CO2 response: HTTP 200,
  1,058 bytes with one post-boot bucket; range-only `?buckets=36`: HTTP 400; selected one-bucket
  temperature suffix: HTTP 200. Catalogue and selected responses used distinct selector-bearing ETags.
- The live Status UI at 677 by 781 pixels showed `Last 24 hours`, offered only currently or historically
  available capabilities, and changed from CO2 to Temperature while preserving the chart. Responsive
  source/build checks passed. A second automated 1440/390 browser run was not performed because the host
  has no Chrome distribution; installing a browser was not justified for this bounded acceptance gap.
