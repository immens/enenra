# SCD4x driver component

This component owns the Sensirion SCD4x wire protocol, the positively identifying SCD41 provider,
and the conforming SCD41 runtime driver.
Sensor-specific behavior ends at the project-owned `ISensorDriverProvider` and `ISensorDriver`
contracts; the aggregator, evaluator pipeline, and station model do not branch on SCD41.
The component registers one provider statically. At startup, only the shared fixed-capacity
provider registry matches devices and creates drivers.

The provider uses CRC-checked variant, serial, and ASC queries before creating a driver. The driver
runs standard periodic mode with one-second readiness checks, five-second expected updates,
120 seconds of `degraded/warming_up` after the first accepted frame, 15-second freshness, bounded
1/5/30-second recovery, and a five-minute failed-state re-probe profile. It publishes CO2,
temperature, and relative-humidity raw metrics with fixed source descriptors. `BOSCH-ENV-01` adds
an optional canonical-pressure input: eligible fresh values are coalesced and
applied through the ephemeral ambient-pressure command no more often than once per 60 seconds. The
driver still performs no calibration, ASC change, or sensor-persistent write.

## Requirement-linked evidence

| Slice | Relevant requirements | Evidence |
|---|---|---|
| Positive identification and wire validation | `DISC-001`–`DISC-005`, `DRV-003`, `SCD41-001`, `TEST-004` | `scd4x_protocol_test`, provider probe cases in `scd41_driver_test`, and physical serial `<sensor-serial>` |
| Static provider registration | `ARCH-004`, `ARCH-006`, `ARCH-007`, `ARCH-009`, `ARCH-010`, `DISC-001`–`DISC-004`, `DRV-013`, `DRV-014`, `DRV-016`–`DRV-023`, `DRV-025`, `TEST-002`, `TEST-009` | `sensor_registry_test`, the real SCD41 registry case in `scd41_driver_test`, default/no-sensors build graphs, and the target composition path |
| Driver contract and lifecycle | `DRV-001`–`DRV-004`, `DRV-007`–`DRV-025`, `SCD41-002`–`SCD41-006`, `DATA-001`–`DATA-023` | Fake-I2C lifecycle, timing, CRC/range, recovery, capacity, maintenance, and shutdown cases in `scd41_driver_test` |
| Canonical pressure input | `DRV-026`–`DRV-035`, `SCD41-007`, `DATA-024`, `DATA-025`, `MEAS-006`–`MEAS-010`, `DIAG-012`, `TEST-018` | Fake-I2C command/CRC, eligibility, pacing, coalescing, provenance, and failure cases plus selected-hardware applications at the 60-second cadence |
| Canonical selection | `AGG-001`–`AGG-012` | Deterministic priority, eligibility, provenance, fallback/failback, and stale-history cases in `aqi_pipeline_test` |
| Derived attention | `EVAL-001`–`EVAL-013`, applicable CO2/comfort portions of `AQI-001`–`AQI-018` | Evaluator DAG and exact attention boundary/hysteresis/quality/action cases in `aqi_pipeline_test` |
| End-to-end test on hardware | `ARCH-001`, `ARCH-002`, `ARCH-006`, `ARCH-007`, `ARCH-013`, `DIAG-002`, `DIAG-004`, `DIAG-009` | ESP-IDF v6.0.2 target build plus uninterrupted hardware stream through the 120-second warm-up transition |

These links are evidence for the bounded SCD41 slice, not a claim that the complete multi-sensor
station is verified. Generic accepted-inventory persistence, all-address discovery, common bus
recovery, SCD30/SPS30/SGP30 drivers, PM/VOC domains, assembled-device accuracy,
and display/input remain outside this component's completed task.
