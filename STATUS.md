# Project status

Last updated: 2026-12-10

## Latest target evidence

The bench runs the ordinary [Web history hold build](docs/WORK_HISTORY.md#hold-to-repeat-web-history-steps)
with [settings schema 11](docs/WORK_HISTORY.md#coordinate-only-weather-location).
SCD30, SHT4x, BMP58x, SGP41, SFA40 and SPS30 supplied fresh readings after reboot.
The hold gesture worked in both directions on two real temperature intervals in Chromium with
touch emulation. MQTT, SNTP and weather worked.

The main reliability concern is internal heap under simultaneous network load. An
[earlier bench run](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
barely cleared the reserve threshold in sampled data. Sustained acceptance remains open.

## Next action

Resume [physical display checks](PLAN.md#resume-here) with the owner. The
[queue](PLAN.md#current-work-queue) tracks known tasks, decisions and blockers.

## Target authorization

Check deployment permission for each device before flashing.
