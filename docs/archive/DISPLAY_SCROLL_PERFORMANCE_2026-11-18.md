# Native display scrolling measurement

Task: `DISPLAY-SCROLL-PERFORMANCE-01`. Requirements: `UI-023`/`030`,
`DIAG-007`/`008`/`015`, `ARCH-017`. This is diagnostic evidence, not a product requirement.

## Scope and component assessment

Use pinned LVGL 9.5.0 sysmon/performance logging through the existing Espressif LVGL port 2.9.0.
Inspected native `lv_sysmon.c`, `lv_refr.c`, display registration, logging/Kconfig and the port flush
callback. No custom profiler, runtime task, library or production source change was needed.

The owner authorized an isolated diagnostic build/flash without erasing settings. An ignored
`firmware/build-display-perf` configuration enables `LV_USE_SYSMON`, `LV_USE_PERF_MONITOR`,
`LV_USE_PERF_MONITOR_LOG_MODE`, `LV_USE_LOG`, `LV_LOG_PRINTF` and warning-level LVGL logging.
Its native hidden monitor/observer and 300 ms LVGL timer add bounded diagnostic overhead;
the CPU field is not whole-MCU utilization.

Generated configuration comparison found only monitor/logging differences. CPU remains 160 MHz,
SPI 40 MHz, PSRAM 80 MHz, two 320x20 RGB565 PSRAM draw buffers and a 33 ms refresh period.
Task affinity, layouts, source configuration and ordinary ELF/bin hashes remain unchanged.

## Verification and measurement

Diagnostic build and application flash passed. Image size: 1,841,744 bytes (+43,824 versus ordinary).
Running ELF SHA-256 matched the local build.
Native serial records were received before the owner was told to begin scrolling. The owner then
confirmed completion. Capture stopped after 224 seconds and 678 records; startup is excluded below.

The scroll-labelled interval also includes navigation and pauses. To avoid interpreting empty refresh
checks as rendered frames, the sustained-redraw subset requires at least two redraws and equal redraw
and refresh counts in a native reporting window: 44 windows.

| Native metric | Median | Middle 50% | 95th percentile |
|---|---:|---:|---:|
| Refresh rate | 7 FPS | 7–8 FPS | 8 FPS |
| Refresh wall time | 113 ms | 110–121 ms | 150 ms |
| Render time excluding measured flush calls/waits | 104 ms | 98–110 ms | 127 ms |
| Flush calls/waits | 11 ms | 8–15 ms | 20 ms |

These are integer native window averages, not individual-frame percentiles or a controlled benchmark.
All scroll windows with at least two redraws give a median of 8 FPS. Idle refresh checks are not FPS
evidence. Capture contained one SCD30 limited-accuracy warning for zero CO2; no LVGL warning/error
was observed. The cause of the SCD30 warning was not investigated.

## Interpretation and limits

The render path dominates the measured blocking time. With two buffers, SPI DMA overlaps rendering;
the 11 ms counter therefore does not represent total on-wire time. Native render time is elapsed time,
not CPU cycles, and includes memory effects and preemption. This measurement does not isolate PSRAM,
individual widget cost or CPU throughput. It does not justify promising that SPI changes alone will
produce smooth scrolling. A 320x400 RGB565 body alone needs at least 51.2 ms on a 40 MHz single-lane SPI.

No clock, buffer or layout tuning was performed. A proposed next controlled comparison changes only
CPU 160 to 240 MHz while retaining this monitor and the other parameters. CPU-bound work could shrink
by up to one third; memory/SPI/preemption prevent assuming that scaling. It is not yet authorized or run.
The diagnostic image remains installed; the ordinary image remains available. Raw serial output and
structured samples are temporary/ignored local measurement artifacts, not repository inputs.
