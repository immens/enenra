# Bosch environmental driver component

This optional component owns positive chip-ID matching, calibration parsing, integer compensation, and
the bounded forced-mode runtime driver for Bosch BME280 and BMP280. It implements the project-owned
provider/driver contracts and composes the common lifecycle policy without exposing Bosch types above
the component boundary.

The component exposes one static registration. Product composition in `main` owns the ESP-IDF bus,
provider registry, static driver storage, input graph, scheduling, aggregation, and diagnostics. The
default reference profile registers and schedules this component; the no-sensors profile excludes it.

Selected-hardware evidence positively identified the current breakout as BME280 chip ID `0x60` at
`0x76`, observed its transition to `operational`, selected its temperature/humidity/pressure outputs by
fixed priority, and supplied canonical pressure to SCD41. This does not close the final all-address I2C
discovery/electrical/recovery contract or establish assembled-device accuracy.

Compensation formulas are adapted from Bosch Sensortec's maintained BME280 SensorAPI under its
BSD-3-Clause license; the attribution text is retained in `LICENSE-BOSCH-SENSORAPI`.
