# Project status

Last updated: 2026-12-22

## Latest target evidence

The [updated logos](docs/WORK_HISTORY.md#web-branding-rebuild) and
[compact forecast](docs/WORK_HISTORY.md#compact-weather-on-web-status)
are deployed. The [SVG shortcut](docs/WORK_HISTORY.md#web-asset-caching)
still needs a physical iPhone check.

[Local password recovery and captive navigation](docs/WORK_HISTORY.md#local-password-recovery-on-the-captive-ap)
passed with one phone. The working profile is back online with password protection.

[TEST-022](docs/WORK_HISTORY.md#storage-interruption-on-target) passed 92 resets
at storage operation boundaries.

After the [inventory test](docs/WORK_HISTORY.md#physical-inventory-change), the station
recognized all six original sensors again.

[LCD startup](docs/WORK_HISTORY.md#isolated-panel-startup) with two ten-second
delays kept measurements and Web running. The owner verified readings and swipes.

The [station watchdog](docs/WORK_HISTORY.md#station-watchdog-recovery) detected
a stalled main task after 4.9 s and restarted the station. In a separate
[I2C timeout trial](docs/WORK_HISTORY.md#adapter-blocking-trial), the longest
observed publication gap was 1.72 s and the station kept running.

The [SPS30 warm-up check](docs/WORK_HISTORY.md#sps30-warm-up-status) preceded
the first usable particulate frame on the bench. Fault recovery passed in simulation.

The [LAN settings check](docs/WORK_HISTORY.md#settings-registry-and-expert-drafts) confirmed
that **IP and time** appears only in Expert.

The [panel memory check](docs/WORK_HISTORY.md#panel-memory-and-spi-staging) confirmed
internal SPI staging. [Physical navigation under Web load](docs/WORK_HISTORY.md#panel-navigation-with-six-web-connections)
passed on the ordinary build. [DMA staging during weather TLS](docs/WORK_HISTORY.md#panel-dma-during-weather-tls)
passed with six HTTP connections. Recovery and sustained loads remain open.

The owner also verified [password recovery cancellation](docs/WORK_HISTORY.md#device-password-cancellation).

The owner used [Restart and retry](docs/WORK_HISTORY.md#panel-storage-retry) on the
physical panel after a simulated inventory read failure. The station recovered
the accepted inventory and resumed measurements.

The [night check](docs/WORK_HISTORY.md#night-panel-readability) passed at 50 cm.
At 1.5 m the owner found the assessment acceptable with some effort.
The station is back at Fixed High.

The [panel fault and recovery trial](docs/WORK_HISTORY.md#panel-fault-and-recovery-trial)
distinguished room conditions from simultaneous network and device warnings.
Live readings resumed and the warnings cleared.

The owner also confirmed [Status readability and Devices navigation](docs/WORK_HISTORY.md#panel-carousel-and-reading-age).
The [brightness schedule and light recovery trial](docs/WORK_HISTORY.md#brightness-schedule-and-light-recovery)
passed.

### Earlier checks and their limits

The owner liked how [automatic brightness](docs/WORK_HISTORY.md#indoor-automatic-brightness) responded indoors.

The [UI review](docs/audits/UI_REVIEW_2026-12-16.md) closed all 14 items.
[Bench checks](docs/WORK_HISTORY.md#web-and-panel-audit-follow-up) and [owner feedback](docs/WORK_HISTORY.md#panel-status-line)
cover the earlier layout at both distances and the inset Back control.

Manual testing confirmed [forwarded Web access](docs/WORK_HISTORY.md#shared-web-reading-rows) on the station.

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
were reproduced on the host.

## Local checks

The [SGP41 backup test](docs/WORK_HISTORY.md#sgp41-compensation-with-a-valid-backup) passed
on a simulated bus. Its effect on actual readings remains unmeasured.

## Publication on hold

An earlier clean export built without Git metadata on ESP-IDF 6.1.1.

The [GPL-3.0-only notice](README.md#license) and [disclaimer](DISCLAIMER.md) are in place.
The [license text](LICENSE) matches GitHub's GPLv3 template byte for byte. Documentation checks
passed. The [provider review](PLAN.md#publication) is paused. Updates still use USB.

## Next action

Continue [night panel acceptance](PLAN.md#final-display-ui-01) with both Status lines visible.
[RGB visibility](PLAN.md#display-settings) awaits the diffuser.
The enclosure awaits the [PCB design](PLAN.md#current-work-queue). Manufacturing and component availability remain open.

## Target authorization

Check deployment permission for each device before flashing.
