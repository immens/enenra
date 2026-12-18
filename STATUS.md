# Project status

Last updated: 2026-12-19

## Latest target evidence

The [network startup build](docs/WORK_HISTORY.md#network-startup-comparison) is deployed.
Settings survived. All six devices matched and all 17 readings were fresh after warm-up.
MQTT was connected and SNTP synchronized.

### Earlier checks and their limits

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

The [connected load test](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
measured internal heap use. Peak allocation needs, stack headroom and sustained operation
remain open under the [revised resource criteria](docs/WORK_HISTORY.md#workload-based-resource-acceptance).
The [UTF-8 password checks](docs/WORK_HISTORY.md#review-of-hard-limits) passed local browser
tests. The deployed settings were left intact.

The [DIY indicator limits](docs/HARDWARE_POC.md#diy-status-indicator) are enforced at build time.
The [spatial effects](docs/ROADMAP.md#rgb-spatial-01) await a strip and diffuser.

### Audit follow-up

The [19 corrections](docs/WORK_HISTORY.md#external-audit-corrections),
[18 follow-up changes](docs/WORK_HISTORY.md#external-audit-follow-up) and
[dependency updates](docs/WORK_HISTORY.md#dependency-updates-beyond-declared-ranges)
are included. [Late inventory write errors](docs/WORK_HISTORY.md#inventory-write-uncertainty)
were reproduced on the host. A physical sensor change, interrupted storage write,
local password recovery and the Cuba schedule still await [device checks](PLAN.md#current-work-queue).

## Publication on hold

An earlier clean export built without Git metadata on ESP-IDF 6.1.1.

The [GPL-3.0-only notice](README.md#license) and [disclaimer](DISCLAIMER.md) are in place.
The [license text](LICENSE) matches GitHub's GPLv3 template byte for byte. Documentation checks
passed. The [provider review](PLAN.md#publication) is paused. Updates still use USB.

## Next action

[USB reset](docs/WORK_HISTORY.md#fixed-and-scheduled-usb-resets) and
[cold startup](docs/WORK_HISTORY.md#cold-start-brightness) checks are complete.
Continue [display trials](PLAN.md#display-settings) with schedule boundaries and sensor recovery.

Continue [panel acceptance](PLAN.md#final-display-ui-01) with the revised heading, paging and recovery.
Nighttime RGB acceptance awaits the diffuser.
The enclosure awaits the [PCB design](PLAN.md#current-work-queue). Manufacturing and component availability remain open.

## Target authorization

Check deployment permission for each device before flashing.
