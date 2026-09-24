# Project status

Last updated: 2026-09-24

Stage: phase 7 implementation

Active: no implementation task. Resume the joint external-power BME280/SFA40 observation.
`RUNTIME-FAULTS-01` weather success remains externally blocked while Open-Meteo is unreachable from the
device network. `FINAL-DISPLAY-UI-01` remains paused.

## Current result

- `DEC-192` is implemented: Web loads a compact history catalogue and lazily fetches only the selected
  full-day series; the ten-column 288-bucket PSRAM ring remains unchanged. Scope and evidence are archived
  in [`WEB_HISTORY_LAZY_PACKET_2026-09-24.md`](docs/archive/WEB_HISTORY_LAZY_PACKET_2026-09-24.md).
- History selection now retains chart geometry and scroll position while the replacement series loads;
  live measurements are archived in
  [`WEB_HISTORY_LAYOUT_STABILITY_2026-09-24.md`](docs/archive/WEB_HISTORY_LAYOUT_STABILITY_2026-09-24.md).
- Prior BME280/SCD30/weather corrections and their target boundary are archived in
  [`RUNTIME_FAULTS_PACKET_2026-09-24.md`](docs/archive/RUNTIME_FAULTS_PACKET_2026-09-24.md).
- SFA40 remains accepted/live as independent HCHO; its joint BME280 soak is pending. Final-display UI
  review remains paused with the hardware path verified.

## Validation

- `./tools/check.sh full` passes all 38 normal and sanitized host tests, Clang-Tidy, deterministic
  73,954-byte Web assets, and ordinary/protected-storage/driver-OLED target profiles. Images are
  1,817,024 / 1,825,216 / 1,741,184 bytes respectively.
- The ordinary image was flashed without NVS erase. Target catalogue/single-series/suffix/rejection and
  distinct-ETag checks passed. Live chart replacement retained the exact document/section height and
  scroll position throughout loading at 677 by 781 pixels.

## Exact next action

Run the station from external power for the joint BME280/SFA40 soak. Repeat one weather acquisition when
Open-Meteo is reachable from the device network; read volatile fault evidence before any reset or flash.
Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
