# Project status

Last updated: 2026-12-17

## Latest target evidence

The [independent network and fault icons](docs/WORK_HISTORY.md#independent-panel-status-icons)
and [revised assessment](docs/WORK_HISTORY.md#panel-assessment-hierarchy) are running
on the bench. LAN confirmed the ordinary image, unchanged Web assets, Automatic
Night–High at revision 49 and six matching inventory entries. All six drivers returned
fresh readings. Time was valid and MQTT connected. Weather became fresh on the
third scheduled request after two HTTP 200 timeouts.
The owner liked how [automatic brightness](docs/WORK_HISTORY.md#indoor-automatic-brightness) responded indoors.

All 14 [UI review items](PLAN.md#ui-review) are closed. The owner confirmed the
[earlier layout](docs/WORK_HISTORY.md#panel-status-line) at both reading distances
and the inset Back control. The new sizes and concurrent icon states passed LVGL checks.
Physical readability still needs confirmation on the revised layout.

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

The ordinary ESP32-S3 build passed from a clean source tree without Git metadata using
ESP-IDF 6.1.1. Its 1,845,216-byte image differed from the previous build only in the UTC
build stamp, ELF hash and image integrity fields. No hardware was flashed.

The [GPL-3.0-only notice](README.md#license) and [disclaimer](DISCLAIMER.md) are in place.
The [license text](LICENSE) matches GitHub's GPLv3 template byte for byte. Documentation checks
passed. The [provider review](PLAN.md#publication) is paused. Updates still use USB.

## Next action

Continue [panel acceptance](PLAN.md#final-display-ui-01) with the revised heading, paging and recovery.
The [physical brightness checks](PLAN.md#display-settings) remain open.
Nighttime RGB acceptance awaits the diffuser.
The enclosure awaits the [PCB design](PLAN.md#current-work-queue). Manufacturing and component availability remain open.

## Target authorization

Check deployment permission for each device before flashing.
