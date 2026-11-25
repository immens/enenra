# Partial draw-buffer size comparison

Task: `DISPLAY-BUFFER-SIZE-01`; requirements `UI-023`/`030`, `DIAG-007`/`008`/`015`, `ARCH-017`.
`Q-HW-002` remains open; no permanent default is selected.

## Controlled variant and native facilities

Owner authorizes two PSRAM draw buffers of 48 full-width rows, compared with the preserved
[PSRAM/240 MHz 20-row baseline](DISPLAY_CPU_COMPARISON_2026-11-18.md). CPU remains 240 MHz, SPI
40 MHz, PSRAM 80 MHz, RGB565 swapped, two buffers, native monitor and 33 ms refresh period.
Layout, affinity, queue depth, touch and NVS remain unchanged. The intervening
[internal-buffer run](DISPLAY_INTERNAL_BUFFERS_2026-11-18.md) is preserved separately, not used as
the size-only baseline.

Use installed LVGL port 2.9.0 native partial buffers and IDF 6.0.3 SPI DMA. Inspected allocation,
target size derivation and native LCD SPI PSRAM detection/transport flags. No allocator, dependency,
task or full framebuffer is added. Two buffers use 61,440 PSRAM bytes, +35,840 versus the baseline;
larger SPI maximum-transfer size adds small native DMA-descriptor overhead. Fewer chunks may reduce
per-chunk rendering/transport work; no performance gain is assumed.

The temporary target-adapter override changes only `kDrawBufferRows` from 20 to 48. Both LVGL buffer
size and SPI maximum-transfer size derive from it. SPI transfer maximum becomes 30,720 bytes; clock
and queue remain unchanged. SDK configuration is byte-identical. Formatting/build/application flash
pass, image size remains 1,841,744 bytes. Source is restored after flash and its original hash verified.
Do not rebuild/flash restored source before measuring: it would select the ordinary 20-row setting.

## Deployment evidence

Runtime ELF matches the local build and CPU is
240 MHz. Native serial records were received before the owner-scrolling cue. The owner completed
scrolling; capture stopped after 235.845 seconds with 743 records.
Ordinary source/configuration and ELF/bin remain unchanged; no settings/inventory erase occurred.

At about 20 seconds, internal heap free/minimum is 88,115/40,700 bytes, largest free block 31,744 bytes.
PSRAM free/minimum is 8,071,528/8,066,444 bytes. Free PSRAM is exactly 35,840 bytes below the preserved
20-row PSRAM run, consistent with the intended buffer growth. Internal-heap snapshots have different
boot ages/background activity; they are not a controlled delta or a sustained peak guarantee.

Validation uses exact source/config comparison, pinned formatting, target build/flash, runtime ELF/CPU,
memory and live native serial. No host/profile matrix is repeated for this temporary constant-only
experiment; no production source change remains. Capture/evidence files stay ignored or temporary.

## Observed comparison

Compare against the preserved PSRAM/240 MHz 20-row run. Select scroll-labelled windows with at least
two redraws and equal refresh/redraw counts; use midpoint medians for even counts.

| Metric | 20 rows | 48 rows |
|---|---:|---:|
| Selected windows | 24 | 25 |
| Median refresh rate | 8 FPS | 11 FPS |
| Middle 50% refresh rates | 8–9 FPS | 10–11 FPS |
| Median refresh wall time | 100 ms | 75 ms |
| Median render elapsed time | 89 ms | 66 ms |
| Median flush calls/waits | 9 ms | 12 ms |

Median FPS is about 38% higher and render time about 26% shorter in these manual runs. The broader
two-redraw filter gives median FPS 9→12 and render 89→65 ms. Gestures/content are not deterministic;
this remains indicative evidence rather than a repeatable benchmark. Flush counters are blocking time,
not complete on-wire duration; DMA overlaps rendering. Reduced per-chunk work is consistent with the
result, but no per-function profile proves the exact cause.

At about 238 seconds, runtime ELF/CPU still match. Internal heap free/minimum is 102,127/40,272 bytes,
largest free block 31,744 bytes; its historical headroom remains degraded. PSRAM free/minimum is
8,071,528/8,066,444 bytes, healthy. The added 35,840 PSRAM bytes are consistent with buffer growth;
these short runs do not establish sustained worst-case headroom.

No LVGL warning/error was observed. As in the preceding variants, one SCD30 zero-CO2 limited-accuracy
warning appeared roughly two minutes after boot. Sensor investigation remains separate.

The 48-row PSRAM variant is the strongest candidate tested so far. It remains installed diagnostically;
ordinary source/defaults/images remain unchanged. No further build or flash occurred. Owner physical
review and the existing CPU/credential-verification timing gate are needed before ordinary-default
promotion; no permanent memory-placement decision or soak acceptance is claimed.
