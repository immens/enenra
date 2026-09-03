# SCD4x driver component

This component owns the Sensirion SCD4x wire protocol, one positively identifying family provider,
and one variant-profiled runtime driver for SCD40, SCD41, SCD42, and SCD43.
Sensor-specific behavior ends at the project-owned `ISensorDriverProvider` and `ISensorDriver`
contracts; the aggregator, evaluator pipeline, and station model do not branch on an SCD4x model.
The component registers one provider statically. At startup, only the shared fixed-capacity
provider registry matches devices and creates drivers.

The provider masks the official variant response with `0xF000` and accepts exactly the family identifiers
below. Only one device can occupy the maintained non-multiplexed `0x62` endpoint.

| Model | Variant field | Performance evidence |
|---|---:|---|
| SCD40 | `0x0000` | Current SCD4x datasheet v1.7 |
| SCD41 | `0x1000` | Current SCD4x datasheet v1.7; physically verified |
| SCD42 | `0x2000` | Legacy SCD42 datasheet v1 plus current official embedded implementation |
| SCD43 | `0x5000` | Current SCD4x datasheet v1.7 |

The driver descriptors contain no product preference. The ordered station catalogue ranks SCD43 before
SCD41 before SCD42 before SCD40 for CO2, below SCD30, and declares all mutually exclusive SCD4x
temperature alternatives equivalent, as it does their relative-humidity alternatives. The shared tier is
safe because one provider owns one fixed address and can instantiate only one variant.

The provider uses CRC-checked variant, serial, and ASC queries before creating a driver. The driver
runs standard periodic mode with one-second readiness checks, five-second expected updates,
120 seconds of `degraded/warming_up` after the first accepted frame, 15-second freshness, bounded
1/5/30-second recovery, and a five-minute failed-state re-probe profile. It publishes CO2,
temperature, and relative-humidity raw metrics with exact model-specific source/provenance IDs.
`BOSCH-ENV-01` adds an optional canonical-pressure input: eligible fresh values are coalesced and
applied through the ephemeral ambient-pressure command no more often than once per 60 seconds. The
driver sends a pressure command only when the rounded whole-hPa word changes or after reinitialization.
Ordinary acquisition/recovery performs no calibration, ASC change or sensor-persistent write;
explicit expert operations are separately allowlisted below.

## Manufacturer reference audit

