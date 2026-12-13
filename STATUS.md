# Project status

Last updated: 2026-12-13

## Latest target evidence

The bench runs [shared Web reading rows](docs/WORK_HISTORY.md#shared-web-reading-rows).
LAN Chromium confirmed the narrow list and wider grid for all three groups. Settings and
accepted inventory retained their digests. The [panel Status changes](docs/WORK_HISTORY.md#stable-status-spacing-and-updates)
remain deployed.

Manual testing confirmed [forwarded Web access](docs/WORK_HISTORY.md#shared-web-reading-rows) on the station.
Only captive navigation remains to verify under `WEB-CAPTIVE-SCOPE` in the [work queue](PLAN.md#current-work-queue).

[Web refresh](docs/WORK_HISTORY.md#web-refresh-with-an-offline-sensor) advanced on LAN without a page
reload. While SFA40 was disconnected, the tile hid the current value and kept its history readable.
[SFA40 returned](docs/WORK_HISTORY.md#sfa40-return-after-reconnection) on its scheduled retry and
resumed live formaldehyde readings.

An [earlier bench run](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
recorded a weather timeout and recovery under network load. Peak allocation needs, stack
headroom and sustained operation remain open under the [revised resource criteria](docs/WORK_HISTORY.md#workload-based-resource-acceptance).
The neutral resource cards and [UTF-8 password checks](docs/WORK_HISTORY.md#review-of-hard-limits)
passed local browser tests and await deployment.

The [DIY indicator limits](docs/HARDWARE_POC.md#diy-status-indicator) are enforced at build time.
The [spatial effects](docs/ROADMAP.md#rgb-spatial-01) await a strip and diffuser.

[External RTC removal](docs/DECISIONS.md#time-after-boot-dec-236) and the
[diagnostics cleanup](docs/WORK_HISTORY.md#current-diagnostics-contract) passed local checks.
The ordinary image is 1,831,248 bytes. The bench is unchanged.

## Next action

Resume [physical display acceptance](PLAN.md#final-display-ui-01) with the owner.

## Target authorization

Check deployment permission for each device before flashing.
