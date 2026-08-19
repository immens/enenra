# Project status

Last updated: 2026-08-19

Stage: phase 6 — remaining sensor drivers

Active item: none

## Current outcome

`DIAG-LOG-02` is complete. UART output now separates station framing, per-device identity/health and
state transitions, canonical aggregator values with provenance, driver-input application, and the full
enabled evaluator summary. Stable tags identify `station`, `aggregator`, `evaluator`, `driver_input`,
`scd41`, and `bosch_env`; no record attributes metrics selected from multiple sources to one sensor.
Raw competing measurements remain DEBUG-only. Every participating scheduler pass uses one zero-padded
`cycle` ID and fixed-width `phase` field, grouping raw, canonical, input, evaluation, and snapshot records
without separator-only lines. This slice implements the current headless scope of SRS `DATA-026`,
`DIAG-004`, `DIAG-005`, `DIAG-009`, `DIAG-013`, and `DIAG-014` without claiming the future production
runtime configuration UI.

The ordinary firmware is a resource-minimized INFO profile with ESP-IDF runtime per-tag mutation
disabled and raw DEBUG strings/call sites absent. `tools/idf-debug.sh <tag[,tag...]|all>` creates an
isolated build for one stable owner, a comma-separated owner set, or all project-owned call sites without
raising ESP-IDF subsystem levels. The current all-project image is 189,872 bytes, 1,312 bytes above the
comparable 188,560-byte ordinary image, and emits both present drivers' raw measurements plus canonical
aggregator detail. Diagnostic
prose and field order are intentionally not a golden-test contract; host tests cover the typed domain
events/state changes, while target observation checks usefulness and correct source association.

Project monotonic time is unsigned 64-bit milliseconds. Common deadline addition saturates rather than
wrapping, backward elapsed-time evidence becomes invalid maximum age, and the target scheduler bounds
conversion of a far-future deadline to FreeRTOS ticks. Boundary host tests cover zero, ordinary addition,
exact maximum, saturation, normal elapsed time, and backward elapsed time. The ESP-IDF signed 64-bit
microsecond uptime source would reach its limit only after roughly 292 thousand years and restarts at
boot/deep-sleep initialization.

`BOSCH-ENV-01` is complete. The repository now has an allocation-free BME280/BMP280 component,
versioned declarative driver inputs, a fixed-capacity dependency graph, and one composed
`DriverLifecycle` policy shared by SCD41 and Bosch while their protocol phases remain concrete.
Product-level orchestration in `main` discovers enabled providers, constructs statically owned drivers,
orders ready work through the graph, aggregates canonical metrics, delivers optional inputs, evaluates
`indoor_attention_v1`, and emits bounded presentation-neutral UART diagnostics.

The selected reference bench path was built, flashed, and observed through native USB
`<serial-port>`:

- SCD41 at `0x62` was positively identified by serial `<sensor-serial>`.
- The breakout at `0x76` was positively identified as BME280 by chip ID `0x60`, with deterministic
  fallback instance ID `<fallback-instance>` because the device has no manufacturer serial number.
- Both drivers transitioned from `initializing` to `operational`; the extended observation produced no
  acquisition or recovery event.
- Fixed priorities selected SCD41 for canonical CO2 and BME280 for canonical temperature, relative
  humidity, and pressure. No upper layer branches on either model.
- Canonical pressure around 982 hPa was applied to SCD41 once after startup and again at approximately
  60-second intervals. This verifies input eligibility, provenance, coalescing, pacing, and successful
  device application independently of measurement acquisition.
- SCD41 CO2 changed from `degraded/warming_up` to `valid/none` after about 128 seconds. The attention
  pipeline remained usable and reported `poor/valid`, dominant factor `temperature_high`, and action
  `cool_room` for the observed roughly 28.5–28.7 C ambient reading.
- Periodic snapshots are rate-limited to five seconds; lifecycle, source-change, and input-application
  events remain immediate.
- The `scd41,aggregator` diagnostic profile showed only SCD41 raw DEBUG measurements plus canonical
  aggregator detail, including one shared cycle containing SCD41 raw CO2/temperature/humidity and the
  resulting source-selected canonical metrics. BME280 raw DEBUG remained absent.
- The final `all` diagnostic profile reported `debug_tags=all`, BME280 raw values at its one-second
  cadence, SCD41 raw values at its own cadence, and the corresponding canonical metrics. Both drivers
  remained operational; canonical selection kept BME280 for temperature/humidity/pressure and SCD41 for
  CO2.

This evidence proves the selected SCD41/BME280 bench composition, driver input/lifecycle behavior,
priority aggregation, and current CO2/comfort evaluator path. It does not prove assembled-device
accuracy, final populated-bus recovery, accepted-inventory persistence, or support for the other
connected sensor candidates.

## Implemented boundaries

