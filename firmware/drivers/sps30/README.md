# SPS30 driver component

This optional component owns positive SPS30 product/serial identification, CRC-protected float wire
decoding, one-second data-ready polling, all ten particulate outputs, the maximum documented
30-second startup-stability gate, and bounded stop/start recovery. At the start of recovery it makes
one best-effort CRC-protected Device Status Register read and retains fan, laser, and fan-speed fault
bits separately from the acquisition error that triggered recovery. It implements the common
provider/driver contracts and reuses the shared Sensirion word codec; no SPS30-specific type is
exposed above the component boundary.

The protocol implementation is project-owned and independently checked against the official
Sensirion SPS30 datasheet and generated C reference driver. Automatic fan-cleaning configuration is
left unchanged, and the current profile exposes no manual maintenance operation or persistent write.
Rejected complete frames distinguish non-finite, negative, and inconsistent-bin data and retain only the
failed output index and exact raw float bits. Finite non-negative internally consistent mass values at or
above 1000 ug/m3 and number values at or above 3000 1/cm3 remain unchanged but publish as
`degraded/accuracy_not_guaranteed`; they do not count as acquisition errors or trigger recovery. The
datasheet provides no corresponding numeric accuracy cutoff for typical particle size, so the project
does not invent one. Runtime I2C failures preserve the adapter-native numeric result behind the common
portable transport category.

## Manufacturer reference audit

- **Official implementation:** [Sensirion embedded I2C SPS30](https://github.com/Sensirion/embedded-i2c-sps30)
- **Reviewed revision:** `2cae148fddea66b15e1725329a522ebc32860cb1` (2026-08-21)
- **Compared surface:** product/serial identity, CRC and float word order, start/stop/readiness/measurement
  commands, all ten outputs, device-status bits, fan-cleaning commands, sleep/wake/reset, and command
  timing.
- **Result and deliberate differences:** implemented commands, float output selector, payloads, CRC,
  status decoding, and delays match the official implementation. The official implementation decodes and
  returns the float outputs without clamping. Project code adds atomic finite/non-negative/bin-consistency
  validation, producer-owned accuracy-band quality, one bounded warning per contiguous affected-channel
  episode, and non-blocking lifecycle handling; manual cleaning, cleaning-interval
  writes, sleep, and reset are intentionally absent from the current maintenance contract.

## Requirement-linked evidence

| Slice | Relevant requirements | Evidence |
|---|---|---|
| Positive identity and protocol | `DISC-001`-`DISC-005`, `SPS30-001`, `TEST-004` | CRC-valid product/serial vectors plus negative identity cases in `sps30_protocol_test` and `sps30_driver_test` |
| Acquisition and lifecycle | `DRV-001`-`DRV-009`, `DRV-019`, `DRV-036`, `SPS30-002`-`SPS30-007`, `DIAG-016`, `DIAG-017` | Float wire-order, hard-rejection, accepted accuracy-band degradation, exact value/reason/index/bits, native transport-detail retention, atomic ten-metric result, startup gate, data-ready, independent device-status evidence, recovery, re-probe, maintenance rejection, and shutdown cases in `sps30_driver_test` |
| Particulate assessment | Applicable `AQI-001`-`AQI-018` requirements | Five-minute PM2.5/PM10 window, boundary, quality, hysteresis, dominant-factor, and summary cases in `attention_test` and `enenra_pipeline_test` |
| Optional target composition | `ARCH-003`, `ARCH-004`, `ARCH-006`, `ARCH-007`, `TEST-009`, `TEST-012` | Positive Kconfig flag, static registration, default/no-sensors graph validation, and the linear driver-integration analyzer |

Selected-hardware identity and runtime evidence are recorded only after a real flash in `STATUS.md`
and `docs/HARDWARE_POC.md`. Manual cleaning, cleaning-interval configuration, presentation of retained
device-status evidence in a future UI, long-duration stability, and accuracy remain outside the current scope.
