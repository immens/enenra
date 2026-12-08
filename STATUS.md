# Project status

Last updated: 2026-12-09

Phase 7, connected foundation. The [documentation audit](docs/WORK_HISTORY.md#documentation-and-context-review)
is complete.

The [reliability review](docs/WORK_HISTORY.md#reliability-requirements) reopened the sustained
run duration. Use observed recovery times and resource trends to resolve `Q-NFR-011`.

## Latest target evidence

- The [SDK migration](docs/WORK_HISTORY.md#esp-idf-611-migration) passed the full gate and app-only USB
  deployment with settings and inventory preserved. The running image showed fresh data from six sensors,
  history, LAN mDNS, SNTP and MQTT after reboot. Revisit the first-boot SNTP timeout if it recurs.
- [Clean commissioning](docs/WORK_HISTORY.md#clean-commissioning), [captive AP mDNS](docs/WORK_HISTORY.md#captive-ap-mdns)
  and [broker power-loss recovery](docs/WORK_HISTORY.md#mqtt-broker-power-interruption) passed on the bench.
- The [display](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification) passed
  simulator checks and selected panel trials. Full physical `TEST-026` acceptance remains pending.
- Weather still needs a reachable Open-Meteo success and recovery with the same provider. Final RTC, bus,
  enclosure and sustained acceptance are tracked in the [queue](PLAN.md#current-work-queue).

## Next action

Retain the MQTT Settings success receipt across the form's own configuration reload.
[Reproduction](docs/WORK_HISTORY.md#mqtt-commissioning)

Check deployment permission for each device before flashing.
