# Project status

Last updated: 2026-12-11

## Latest target evidence

The bench runs the verified [panel Status spacing and update build](docs/WORK_HISTORY.md#stable-status-spacing-and-updates).
Fixed quality marks, even-width digits and the clear text and chart spacing passed SDL. Settings and
accepted inventory retained their digests. The [cause-first Web Status](docs/WORK_HISTORY.md#cause-first-web-status-deployment)
and [adaptive Gases layout](docs/WORK_HISTORY.md#adaptive-web-gases-layout) remain deployed.

The [source-preserving forwarding fix](docs/WORK_HISTORY.md#captive-redirect-on-the-lan-listener)
passed host checks and built. The owner's forward presents a public peer to a LAN test listener.
The station still runs the prior image. See
`WEB-CAPTIVE-SCOPE` in the [work queue](PLAN.md#current-work-queue) for target verification.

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
