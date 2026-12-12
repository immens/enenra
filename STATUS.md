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

The main reliability concern is internal heap under simultaneous network load. An
[earlier bench run](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
barely cleared the reserve threshold in sampled data. Sustained acceptance remains open.

The [DIY indicator limits](docs/HARDWARE_POC.md#diy-status-indicator) are enforced at build time.
The [spatial effects](docs/ROADMAP.md#rgb-spatial-01) await a strip and diffuser. The bench is unchanged.

## Next action

Resume [physical display checks](PLAN.md#final-display-ui-01) with the owner.

## Target authorization

Check deployment permission for each device before flashing.
