# Project status

Last updated: 2026-12-19

## Latest target evidence

The [segmented LCD trial](docs/WORK_HISTORY.md#segmented-lcd-transition-trial) is deployed.
The ELF digest matched and Automatic mode, settings and all six inventory matches survived.

The [weather diagnostics build](docs/WORK_HISTORY.md#weather-startup-evidence) passed a short
connected check. All six drivers reported fresh readings after warm-up with zero acquisition
errors. MQTT publication advanced and SNTP synchronized. WeatherAPI succeeded on its first attempt.
The owner liked how [automatic brightness](docs/WORK_HISTORY.md#indoor-automatic-brightness) responded indoors.

The [UI review](docs/audits/UI_REVIEW_2026-12-16.md) closed all 14 items.
[Bench checks](docs/WORK_HISTORY.md#web-and-panel-audit-follow-up) and [owner feedback](docs/WORK_HISTORY.md#panel-status-line)
cover the earlier layout at both distances and the inset Back control. New sizes and concurrent
icon states passed LVGL checks. Readability of the revised layout awaits owner confirmation.

Manual testing confirmed [forwarded Web access](docs/WORK_HISTORY.md#shared-web-reading-rows) on the station.
Captive navigation remains to verify under `WEB-CAPTIVE-SCOPE` in the [work queue](PLAN.md#current-work-queue).

[Web refresh](docs/WORK_HISTORY.md#web-refresh-with-an-offline-sensor) advanced on LAN without a page
reload. While SFA40 was disconnected, the tile hid the current value and kept its history readable.
[SFA40 returned](docs/WORK_HISTORY.md#sfa40-return-after-reconnection) on its scheduled retry and
resumed live formaldehyde readings.

An [earlier bench run](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
recorded a weather timeout and recovery under network load. Peak allocation needs, stack
headroom and sustained operation remain open under the [revised resource criteria](docs/WORK_HISTORY.md#workload-based-resource-acceptance).
The [UTF-8 password checks](docs/WORK_HISTORY.md#review-of-hard-limits) passed local browser
tests. The deployed settings were left intact.

The [DIY indicator limits](docs/HARDWARE_POC.md#diy-status-indicator) are enforced at build time.
The [spatial effects](docs/ROADMAP.md#rgb-spatial-01) await a strip and diffuser.

## Publication on hold

An earlier clean export built without Git metadata on ESP-IDF 6.1.1.

The [GPL-3.0-only notice](README.md#license) and [disclaimer](DISCLAIMER.md) are in place.
The [license text](LICENSE) matches GitHub's GPLv3 template byte for byte. Documentation checks
passed. The [provider review](PLAN.md#publication) is paused. Updates still use USB.

## Next action

[USB reset](docs/WORK_HISTORY.md#fixed-and-scheduled-usb-resets) and
[cold startup](docs/WORK_HISTORY.md#cold-start-brightness) checks are complete.
Continue [display trials](PLAN.md#display-settings) with schedule boundaries and sensor recovery.
[Capture startup evidence](PLAN.md#weather-conformance-01) if the earlier timeouts recur.

The [physical inventory change and interrupted storage checks](PLAN.md#current-work-queue)
remain deferred. Late write faults have been exercised on the host.

The [19 corrections](docs/WORK_HISTORY.md#external-audit-corrections),
[18 follow-up changes](docs/WORK_HISTORY.md#external-audit-follow-up) and
[dependency updates](docs/WORK_HISTORY.md#dependency-updates-beyond-declared-ranges)
are included. Local password recovery and the Cuba schedule still await
[target checks](PLAN.md#current-work-queue).

Continue [panel acceptance](PLAN.md#final-display-ui-01) with the revised heading, paging and recovery.
Nighttime RGB acceptance awaits the diffuser.
The enclosure awaits the [PCB design](PLAN.md#current-work-queue). Manufacturing and component availability remain open.

## Target authorization

Check deployment permission for each device before flashing.
