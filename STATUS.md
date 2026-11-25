# Project status

Last updated: 2026-11-25

Stage: phase 7 implementation

Active: reliability implementation and Web API audit complete. Target acceptance pending.

## Current result

- [BMP58x](firmware/drivers/bmp58x/README.md) supplies preferred pressure and fallback temperature.
  Full gate passed all 14 stages. Ordinary 1,804,928-byte image running, ELF matched over LAN.
  Owner enrolled BMP58x at 0x47. All six accepted devices are operational with zero acquisition errors;
  canonical pressure is valid and SCD30 reports it applied. This is a short target smoke.
- Audit items 1 and 3–17 implemented. Firmware, host, sanitizer, native fault-injection and Chromium checks passed.
  [Numbered results and hardware acceptance](docs/audits/REMEDIATION_PLAN_2026-11-25.md).
- Second audit: ten findings implemented. [Reliability verification](docs/audits/RELIABILITY_FOLLOWUP_2026-11-25.md).
  Full gate passed all 14 stages. The new ordinary build is 1,805,424 bytes.
  The [Web API audit](docs/audits/WEB_API_AUDIT_2026-11-25.md) traces eleven sequential diagnostics reads
  and records a fixture baseline and migration options.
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

## Exact next action

With owner authorization, validate rollback and concurrent captive/LAN, MQTT and weather
on the station, then measure the Web baseline before changing its contract.
Sustained sensor and bus verification remains part of final assembly acceptance.
Ordinary CPU promotion requires credential timing evidence. Dependency review due December 10.

Remaining acceptance: MQTT broker recovery; Open-Meteo reachability/same-provider recovery;
[mDNS captive AP](docs/audits/MDNS_DEPENDENCY_PATCH_2026-11-10.md#target-acceptance). RTC, final buses,
final assembly, `Q-HW-015`, publication hygiene and release provisioning remain separate.
No host-network configuration changes are authorized.
