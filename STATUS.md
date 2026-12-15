# Project status

Last updated: 2026-12-16

## Latest target evidence

The [ordinary shared brightness image](docs/WORK_HISTORY.md#independent-rgb-timing) is on
the bench after an authorized project-data reset for schema 12. LAN verified the image,
Web assets, six re-enrolled sensors and fresh readings. MQTT publication, SNTP and
weather recovered after commissioning. The [brightness trials](docs/WORK_HISTORY.md#fixed-and-automatic-brightness-endpoints)
restored Automatic Night–High at revision 49. The owner confirmed smooth automatic
adjustment with both the full and Low–Medium ranges and distinguished all four
levels on the LCD and green indicator. VEML7700
[returned from saturation](docs/WORK_HISTORY.md#veml7700-saturation-and-recovery)
on the next acquisition in all three trials, with no errors or settings changes.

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

All 14 [artwork SVGs](brand/README.md) match the approved logo, favicon and cover
exports. Web assets are unchanged.
Resume [Web and touchscreen review](PLAN.md#resume-here).
The [physical brightness checks](PLAN.md#display-settings) remain open.
Nighttime RGB acceptance awaits the diffuser.
The [physical check of details and touch controls](PLAN.md#final-display-ui-01) at 50 cm is pending.
The enclosure awaits the [PCB design](PLAN.md#current-work-queue). Manufacturing and component availability remain open.

## Target authorization

Check deployment permission for each device before flashing.
