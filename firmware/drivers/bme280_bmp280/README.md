# BME280/BMP280 driver component

This optional component owns positive chip-ID matching, calibration parsing, integer compensation, and
the bounded forced-mode runtime driver for Bosch BME280 and BMP280. It implements the project-owned
provider/driver contracts and composes the common lifecycle policy without exposing Bosch types above
the component boundary.

The component exposes one static registration. Product composition in `main` owns the ESP-IDF bus,
provider registry, static driver storage, input graph, scheduling, aggregation, and diagnostics. The
default reference profile registers and schedules this component; the no-sensors profile excludes it.

Selected-hardware evidence positively identified the current breakout as BME280 chip ID `0x60` at
`0x76`, observed its transition to `operational`, selected its temperature/humidity/pressure outputs through
the composition-owned per-capability preference, and supplied canonical pressure to SCD41. This does not close the final all-address I2C
discovery/electrical/recovery contract or establish assembled-device accuracy.

Compensation formulas are adapted from Bosch Sensortec's maintained BME280 SensorAPI under its
BSD-3-Clause license; the attribution text is retained in `LICENSE-BOSCH-SENSORAPI`.

The name identifies the two supported models. Bosch does not define a generic
"environmental sensor" protocol family covering these devices, and the component must not imply support
for BME68x, BMP3xx, BMP5xx, or another Bosch product line. BME280 and BMP280 share the temperature and
pressure register/compensation structure used here; positive chip ID selects the exact capabilities and
humidity path.

## Manufacturer reference audit

- **Official implementation:** [Bosch Sensortec BME280 SensorAPI](https://github.com/boschsensortec/BME280_SensorAPI)
- **Reviewed revision:** `c90d419492e26dd95586598a794e65eb2760753a` / API `3.5.1`
  (2026-08-21)
- **Compared surface:** BME280 chip identity, calibration layout, packed signed humidity coefficients,
  raw-frame extraction, integer temperature/pressure/humidity compensation, forced-mode configuration,
  conversion timing, sentinel values, and output ranges. BMP280 chip IDs and its humidity-free path were
  checked against the official BMP280 datasheet; no current BMP280 repository was found in Bosch
  Sensortec's verified GitHub organization during this audit.
- **Result and deliberate differences:** BME280 calibration/compensation formulas and register semantics
  match the official SensorAPI, while BMP280 reuses only the datasheet-compatible shared temperature and
  pressure path. The selected x1/x1/x1 profile uses a 12 ms scheduler deadline: Bosch calculates a 9.3 ms
  maximum, and the extra whole-millisecond guard guarantees at least 11 ms across Enenra's millisecond
  timestamp truncation without another recurring status read. A documented raw unavailable sentinel is
  reported as `not_ready` in measurement context, while compensated-domain failures remain
  `invalid_measurement`; neither is clamped, hidden, or silently retried. The driver uses fixed injected
  I2C/state-machine ownership and derives explicit fallback identity because neither device exposes a
  manufacturer serial number.

After a spontaneous temperature sentinel with x1 oversampling still configured, the first-only fault
latch was expanded (`BOSCH-007`). Fixed volatile diagnostics now retain the first and latest complete
raw-unavailable frames, a compact chronological last-eight signature ring with overwrite count, and
saturating P/T/H occurrence counters. For each sentinel only, the driver reads adjacent `ctrl_hum`,
`status`, `ctrl_meas`, and `config` (`0xF2`--`0xF5`) and repeats the complete raw burst without retriggering.
The previous accepted raw burst is retained for comparison. Both diagnostic I/O outcomes are separate
from the original `not_ready` result; even a valid repeat is not published as a measurement. Ordinary
acquisition adds no bus transaction, and diagnostics do not change recovery or write sensor/station NVM.