- **Official implementation:** [Sensirion embedded I2C SCD4x](https://github.com/Sensirion/embedded-i2c-scd4x)
- **Reviewed revision:** `b52cebe1bb1b7050feaac75d7cd33e56c6a8a4e9` (2026-08-21)
- **Product documentation:** [SCD4x datasheet v1.7 for SCD40/SCD41/SCD43](https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf) and [legacy SCD42 datasheet v1](https://sensirion.com/media/documents/BD775C74/623DE486/CD_DS_SCD42_Datasheet_D1.pdf)
- **Compared surface:** variant/serial/ASC identification, command framing, CRC, periodic-mode and
  data-ready flow, measurement conversion, pressure input, wake/stop/reinit timing, and optional
  maintenance commands.
- **Result and deliberate differences:** the implemented commands, masks, conversions, and minimum
  delays match the official implementation, including advancing the shared next-command deadline by
  1 ms after an applied pressure word. Project code advances a non-blocking fixed-storage state
  machine, accepts the four official variant identifiers, applies explicit per-model source profiles and
  stricter product range/quality policy, bounds repeated ready=false responses at the SRS-owned 15-second
  progress deadline instead of waiting indefinitely. Single-shot and long self-tests remain omitted;
  explicit expert ASC/FRC and full sensor reset follow `MAINT-012`. The current family datasheet covers
  SCD40/SCD41/SCD43; SCD42 support is cross-checked against its official legacy datasheet because it is
  still identified by the current manufacturer repository.

## Requirement-linked evidence

Expert maintenance uses the composed fixed `ScdCalibration` sequencer. The accepted preparation is
180 seconds of uninterrupted standard-periodic measurement in controlled homogeneous reference gas;
ordinary acquisition continues and runtime pressure updates are held. A reference is explicitly entered
and confirmed, with no default. The command accepts a nonzero uint16 ppm word; its encoding range is
not a guarantee of reference suitability or sensor accuracy. Acquisition error aborts preparation.

Idle-only commands follow stop (`0x3f86`, at least 500 ms). ASC reads `0x2313`, changes `0x2416` only
when necessary, and persists once with `0x3615` (800 ms), then reinitializes and checks readback. FRC
uses `0x362f`, waits at least 400 ms, and CRC-checks the correction; `0xffff` is failure. FRC/ASC history
is sensor-owned and does not require a project backup or an extra `persist_settings` after FRC.
Full sensor reset `0x3632` waits at least 1200 ms, reinitializes and reads ASC before periodic restart.
It erases all settings and ASC/FRC history, not just the previous calibration; it is not an undo action.

ASC expects more than three minutes at the configured reference (factory default 400 ppm) per
accumulated week, using uninterrupted measurement sessions of at least four hours. Disabling ASC
does not remove its existing correction. Probe and already-idle recovery supply read-only diagnostics;
there is no periodic stop just for diagnostics. Unknown state is not silently reported as disabled.

All new waits include the accepted 100 ms transport-call budget in addition to device delays;
changing that endpoint timeout requires reviewing the policy. A 20-second completion margin follows
preparation. Command failure/unknown outcome is never replayed by ordinary recovery; another operation
requires restored fresh acquisition. Success includes a subsequent sample, not a metrological claim.
`scd_calibration_test`, `scd4x_driver_test` and Web transaction tests use only fake sensors for mutations.

| Slice | Relevant requirements | Evidence |
|---|---|---|
| Positive identification and wire validation | `DISC-001`–`DISC-005`, `DRV-003`, `SCD4X-001`, `TEST-004` | `scd4x_protocol_test`, all-variant provider cases in `scd4x_driver_test`, and a validated physical SCD41 serial response |
| Static provider registration | `ARCH-004`, `ARCH-006`, `ARCH-007`, `ARCH-009`, `ARCH-010`, `DISC-001`–`DISC-004`, `DRV-013`, `DRV-014`, `DRV-016`–`DRV-023`, `DRV-025`, `TEST-002`, `TEST-009`, `SCD4X-001` | `sensor_registry_test`, the real family registry case in `scd4x_driver_test`, default/no-sensors build graphs, and the target composition path |
| Driver contract and lifecycle | `DRV-001`–`DRV-004`, `DRV-007`–`DRV-025`, `SCD41-001`–`SCD41-006`, `SCD4X-002`, `DATA-001`–`DATA-023` | Fake-I2C all-variant periodic acquisition plus lifecycle, timing, CRC/range, recovery, capacity, maintenance, and shutdown cases in `scd4x_driver_test` |
| Canonical pressure input | `DRV-026`–`DRV-035`, `SCD41-007`, `SCD4X-002`, `DATA-024`, `DATA-025`, `MEAS-006`–`MEAS-010`, `DIAG-012`, `TEST-018` | Fake-I2C command/CRC, eligibility, pacing, coalescing, provenance, one-millisecond post-write exclusion, and failure cases plus selected SCD41 hardware applications at the 60-second cadence |
| Canonical selection | `AGG-001`–`AGG-012` | Deterministic composition preference, eligibility, provenance, fallback/failback, and stale-history cases in `enenra_pipeline_test` and `source_preferences_test` |
| Derived attention | `EVAL-001`–`EVAL-013`, applicable CO2/comfort portions of `AQI-001`–`AQI-018` | Evaluator DAG and exact attention boundary/hysteresis/quality/action cases in `enenra_pipeline_test` |
| End-to-end test on hardware | `ARCH-001`, `ARCH-002`, `ARCH-006`, `ARCH-007`, `ARCH-013`, `DIAG-002`, `DIAG-004`, `DIAG-009` | ESP-IDF v6.0.2 target build plus uninterrupted hardware stream through the 120-second warm-up transition |

The common family path is host/reference verified for SCD40/SCD42/SCD43 and physically verified only for
SCD41. These links do not claim assembled-device accuracy or complete station verification.
