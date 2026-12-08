# Project status

Last updated: 2026-12-08

Stage: phase 7 implementation

Latest delivery: [ESP-IDF migration](docs/WORK_HISTORY.md#esp-idf-611-migration) passed the full gate
and application-only deployment. The station retained settings revision 6 and inventory generation 1.
Six sensors, history, LAN mDNS, SNTP and broker-observed MQTT publication passed after a controlled reboot.

## Current result

- [Project cleanup](docs/WORK_HISTORY.md#project-build-cleanup) lists about 3.34 GiB of generated
  output and dependencies in the working checkout. Deletion passed on a disposable fixture.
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
- [Web Status freshness](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#web-status-freshness) distinguishes
  connection, startup and retained data. Boot-scoped ETags prevent repeated generations from validating a
  stale snapshot.
- [Web review](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#designers-second-web-concept) verifies on-demand
  history, navigation, setup handover and suspended Settings polling. Station and overview share the
  bounded history send buffer. LAN chunk counts dropped from 36 to 9 and from 35 to 7, respectively.
- MQTT waited for UTC while local measurements advanced, then published after SNTP on the ordinary target (`DEC-203`).
- Owner accepts fixed screens and direct navigation, with pages/details for overflow. Optional small
  element animations require smooth playback on the panel (`UI-023`/`040`, `DEC-202`).
- [Display performance measurements](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#display-prototype-reference-measurements)
  cover draw-buffer size and placement, CPU rate and the original scrolling baseline.
- The fixed display build supersedes the older scrolling and slide prototype. Settings remain
  Web-owned and factory reset remains physical (`UI-041`).
- [Status summary](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#status-summary-consolidation) is passive;
  Devices includes canonical integer measurements.
- [Shared chart styling](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#shared-24-hour-trend-styling)
  passed fixture, Chromium and LAN checks.
- [Aligned readings and anchored tooltips](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#summary-alignment-and-anchored-tooltips)
  passed LAN verification.
- [Compact Microclimate and plain history rows](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#compact-microclimate-and-plain-history-rows)
  passed LAN verification.
- [Group icons](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#icon-placement-in-the-web-status-summary)
  are deployed.
- [Reading tooltip dismissal](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#reading-tooltip-touch-dismissal)
  passed touch, hover and keyboard checks on the installed 1,889,424-byte app. Revision 26 and inventory
  generation 2 were preserved.
- [Local Wi-Fi recovery](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery) passed all
  ten SDL smokes and the full repository gate. The owner opened Web from a phone and saw the password
  disappear after confirmed stop. Configuration revision 26 and inventory generation 2 were unchanged.
- [Display implementation and evidence](docs/archive/DISPLAY_LIVE_PAGES_2026-11-17.md).
  Configuration schema remains 10. USB deployment preserved settings and inventory.

## Exact next action

Preserve the Web MQTT form's success receipt across a configuration refresh. The SDK migration is
deployed and verified. Follow the initial SNTP timeout if it recurs on later starts.
Display `TEST-026` stays deferred.
Sustained sensor and bus verification remains part of final assembly acceptance.
Ordinary CPU promotion requires credential timing evidence. Dependency review due January 7.

MQTT broker power loss and recovery passed on the running image. [Evidence](docs/WORK_HISTORY.md#mqtt-broker-power-interruption)
Direct [mDNS on the captive AP](docs/WORK_HISTORY.md#captive-ap-mdns) passed. The AP closed and LAN
and MQTT recovered.

Remaining acceptance: Open-Meteo reachability and same-provider recovery. RTC, final buses, final
assembly, `Q-HW-015`, publication hygiene and release provisioning remain separate.
No host-network configuration changes are authorized.
