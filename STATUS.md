# Project status

Last updated: 2026-12-10

Phase 7. The ordinary image is back on the station. The [audit follow-up](PLAN.md#audit-follow-up)
records touch cancellation and recovery, the heap improvement and the narrow reserve under load.

## Latest target evidence

- **Firmware.** The [verified image](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
  is 1,795,344 bytes, down 2,736 from the preceding ordinary image.
  All 14 gate stages passed. USB updated only the application and the running ELF identity matched.
- **Bench.** SCD30, SHT4x, BMP58x, SGP41, SFA40 and SPS30 reached operational state with zero
  acquisition errors after warm-up. Settings revision 8 and inventory generation 1 were preserved.
- **Services.** Fresh WeatherAPI data, repeated MQTT publication, SNTP, LAN mDNS and SCD30 pressure
  compensation passed. Chromium covered Status, selected history, Settings and Diagnostics.
- **Display and memory.** The owner confirmed normal swipes. Holding SCL low produced a bounded
  read error without a click. The next read and click succeeded. Startup heap after inventory rose
  by 17,264 bytes. The fast sampler found a 36-byte margin above 25% with two Web tabs, MQTT and
  WeatherAPI TLS. [Measurements](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)

## Earlier bench evidence

- [Clean commissioning](docs/WORK_HISTORY.md#clean-commissioning), [captive AP mDNS](docs/WORK_HISTORY.md#captive-ap-mdns)
  and [broker power-loss recovery](docs/WORK_HISTORY.md#mqtt-broker-power-interruption) passed on the bench.
- The [display](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification) passed
  simulator checks and selected panel trials. Full physical `TEST-026` acceptance remains pending.
- The owner confirmed LCD and touch after the [empty-slot cold start](docs/WORK_HISTORY.md#dec-219-simplification).
  The repeat with a healthy card is pending.

## Next action

Complete physical `TEST-026` and repeat the connected reserve measurement under the accepted sustained
workload. Open-Meteo recovery, RTC and final bus verification remain in the
[hardware queue](PLAN.md#current-work-queue). Final watchdog limits and sustained-run duration
remain open under `Q-NFR-006` and `Q-NFR-011`.

Use the [task template](PLAN.md#task-packet-template) for substantive work and select
[checks by scope](CONTRIBUTING.md#required-checks) under `DEC-220`.

Check deployment permission for each device before flashing.
