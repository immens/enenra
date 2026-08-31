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
driver sends a command only when the rounded whole-hPa word changes or after reinitialization; it still performs no
calibration, ASC change, or sensor-persistent write.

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
  progress deadline instead of waiting indefinitely, and omits persistent, calibration, factory-reset, single-shot,
  and long self-test operations from the current contract. The current family datasheet covers
  SCD40/SCD41/SCD43; SCD42 support is cross-checked against its official legacy datasheet because it is
  still identified by the current manufacturer repository.

## Requirement-linked evidence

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
