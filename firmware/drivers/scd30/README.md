# SCD30 driver component

This optional component owns positive SCD30 firmware/text-serial identification, CRC-protected
big-endian float decoding, fixed two-second measurement-profile validation, one-second data-ready
polling, the 120-second startup gate, optional canonical-pressure compensation, and bounded soft-reset
recovery. It implements the common provider, driver, lifecycle, identity, and input contracts; no
SCD30-specific type is exposed above its registration boundary.

Pressure updates use the official in-band start-continuous-measurement command only when the rounded whole-hPa word
changes or after measurement reinitialization. Ordinary compensation does not stop/restart acquisition or restart the
product warm-up; a less frequent scheduled refresh remains a target-evidence fallback rather than dormant code.

The protocol code is checked against Sensirion's SCD30 interface
description and generated reference driver. Ordinary initialization/recovery never writes the stored
measurement interval, calibration, ASC, temperature offset, altitude or other persistent configuration.
The explicit expert exception is documented below; no operation is invoked automatically.

## Manufacturer reference audit

- **Official implementation:** [Sensirion embedded I2C SCD30](https://github.com/Sensirion/embedded-i2c-scd30)
- **Reviewed revision:** `ebe6d25cff6b6f317b639fded3a68ec71d44e178` / release `1.1.1`
  (2026-08-21)
- **Compared surface:** firmware/text-serial identity, CRC framing, big-endian float decoding, periodic
  start/stop, stored interval, readiness, measurement, pressure input, soft reset, clock-stretching
  constraints, and calibration/configuration commands.
- **Result and deliberate differences:** command values, payload sizes, CRC/float order, and required
  delays match the official implementation. The in-band pressure update already advances the shared
  non-blocking next-command deadline by the official 10 ms. The project uses STOP-separated bounded asynchronous bus
  operations, requires the existing two-second stored interval instead of writing it, and intentionally
  bounds repeated ready=false responses at the SRS-owned six-second progress deadline instead of waiting
  indefinitely. The 0--40000 ppm output domain remains distinct from the 400--10000 ppm guaranteed
  accuracy interval: accepted values outside that interval stay numeric with
  `degraded/accuracy_not_guaranteed`, without degrading the frame's temperature or humidity. Explicit ASC/FRC now follow `MAINT-012`; altitude, temperature-offset and other
  persistent configuration operations remain unavailable.

## Expert calibration and ASC (`MAINT-012`, `DEC-178`)

ASC is read with the two-byte `0x5306` getter at initialization/recovery. A failed best-effort read
means unknown, not disabled, and does not increment acquisition errors. Explicit ASC changes first
read the setting and send an argument only when different; the sensor persists that change itself.
ASC requires continuous operation for at least seven days with daily reference-air exposure for at
least one hour. Enabling it is not immediate calibration; disabling it does not undo learned correction.

FRC accepts an explicitly confirmed 400–2000 ppm reference. After acceptance, ordinary two-second
measurements continue for 120 seconds in operator-provided stable homogeneous reference conditions.
Runtime pressure changes are held during the operation; any acquisition failure aborts preparation.
Then `0x5204` is written once, and its current-boot reference echo is CRC-checked before waiting for
a new sample. This verifies command completion. Reference accuracy remains unverified. The correction is persistent;
the getter's last-reference value is volatile and power-on 400 ppm is not evidence of factory state.
There is no documented factory-calibration rollback, so no sensor factory-reset operation is exposed.

The composed fixed `ScdCalibration` sequencer uses a 250 ms transport-budget margin plus manufacturer
command delays because dispatch time precedes potentially stretched I2C writes. It has a 20-second
completion margin after preparation, no retries of mutation, no new task and no project NVS writes.
An unconfirmed failure remains recorded after ordinary acquisition recovery. Hardware calibration
is not part of validation: `scd_calibration_test`, `scd30_driver_test` and Web parser/mailbox tests use
only synthetic devices. Changing the endpoint timeout requires reviewing this delay budget too.

## Requirement-linked evidence

| Slice | Relevant requirements | Evidence |
|---|---|---|
| Positive identity and protocol | `DISC-001`-`DISC-006`, `DISC-014`, `SCD30-001`, `TEST-004` | CRC, firmware, complete 32-byte text-serial, command, flag, and float vectors plus negative identity cases in `scd30_protocol_test` and `scd30_driver_test` |
| Acquisition and lifecycle | `DRV-001`-`DRV-008`, `DRV-013`-`DRV-024`, `DRV-035`, `SCD30-003`-`SCD30-006` | Stored-interval mismatch, data-ready, atomic frame, startup gate, range, recovery, re-probe, maintenance rejection, and shutdown cases in `scd30_driver_test` |
| Optional pressure input | `DRV-026`-`DRV-034`, `SCD30-007` | Quality/age/domain/rounding/application/rejection cases in `scd30_driver_test`; source resolution remains common input-graph behavior |
| Endpoint transport | `HW-010`-`HW-015`, `SCD30-002` | Target adapter gives only `0x61` the accepted 50 kHz, 200 ms SCL-wait, and 250 ms transaction profile; scripted tests reject repeated-start use |
| Optional target composition | `ARCH-003`, `ARCH-004`, `ARCH-006`, `ARCH-007`, `TEST-009`, `TEST-012` | Positive Kconfig flag, static registration, default/no-sensors graphs, and the linear integration analyzer |

Selected-hardware identity and runtime evidence are recorded only after a real flash in `STATUS.md`
and `docs/HARDWARE_POC.md`. The test did not cover electrical behavior or recovery on the final bus, maintenance,
calibration, long-term stability or accuracy.
