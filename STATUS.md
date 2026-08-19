# Project status

Last updated: 2026-08-19

Stage: phase 6 — remaining sensor drivers

Active item: none

## Current outcome

`DATA-UNIT-01` is complete. The runtime data model keeps one canonical unit in the versioned capability
catalog for measured and derived metrics and deliberately does not repeat that metadata in every
`Metric`. Evaluator-derived, canonical DEBUG, and applied driver-input records now resolve and render the
catalog unit whenever they render a numeric value. Thus absolute humidity appears as, for example,
`value=9.755 unit=g_per_m3`, without per-metric RAM growth or producer-local unit aliases.

`SGP30-01` is complete. The repository now contains an optional allocation-free SGP30 provider/driver,
a shared CRC-protected Sensirion word codec, the versioned `absolute_humidity_sensirion_v1` evaluator,
generic derived-metric delivery through `DriverInputGraph`, and the TVOC branch of
`indoor_attention_v1`. SGP30 eCO2 remains the distinct `equivalent_carbon_dioxide` capability and can
never replace measured CO2.

The implementation preserves the existing architectural boundaries:

- physical drivers publish raw source metrics and declare typed optional inputs;
- the aggregator selects canonical sources by fixed priority;
- evaluators create traceable derived metrics from canonical inputs;
- the fixed-capacity input graph validates, coalesces, paces, and delivers those metrics without a
  driver-to-driver dependency;
- SGP30 composes the existing `DriverLifecycle`; it does not create another warm-up or recovery model.

For the selected topology this produces the concrete route:

`BME280 T/RH -> canonical selection -> absolute_humidity_sensirion_v1 -> DriverInputGraph -> SGP30`

The derived metric retains the BME280 source identity and contributor capabilities. If temperature and
RH later come from different canonical sources, the same bounded provenance carries both identities.
Missing, stale, invalid, or failed compensation remains diagnostic and never stops IAQ acquisition.

## Selected-hardware evidence

The all-project DEBUG image was built, flashed, and observed through native USB at
`<serial-port>` on the populated GPIO5/GPIO6 bus:

- SCD41 positively matched serial `<sensor-serial>` at `0x62`.
- BME280 positively matched chip ID `0x60` at `0x76`, fallback instance `<fallback-instance>`.
- SGP30 positively matched CRC-valid serial/feature-set identity, manufacturer serial
  `<sensor-serial>` at `0x58`.
- BME280 became `operational` and supplied canonical temperature, RH, and pressure. Its first observed
  derived absolute-humidity value was `9.755 g/m3`; the graph applied it to SGP30 with producer
  `absolute_humidity_sensirion_v1` and BME280 provenance.
- The first 15 SGP30 frames were retained only as raw `0 ppb / 400 ppm`,
  `degraded/warming_up` diagnostics while the driver remained `initializing` and canonical TVOC/eCO2
  stayed unavailable.
- SGP30 then became `operational`; subsequent canonical snapshots contained valid TVOC and distinct
  eCO2. At the 30-second snapshot the values were `62 ppb` and `522 ppm`; the observed stream varied
  because these are live sensor signals, not golden values.
- At that snapshot SCD41, BME280, and SGP30 were all `operational`, with no acquisition or recovery
  event recorded during the observation.
- The evaluator summary reported TVOC independently from measured CO2. Before a condition existed the
  corrected log used `none/unavailable`, not a misleading default `good` level.

This proves identity, command timing, warm-up gating, canonical routing, derived-input application, and
short stable acquisition on the selected hardware. It does not prove sensor accuracy, long-duration
SGP30 baseline behavior, final populated-bus recovery, or assembled-product acceptance.

## Implemented boundaries

- `SensorProviderRegistry`: at most eight ordered non-owning providers; positive match before static
  driver construction; explicit duplicate/full/sealed outcomes.
- `DriverInputGraph`: at most eight drivers, sixteen bindings, and eight external producers; fixed
  storage, acyclic ordering, quality/age/domain checks, coalescing, pacing, lifecycle reapplication, and
  bounded diagnostics.
