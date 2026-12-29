# SGP30 driver component

This optional component owns positive SGP30 serial/feature-set identification, CRC-protected wire
commands, fixed one-second IAQ acquisition, bounded initialization/recovery, and the separate
`total_volatile_organic_compounds` and `equivalent_carbon_dioxide` source capabilities. It implements
the project-owned provider/driver contracts and reuses the common Sensirion word codec; no SGP30 type
is exposed above the component boundary.

The driver declares one optional derived `absolute_humidity` runtime input. Common orchestration
selects canonical temperature and relative humidity, the versioned
`absolute_humidity_magnus_v1` evaluator derives the input with complete bounded provenance, and the
common input graph validates, coalesces, paces, and delivers it. The SGP30 driver therefore has no
dependency on BME280 or any other physical source. It sends the humidity command only when the encoded unsigned 8.8
word changes or after `iaq_init`; equal encoded values remain successful diagnostic no-ops.

## Manufacturer reference audit

- **Official implementation:** [Sensirion embedded SGP](https://github.com/Sensirion/embedded-sgp)
- **Reviewed revision:** `19fa58dcb428e7ddf2a8af56268e29d5880310b3` (2026-08-21)
- **Compared surface:** serial/product/feature-set identity, CRC framing, IAQ initialization and exact
  one-second cadence, measurement timing, absolute-humidity encoding, baseline operations, raw signals,
  and self-test/reset behavior.
- **Result and deliberate differences:** implemented commands, product-type/feature checks, outputs
  and humidity conversion match the official SGP30 implementation. The 1 ms serial wait rounds
  its 500 us minimum upward. For a changed humidity word, `SGP30-007` requires a 10 ms wait
  after the write completes. The driver starts that interval at dispatch, so time spent writing
  can shorten the wait. See the [open timing check](../../../PLAN.md#current-work-queue).
  For `measure_iaq`, the 16 ms deadline also runs from dispatch. It budgets 12 ms for processing,
  3 ms for the command at 10 kHz and 1 ms for timestamp truncation (`DEC-167`).
  SGP30 has its own driver because
  SGP40/SGP41 use different raw-signal, compensation, and gas-index contracts. Baseline persistence,
  raw-signal output, General Call reset, and production self-test remain intentionally outside PoC.

## Requirement-linked evidence

| Slice | Relevant requirements | Evidence |
|---|---|---|
| Positive identity and shared wire codec | `DISC-001`-`DISC-005`, `SGP30-001`, `TEST-004` | Official CRC/command vectors plus positive and negative serial/feature-set fake-I2C cases in `sensirion_i2c_test`, `sgp30_protocol_test`, and `sgp30_driver_test` |
| Runtime acquisition and lifecycle | `DRV-001`-`DRV-005`, `DRV-007`-`DRV-009`, `SGP30-002`-`SGP30-005` | Deterministic command/read timing, 15-sample initialization, range validation, exact cadence, recovery, failed re-probe, maintenance rejection, and shutdown cases in `sgp30_driver_test` |
| Derived humidity input | `DRV-026`-`DRV-035`, `SGP30-006`, `SGP30-007`, `DATA-024`-`DATA-026` | Formula/provenance evaluator tests, fixed-point command vectors, driver-input pacing/error cases, a 10 ms wait with an instantaneous fake write, and reapplication after reinitialization |
| TVOC assessment | Applicable `AQI-001`-`AQI-018` requirements | Exact TVOC boundary, dwell, recovery-margin, quality, dominant-factor, and action cases in `enenra_pipeline_test` |
| Optional target composition | `ARCH-003`, `ARCH-004`, `ARCH-006`, `ARCH-007`, `TEST-009`, `TEST-012` | Positive Kconfig flag, static registration, selected source validation, and the linear driver-integration analyzer |

Selected-hardware evidence positively validated the manufacturer identity response at `0x58`, kept
the first 15 fixed IAQ frames raw and ineligible while `initializing`, then observed an `operational`
driver with valid canonical TVOC/eCO2. BME280-backed `absolute_humidity_magnus_v1` output was applied
through the common input graph with derived provenance; the driver has no BME-specific dependency.
Exact evidence and its limits are recorded in `STATUS.md` and `docs/HARDWARE_POC.md`.

This test excludes baseline storage and restoration, the inceptive baseline, production
self-test, General Call reset, power switching, calibration UI, recovery on the final bus,
long-term stability and accuracy.
