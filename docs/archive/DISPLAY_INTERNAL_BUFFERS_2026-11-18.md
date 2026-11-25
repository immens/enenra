# Internal DMA draw-buffer comparison

Task: `DISPLAY-INTERNAL-BUFFERS-01`; requirements `UI-023`/`030`, `DIAG-007`/`008`/`015`, `ARCH-017`.
`Q-HW-002` remains open: this diagnostic experiment does not select permanent memory placement.

## Scope and native facility

Owner authorizes moving only the two existing draw buffers from PSRAM to internal RAM. Retain CPU
240 MHz, SPI 40 MHz, PSRAM 80 MHz, two 320x20 RGB565 buffers, native performance monitor, refresh
period, affinity, layout and NVS. The [240 MHz PSRAM baseline](DISPLAY_CPU_COMPARISON_2026-11-18.md)
configuration, source, image and measurements are preserved under the ignored diagnostic build.

Use installed Espressif LVGL port 2.9.0 and pinned ESP-IDF 6.0.3 heap capabilities. Inspected native
`esp_lvgl_port_disp.c`, its public flags, ESP32-S3 `memory_layout.c` and PSRAM heap registration.
With `buff_dma=1` and `buff_spiram=0`, the port requests DMA-capable internal storage. No allocator,
library, recurring task, third buffer or full framebuffer is added.

The temporary source override changes exactly `display_config.flags.buff_spiram` from 1 to 0 in
the target adapter. SDK configuration is byte-identical. Build/format/flash pass. After application
flash completes, restore that one-line override and verify the original source hash. Do not build
or flash again before measuring: another build would pick up the restored PSRAM setting.
Ordinary source/configuration and ELF/bin remain unchanged.

## Deployment evidence

Image size remains 1,841,744 bytes. Runtime ELF matches the local build; runtime CPU is 240 MHz.
Serial received native monitor records before the owner-scrolling cue. The owner completed scrolling;
capture stopped after 183.405 seconds with 562 records.
No NVS erase, password operation or production-default change is performed.

Estimated movement is 25,600 bytes plus allocator overhead: more internal RAM, less PSRAM.
At about 20 seconds after boot, internal heap free/minimum is 87,375/44,440 bytes; largest free block
31,744 bytes. PSRAM free/minimum is 8,132,980/8,127,896 bytes. Against the preceding PSRAM-buffer
boot, free PSRAM increases by 25,612 bytes, consistent with both draw buffers moving out.
Internal-heap figures have different boot ages/background activity and are not a controlled allocation
delta or a peak guarantee. Check sustained UI and network/TLS demand before adopting this setting.

Validation is the exact one-line source/config comparison, pinned formatting, target build/application
flash, runtime digest/CPU and allocation evidence, plus live serial capture. Host/profile matrices are
not rerun for this temporary native allocation-flag experiment; production source is restored.

## Observed comparison

Compare against the preserved CPU 240 MHz PSRAM-buffer run. Select scroll-labelled native windows
with at least two redraws and equal refresh/redraw counts; use midpoint medians for even counts.

| Metric | PSRAM buffers | Internal buffers |
|---|---:|---:|
| Selected windows | 24 | 32 |
| Median refresh rate | 8 FPS | 9 FPS |
| Median refresh wall time | 100 ms | 95.5 ms |
| Median render elapsed time | 89 ms | 85.5 ms |
| Median flush calls/waits | 9 ms | 10 ms |

Median render time is about 4% shorter. The manual gesture/content differences and short, quantized
reporting windows prevent treating the one-FPS difference as a proven placement benefit. The broader
two-redraw filter gives median 9→10 FPS. A large acceleration was not observed; these measurements
do not justify permanently spending internal RAM or prove that all PSRAM placement is irrelevant.

At about 184 seconds, runtime ELF/CPU still match; internal heap free/minimum is 87,051/39,920 bytes,
largest free block 31,744 bytes. PSRAM free/minimum remains 8,132,980/8,127,896 bytes. Internal headroom
is classified degraded, as in the preceding PSRAM-buffer short run. These are not soak/peak guarantees.
No LVGL warning/error was observed. One SCD30 zero-CO2 limited-accuracy warning appeared, also present
in both earlier variants; sensor investigation remains separate.

The internal-buffer diagnostic image remains installed; no further flash or source/default change is
made. A proposed next test starts from the preserved PSRAM/240 MHz baseline and increases partial
buffer height from 20 to 48 rows: 61,440 total PSRAM buffer bytes, +35,840 versus that baseline.
That could reduce per-chunk work; improvement is unproven. It must be a separate one-parameter test,
with matching SPI maximum-transfer size, rather than a simultaneous change to buffer count/clock/layout.
