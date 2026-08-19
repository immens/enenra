# SPS30 driver component

This optional component owns positive SPS30 product/serial identification, CRC-protected float wire
decoding, one-second data-ready polling, all ten particulate outputs, the maximum documented
30-second startup-stability gate, and bounded stop/start recovery. It implements the common
provider/driver contracts and reuses the shared Sensirion word codec; no SPS30-specific type is
exposed above the component boundary.

The protocol implementation is project-owned and independently checked against the official
Sensirion SPS30 datasheet and generated C reference driver. Automatic fan-cleaning configuration is
left unchanged, and the current profile exposes no manual maintenance operation or persistent write.

## Requirement-linked evidence

| Slice | Relevant requirements | Evidence |
|---|---|---|
| Positive identity and protocol | `DISC-001`-`DISC-005`, `SPS30-001`, `TEST-004` | CRC-valid product/serial vectors plus negative identity cases in `sps30_protocol_test` and `sps30_driver_test` |
| Acquisition and lifecycle | `DRV-001`-`DRV-009`, `DRV-019`, `SPS30-002`-`SPS30-006` | Float wire-order/range tests, atomic ten-metric result, startup gate, data-ready, recovery, re-probe, maintenance rejection, and shutdown cases in `sps30_driver_test` |
| Particulate assessment | Applicable `AQI-001`-`AQI-018` requirements | Five-minute PM2.5/PM10 window, boundary, quality, hysteresis, dominant-factor, and summary cases in `attention_test` and `aqi_pipeline_test` |
| Optional target composition | `ARCH-003`, `ARCH-004`, `ARCH-006`, `ARCH-007`, `TEST-009`, `TEST-012` | Positive Kconfig flag, static registration, default/no-sensors graph validation, and the linear driver-integration analyzer |

Selected-hardware identity and runtime evidence are recorded only after a real flash in `STATUS.md`
and `docs/HARDWARE_POC.md`. Manual cleaning, cleaning-interval configuration, device-status UI,
long-duration stability, and accuracy remain outside the current scope.
