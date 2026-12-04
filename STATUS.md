# Project status

Last updated: 2026-12-04

Stage: phase 7 implementation

Latest completed: `DISPLAY-LOCAL-RECOVERY-01` verified on the panel and from a phone.

## Current result

- [Display software verification](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification):
  fixed Status, System, Network and Devices, per-reading trends, detail views, AP setup and storage
  retry. Ten SDL scenario smokes and all 14 repository stages passed. Physical acceptance is pending.
- [Display panel run](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#first-panel-run) verified the revised
  ELF, unchanged settings and inventory, fresh readings from six operational devices and restored
  SNTP, MQTT and weather. Owner verified the clearer Devices rows and disabled Previous.
- Audit items 1 and 3–17 implemented. Firmware, host, sanitizer, native fault-injection and Chromium checks passed.
  [Numbered results and hardware acceptance](docs/audits/REMEDIATION_PLAN_2026-11-25.md).
- Second audit: ten findings implemented. [Reliability verification](docs/audits/RELIABILITY_FOLLOWUP_2026-11-25.md).
  The reliability build passed the full gate.
  Target smoke verified Wi-Fi rollback, MQTT recovery and simultaneous captive/LAN.
- [Web API](docs/audits/WEB_API_AUDIT_2026-11-25.md): progressive diagnostics, fewer Settings reads,
  shared receipts, and monotonic Settings waits. Fan cleaning, manual UTC, and captive preferences
  passed authenticated hardware trials. With 288 history buckets, a concurrent station read median
  fell from 949 to 351 ms. All 14 gate stages passed in that verification.
- [Live Diagnostics](docs/audits/WEB_API_AUDIT_2026-11-25.md#live-diagnostics-overview) reads the overview
  every ten seconds while visible and keeps the last successful read on failure. Reload details is local
  to the expanded section. Two Chromium clients verified the cadence and continued Status reads.
- MQTT waited for UTC while local measurements advanced, then published after SNTP on the ordinary target (`DEC-203`).
- Owner accepts fixed screens and direct navigation, with pages/details for overflow. Optional small
  element animations require smooth playback on the panel (`UI-023`/`040`, `DEC-202`).
- [Display performance measurements](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#display-prototype-reference-measurements)
  cover draw-buffer size and placement, CPU rate and the original scrolling baseline.
- The fixed display build supersedes the older scrolling and slide prototype. Settings remain
  Web-owned and factory reset remains physical (`UI-041`).
- The [running Status summary image](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#status-summary-consolidation)
  is 1,882,000 bytes. The target matched the verified ELF and resumed fresh readings from all six
  devices with unchanged settings and inventory. Devices includes canonical integer measurements.
- [Local Wi-Fi recovery](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery) passed all
  ten SDL smokes and the full repository gate. The owner opened Web from a phone and saw the password
  disappear after confirmed stop. Configuration revision 26 and inventory generation 2 were unchanged.
- [Implementation, component assessment and evidence](docs/archive/DISPLAY_LIVE_PAGES_2026-11-17.md).
  Current configuration schema remains 10; both flashes preserved settings/inventory.

## Exact next action

Continue `TEST-026` with the remaining panel checks for day/night modes, viewing distance and touch.
Sustained sensor and bus verification remains part of final assembly acceptance.
Ordinary CPU promotion requires credential timing evidence. Dependency review due December 10.

Remaining acceptance: MQTT broker recovery; Open-Meteo reachability/same-provider recovery;
[mDNS captive AP](docs/audits/MDNS_DEPENDENCY_PATCH_2026-11-10.md#target-acceptance). RTC, final buses,
final assembly, `Q-HW-015`, publication hygiene and release provisioning remain separate.
No host-network configuration changes are authorized.
