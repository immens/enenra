# Project status

Last updated: 2026-12-09

Phase 7, connected foundation. The [documentation audit](docs/WORK_HISTORY.md#documentation-and-context-review)
is complete.

The [reliability review](docs/WORK_HISTORY.md#reliability-requirements) reopened the sustained
run duration. Use observed recovery times and resource trends to resolve `Q-NFR-011`.

## Latest target evidence

- The [second simplification pass](docs/WORK_HISTORY.md#second-simplification-pass) is deployed.
  Settings and inventory survived the ordinary app update. Revisit the earlier
  [SDK migration](docs/WORK_HISTORY.md#esp-idf-611-migration) SNTP timeout if it recurs.
- [Clean commissioning](docs/WORK_HISTORY.md#clean-commissioning), [captive AP mDNS](docs/WORK_HISTORY.md#captive-ap-mdns)
  and [broker power-loss recovery](docs/WORK_HISTORY.md#mqtt-broker-power-interruption) passed on the bench.
- The [display](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification) passed
  simulator checks and selected panel trials. Full physical `TEST-026` acceptance remains pending.
- Weather still needs a reachable Open-Meteo success and recovery with the same provider. Final RTC, bus,
  enclosure and sustained acceptance are tracked in the [queue](PLAN.md#current-work-queue).

## Next action

The owner confirmed LCD and touch after the [empty-slot cold start](docs/WORK_HISTORY.md#dec-219-simplification).
Repeat with a healthy card when available. Continue physical commissioning and `TEST-026`
in the [queue](PLAN.md#current-work-queue).

Use [checks by scope](CONTRIBUTING.md#required-checks) under `DEC-220`.

Check deployment permission for each device before flashing.