- `EvaluatorPipeline`: allocation-free dependency DAG; derived outputs remain separate from physical
  and canonical metrics.
- `DriverLifecycle`: common fixed-storage error counting, 1/5/30-second recovery selection, and
  five-minute failed-state re-probe; concrete drivers retain device command phases.
- SGP30 profile: positive identity at `0x58`, one-second asynchronous IAQ cadence, 12 ms read delay,
  15-sample initialization, three-second freshness, source-range validation, and no General Call reset.
- SGP30 humidity input: optional valid derived metric no older than three seconds, unsigned 8.8 command
  encoding, first eligible application after initialization, then at most once per 60 seconds.
- TVOC attention: exact fixed bands, dwell/recovery behavior, quality propagation, dominant factor, and
  action selection in the existing evaluator profile.
- Optional SGP30 sources disappear from the target graph when `CONFIG_AQI_DRIVER_SGP30=n`; default and
  no-sensors profiles plus the linear integration analyzer avoid an exponential flag matrix.
- Normal firmware remains INFO-only. `tools/idf-debug.sh <tag[,tag...]|all>` can compile detail for
  `sgp30`, `evaluator`, `driver_input`, or any selected owner set without runtime tag machinery in the
  ordinary image.

## Validation record

- `./tools/check-host.sh normal`: 9/9 CTest executables pass.
- `./tools/check-host.sh sanitized`: the same 9/9 pass under ASan/UBSan.
- SGP30 protocol/provider/driver tests cover official command/CRC vectors, serial and feature-set
  matching, negative identity cases, async cadence, 15-sample initialization, source validation,
  recovery/re-probe, unsupported maintenance, shutdown, and humidity application.
- Core tests cover the absolute-humidity formula, invalid/current input handling, complete bounded
  provenance, evaluator-to-input-to-driver delivery, lifecycle reapplication, TVOC assessment, and the
  derived capability's `float32`/`g_per_m3` catalog contract.
- `./tools/check.sh quick`: passes after the unit-diagnostic change.
- `./tools/check.sh full`: passes, including formatting, embedded policy, shell syntax, ASan/UBSan,
  Clang-Tidy, driver integration analysis, and clean default/no-sensors target builds.
- The focused `evaluator,aggregator,driver_input` ESP32-S3 diagnostic profile builds successfully at
  200,336 bytes (`0x30e90`), with 81% of the 1 MiB app partition free. It was not flashed.
- Latest ordinary enabled image: 197,616 bytes; no-sensors image: 133,280 bytes; dependency-closure
  delta: 64,336 bytes. The 32-byte enabled-image increase is the INFO driver-input unit context; DEBUG
  unit strings remain absent from the ordinary image.
- Direct linked SGP30 attribution: 4,471 bytes code, 354 bytes read-only data, and 368 bytes static RAM.
  Shared Sensirion/core/I2C costs are reported separately rather than charged repeatedly to each driver.
- Latest `all` DEBUG image: 200,048 bytes (`0x30d70`), leaving 81% of the 1 MiB app partition free. It is
  currently flashed for owner inspection.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on the final `Q-HW-005`/`Q-HW-008` timing, clock-stretching, electrical,
  timeout, and software-recovery contract. The working 100 kHz/100 ms fixed-endpoint bench adapter is
  evidence, not that final contract.
- Accepted-inventory persistence and explicit new/replaced-device acceptance remain unimplemented;
  `Q-SENS-015` is deferred to its P1 persistence slice.
- SCD30 at `0x61` and SPS30 at `0x69` still have scan-level ACK evidence only.
- SGP30 baseline save/restore, inceptive baseline, production self-test, and maintenance UI remain under
  the separate persistence/maintenance decision.
- The OLED-like device at `0x3C` remains outside the active headless profile.
- Numeric product resource budgets, CI, long hardware runs, and assembled-product accuracy methods
  remain open.

## Recommended next action

Either close `REQ-I2C-01` before enabling SCD30 clock stretching, or define the bounded SPS30 driver
profile and implement it as the next isolated phase-6 vertical slice. No next task has been activated.
