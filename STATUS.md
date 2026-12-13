# Project status

Last updated: 2026-12-13

## Latest target evidence

The bench runs the [navigation icon build](docs/WORK_HISTORY.md#panel-navigation-icons).
USB and LAN verified the application. Settings and all six accepted inventory records
retained their digests. The LAN browser displayed resource cards and the monitor captured
three samples over one minute.

Manual testing confirmed [forwarded Web access](docs/WORK_HISTORY.md#shared-web-reading-rows) on the station.
Only captive navigation remains to verify under `WEB-CAPTIVE-SCOPE` in the [work queue](PLAN.md#current-work-queue).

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

## Next action

The owner confirmed [Status and navigation](docs/WORK_HISTORY.md#panel-readability-preflight).
Check the revised controls under [physical display acceptance](PLAN.md#final-display-ui-01).

## Target authorization

Check deployment permission for each device before flashing.
