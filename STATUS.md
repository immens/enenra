# Project status

Last updated: 2026-12-09

Phase 7. Firmware simplification is complete. The [next task](PLAN.md#resume-here) is physical
display acceptance. It can start with the microSD slot empty.

## Latest target evidence

- **Firmware.** The [verified image](docs/WORK_HISTORY.md#shared-firmware-code) is 1,860,240 bytes.
  The ordinary, protected-storage and no-sensor build checks passed. The bench runs the ordinary
  image. A repeat USB check verified it and rebooted the station without rewriting flash.
- **Bench.** SCD30, SHT4x, BMP58x, SGP41, SFA40 and SPS30 reached operational state with zero
  acquisition errors after warm-up. Settings revision 6 and inventory generation 1 were preserved.
- **Services.** Temperature and humidity assessments were valid. History started, MQTT published
  and SNTP synchronized. The browser check covered Settings, Expert fields and Diagnostics.

## Earlier bench evidence

- [Clean commissioning](docs/WORK_HISTORY.md#clean-commissioning), [captive AP mDNS](docs/WORK_HISTORY.md#captive-ap-mdns)
  and [broker power-loss recovery](docs/WORK_HISTORY.md#mqtt-broker-power-interruption) passed on the bench.
- The [display](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification) passed
  simulator checks and selected panel trials. Full physical `TEST-026` acceptance remains pending.
- The owner confirmed LCD and touch after the [empty-slot cold start](docs/WORK_HISTORY.md#dec-219-simplification).
  The repeat with a healthy card is pending.

## Next action

Follow the [panel steps](PLAN.md#resume-here). Open-Meteo recovery, RTC and final bus verification
remain in the [queue](PLAN.md#current-work-queue). The [reliability review](docs/WORK_HISTORY.md#reliability-requirements)
leaves watchdog limits (`Q-NFR-006`) and sustained run duration (`Q-NFR-011`) open.

Use the [task template](PLAN.md#task-packet-template) for substantive work and select
[checks by scope](CONTRIBUTING.md#required-checks) under `DEC-220`.

Check deployment permission for each device before flashing.
