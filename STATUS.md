# Project status

Last updated: 2026-11-25

Stage: phase 7 implementation

Active: `BMP58X-01` target smoke passed.

## Current result

- [BMP58x](firmware/drivers/bmp58x/README.md) supplies preferred pressure and fallback temperature.
  Full gate passed all 14 stages. Ordinary 1,804,928-byte image running, ELF matched over LAN.
  Owner enrolled BMP58x at 0x47. All six accepted devices are operational with zero acquisition errors;
  canonical pressure is valid and SCD30 reports it applied. This is a short target smoke.
- Audit items 1 and 3–17 implemented. Firmware, host, sanitizer, native fault-injection and Chromium checks passed.
  [Numbered results and hardware acceptance](docs/audits/REMEDIATION_PLAN_2026-11-25.md).
- MQTT waited for UTC while local measurements advanced, then published after SNTP on the ordinary target (`DEC-203`).
- Owner accepts fixed screens and direct navigation, with pages/details for overflow. Optional small
  element animations require smooth playback on the panel (`UI-023`/`040`, `DEC-202`).
- PSRAM buffers 20→48 rows: median FPS 8→11, render 89→66 ms; +35,840 PSRAM bytes.
  The 48-row diagnostic image was backed up before the network bench flash.
  [Evidence](docs/archive/DISPLAY_BUFFER_SIZE_2026-11-18.md).
- Internal vs PSRAM buffers: median FPS 9 vs 8, render 85.5 vs 89 ms.
  [Evidence](docs/archive/DISPLAY_INTERNAL_BUFFERS_2026-11-18.md).
- CPU 160→240 MHz gives roughly 7–8→8–9 FPS, median render 104→89 ms. Baseline evidence retained.
  [Evidence and optimization references](docs/archive/DISPLAY_CPU_COMPARISON_2026-11-18.md).
- Preserved 160 MHz baseline gives 7–8 FPS and median render/flush 104/11 ms.
  [Measurement and limits](docs/archive/DISPLAY_SCROLL_PERFORMANCE_2026-11-18.md).
- Read-only System/Network/Devices and details consume existing complete diagnostic contracts. The
  owner confirms real values and transitions on the panel. Settings/actions/reset remain absent;
  main-screen artwork remains deferred (`UI-041`, `DEC-200`/`201`).
- The installed prototype still scrolls and uses a native 250 ms slide. It provides nested Back and
  returns to Status after 60 seconds of input inactivity.
- Diagnostic storage uses 17,528 PSRAM bytes.
- [Implementation, component assessment and evidence](docs/archive/DISPLAY_LIVE_PAGES_2026-11-17.md).
  Current configuration schema remains 10; both flashes preserved settings/inventory.

## Previous display validation

- Diagnostic build/flash passed: 1,841,744-byte image; running ELF matches. Configuration diff contains
  only LVGL monitor/logging keys; ordinary ELF/bin hashes unchanged. Native serial records received.
- Final `./tools/check.sh full --metrics`: all 14 stages passed, including normal/sanitized host suites,
  Clang-Tidy, target and profile checks. Elapsed 94.015 s, captured output 1,984 bytes.
- Display host suite: 11 cases/114 assertions. Shared simulator validates native animated wraparound,
  old-screen deletion, Back, held input, idle return and equal-snapshot redraw suppression. Transient
  host pool peak: 45,600/65,536 bytes; this is not an exact target pool measurement.
- Final application: 1,797,920 bytes (+224 versus the first live-page image). Running ELF digest matches.
  At 474.6 seconds all seven devices were operational, acquisition errors zero and weather HTTP 200.
  Internal heap free/minimum: 108,807/27,008 bytes; the historical minimum retains degraded headroom.
  Latest station maximum pass/lateness: 9.363/14 ms. This is startup smoke, not a soak/FPS benchmark.

## Exact next action

BMP58x bring-up is complete for the current bench. Resume the queued display work, including captive
bootstrap. Sustained sensor and bus verification remains part of final assembly acceptance.
Ordinary CPU promotion requires credential timing evidence. Dependency review due December 10.

Remaining acceptance: MQTT broker recovery; Open-Meteo reachability/same-provider recovery;
[mDNS captive AP](docs/audits/MDNS_DEPENDENCY_PATCH_2026-11-10.md#target-acceptance). RTC, final buses,
final assembly, `Q-HW-015`, publication hygiene and release provisioning remain separate.
No host-network configuration changes are authorized.
