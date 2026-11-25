# CPU-only display comparison and optimization references

Task: `DISPLAY-CPU-COMPARISON-01`; requirements `UI-023`/`030`, `DIAG-007`/`008`/`015`, `ARCH-017`.
This is diagnostic evidence; ordinary build defaults and product behavior remain unchanged.

## Controlled variant

Owner authorizes CPU 160→240 MHz, retaining the native LVGL monitor from the
[160 MHz measurement](DISPLAY_SCROLL_PERFORMANCE_2026-11-18.md). Use the pinned ESP-IDF 6.0.3 native
ESP32-S3 CPU Kconfig; no component or custom clock code is needed. Dependency review remains due December 10.

Preserve the baseline configuration, ELF/bin, samples and metadata under the ignored diagnostic build.
Rebuild that directory incrementally. Generated configuration differs only in three CPU choice keys and
their three native compatibility aliases. SPI remains 40 MHz, PSRAM 80 MHz, buffers 2x320x20 RGB565,
refresh period 33 ms, and task affinity/layout unchanged. No NVS erase or ordinary-image overwrite.

Build and application flash passed; image size remains 1,841,744 bytes. Runtime API confirms CPU
240 MHz and the ELF digest.
Serial received native monitor records before the repeat-scrolling cue. The owner completed scrolling;
capture stopped at 204.715 seconds with 634 records. Ordinary configuration/images remain unchanged.

No storage/task is added. CPU-bound work could shrink by up to one third; SPI, memory and scheduling
limit that estimate. Power was not measured. No password record/work factor changes; adopting a new
ordinary CPU default also requires the baseline credential-verification timing check.

## Observed comparison

Use the baseline sustained-redraw filter: scroll-labelled windows with at least two redraws and equal
redraw/refresh counts. The two manual runs differ in gestures/content, so this is indicative evidence,
not a repeatable benchmark. Medians below use the midpoint for even sample counts.

| Metric | CPU 160 MHz | CPU 240 MHz |
|---|---:|---:|
| Selected native windows | 44 | 24 |
| Median refresh rate | 7 FPS | 8 FPS |
| Middle 50% refresh rates | 7–8 FPS | 8–9 FPS |
| Median refresh wall time | 113 ms | 100 ms |
| Median render elapsed time | 104 ms | 89 ms |
| Median flush calls/waits | 11 ms | 9 ms |

Rendering is about 14% shorter; refresh time about 12% shorter. A 50% CPU-clock increase did not
produce proportional improvement. This supports a memory/buffer comparison but does not prove a
PSRAM bottleneck. DMA overlaps rendering, and native elapsed render time includes preemption.
An alternate filter requiring two redraws without equal refresh counts gives median FPS 8→9.

At roughly 203 seconds, internal heap free/minimum was 111,543/42,888 bytes; largest free block
31,744 bytes. PSRAM free/minimum was 8,107,368/8,102,284 bytes. These are short-run diagnostics,
not a worst-case headroom guarantee. Moving both draw buffers would cost 25,600 internal bytes,
leaving only about 17 KiB if other allocations remained equal. Check suitable DMA blocks and peak
network/TLS demand before adopting that change. The ordinary image previously showed a lower minimum.

No LVGL warning/error was observed. As in the baseline, one SCD30 zero-CO2 limited-accuracy warning
appeared; it is not evidence of a new CPU-frequency regression. Sensor investigation remains separate.
CPU 240 MHz remains installed only as the diagnostic variant; no further flash or tuning was performed.

## Display optimization reference

The [video](https://www.youtube.com/watch?v=K42VbYoDgjU) was unavailable for review. The analysis used the [driver repository](https://github.com/garagetinkering/ST7701-ESP32-Driver-for-LVGL9.2)
and pinned project/native sources instead. No external code is copied or incorporated.

- [Display_ST7701.cpp](https://github.com/garagetinkering/ST7701-ESP32-Driver-for-LVGL9.2/blob/main/Display_ST7701.cpp)
  configures SPI controller commands followed by a parallel RGB pixel interface, PSRAM frame buffers
  and an internal bounce buffer. Its scanout topology differs from this station's SPI pixel transport.
- [LVGL_Driver.cpp](https://github.com/garagetinkering/ST7701-ESP32-Driver-for-LVGL9.2/blob/main/LVGL_Driver.cpp)
  uses internal DMA-capable draw buffers and partial rendering. Those techniques are relevant references;
  the immediate flush-ready call is not a replacement for our asynchronous SPI completion callback.
- Use installed [esp_lvgl_port 2.9.0](https://components.espressif.com/components/espressif/esp_lvgl_port/versions/2.9.0/readme)
  and [LVGL 9.5 display facilities](https://docs.lvgl.io/9.5/main-modules/display/setup.html).
  Existing SPI DMA, two draw buffers and partial/dirty-area rendering are already enabled. Diagnostic
  labels suppress equal text updates and body backgrounds are opaque. Scrolling still changes a large area.

Possible next buffer comparison retains dimensions but moves draw buffers into internal DMA RAM:
25,600 more internal bytes and 25,600 fewer PSRAM bytes. Check boot minimum and suitable free blocks
before adopting it; observed internal-heap headroom is limited. An extra buffer cannot remove rendering
cost or the SPI bandwidth ceiling, so do not add triple buffering merely because the RGB example uses it.
Buffer changes and further profiling remain separate from this CPU-only measurement.
