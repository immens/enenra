# SPS30-RUNTIME-STATUS-01

Completed: 2026-09-01

Requirements: `SPS30-003` through `SPS30-007`; `DIAG-002`, `DIAG-004`, `DIAG-016`, `DIAG-017`,
`DIAG-019`; `TEST-004`

## Outcome

- SPS30 reads its non-clearing CRC-protected Device Status Register every 60 seconds in Measurement-Mode and
  once when recovery begins.
- Background status failure updates only the generic device-status diagnostic. It does not replace acquisition,
  increment acquisition/consecutive-error counters, change lifecycle/metrics, or start recovery.
- A newly observed, changed, or post-clear recurring known fan-speed/fan/laser fault emits one typed ERROR event;
  identical contiguous fault and background-read-failure episodes are suppressed.
- `/api/station` exposes one common `device_status` object for every device. SPS30 reports it supported; other
  maintained drivers report `supported=false` because their reviewed interfaces lack an equivalent safe,
  non-disruptive runtime hardware-health read.
- Existing Preact diagnostics render that common projection. Attention factors/actions now use exhaustive
  presentation mappings, preserving `PM2.5`, `PM10`, `CO₂`, and `tVOC` instead of formatting raw identifiers.
- The dependency-free soak collector maps truncated responses and peer disconnects to bounded `sample_failed`
  records and continues after a previously successful baseline.

## Verification

- `./tools/check.sh quick`: pass.
- `./tools/check.sh full`: pass; 29 normal/sanitized host executables, Clang-Tidy over 89 files,
  reproducible Web assets, protected target, and default/no-sensors profile evidence.
- Images: default 1,346,832 B; protected-storage 1,355,440 B; no-sensors 1,266,864 B.
- Ordinary image flashed through native USB. All five accepted devices reached `operational`; SPS30 reported
  `raw_status=0`, `fault_mask=0`, and zero acquisition errors after its first periodic read.
- Real-browser QA passed at the default desktop viewport and 390x844: corrected profile labels were visible,
  the generic SPS30 status was readable, and Settings/Diagnostics had no horizontal overflow.

## Remaining evidence boundary

The zero register proves only the sampled healthy state. It does not explain the earlier correlated SPS30/SCD30
incident or exclude a transient shared 5 V/ground disturbance, SPS30 module/fan defect, contamination, or a fault
shorter than the 60-second sampling interval. Continue with unchanged-firmware long-run observation, then compare
without SPS30 and with isolated SPS30 power if the incident recurs.