- `SensorProviderRegistry`: eight ordered non-owning providers; positive match before construction;
  explicit duplicate/full/sealed outcomes.
- `DriverInputGraph`: at most eight drivers, sixteen bindings, and eight external producers; fixed
  storage, deterministic acyclic order, eligibility checks, coalescing, pacing, and explicit diagnostics.
- `DriverLifecycle`: fixed-storage error counting, 1/5/30-second recovery selection, and five-minute
  failed-state re-probe; device commands and phases stay in each final concrete driver.
- Bosch profile: positive BME280/BMP280 chip ID, forced 1 Hz, `x1` oversampling, filter off, 10 ms
  non-blocking conversion wait, integer compensation, variant-specific capabilities, and stable
  per-capability priorities.
- SCD41 pressure input: optional valid canonical pressure, 700–1200 hPa, maximum age three seconds,
  rounded whole-hPa ephemeral command, latest-value coalescing, and minimum 60-second application
  interval. Input failure cannot stop CO2 acquisition or create a persistent write.
- Optional driver components expose narrow public registration seams. The no-sensors profile excludes
  both driver components and the target station orchestration source.
- Every sensor driver selects one hidden station-composition flag and is checked against the complete
  `docs/DRIVER_INTEGRATION.md` touchpoint list. Validation uses per-driver host suites plus all-enabled
  and no-sensors target builds; it does not enumerate `2^N` Kconfig combinations.
- Diagnostic ownership uses stable subsystem tags and the driver's static NUL-terminated family ID. The
  compile-time tag-set/all profiles add no runtime registry, dynamic allocation, or model-specific logging
  branch to the normal image. Cycle IDs use a strong fixed-size wrapper, reserve zero for startup, and
  explicitly wrap the unsigned maximum to one.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on owner acceptance of `Q-HW-005` and `Q-HW-008`. The verified adapter
  uses fixed endpoints `0x62`/`0x76`, 100 kHz, a 100 ms transaction timeout, and enabled internal
  pull-ups on the current breadboard. It is not the final all-address discovery, SCD30-compatible
  clock-stretch, electrical, or recovery contract.
- Accepted-inventory persistence and explicit new/replaced-device acceptance remain unimplemented;
  `Q-SENS-015` is deferred to that P1 slice.
- SCD30, SPS30, and SGP30 addresses have only scan-level ACK evidence. Their drivers, input profiles,
  and hardware acceptance remain future work.
- The OLED-like device at `0x3C` is outside the active headless profile. Display/input selection is
  deferred.
- Numeric product resource budgets, CI, a real-hardware matrix, and assembled-product accuracy methods
  remain open.

## Validation record

- `./tools/check-host.sh normal`: 6/6 CTest executables pass.
- Bosch protocol/driver tests cover BME280 and BMP280 identity, calibration layout, compensation vectors,
  malformed input, forced-mode timing, recovery, diagnostics, unsupported maintenance, and shutdown.
- Core/SCD41 integration tests cover graph validation/order, optional producer absence, input
  quality/age/domain/pacing/coalescing/provenance, pressure command/CRC semantics, non-blocking failure,
  and lifecycle recovery including successful Bosch reinitialization.
- `./tools/check-build-profiles.sh`: clean enabled and no-sensors profiles pass. Enabled image is
  188,560 bytes; no-sensors is 133,280 bytes; dependency-closure delta is 55,280 bytes. Linked component
  attribution reports `scd4x` 4,952 bytes code / 642 bytes read-only / 344 bytes static RAM and
  `bosch_env` 5,131 / 436 / 320 bytes. Target composition contributes 5,965 bytes code, at most 3,628
  bytes object read-only data before link merging/discard, and 14,360 bytes static RAM.
- The isolated `scd41,aggregator` profile was flashed and observed with SCD41 raw records plus canonical
  aggregator records sharing the same cycle IDs; BME280 raw DEBUG records remained absent.
- The isolated `all` DEBUG image is 189,872 bytes and has been flashed and observed with `debug_tags=all`,
  raw records from both SCD41 and BME280, and canonical aggregator detail using the aligned cycle layout.
- `./tools/check-format.sh` and `./tools/check-static.sh` pass.
- `./tools/check.sh full`: passes, including the sensor-driver integration analyzer, 6/6 normal and
  sanitized host test executables, Clang-Tidy, and clean enabled/no-sensors target builds.
- The 189,872-byte `all` project DEBUG firmware is currently flashed on the reference AI-S3 board for
  owner log inspection. The ordinary INFO image was previously observed through both drivers reaching
  `operational` with no DEBUG/profile record and remains reproducibly restorable.

## Recommended next action

Close `REQ-I2C-01` as a bounded decision/implementation package before adding SCD30, because its clock
stretching determines the final common bus timing and recovery behavior. If sensor breadth is preferred
first, SPS30 or SGP30 can be implemented as an isolated host-tested driver slice without claiming the
common populated-bus contract.
