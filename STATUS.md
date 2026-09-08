# Project status

Last updated: 2026-09-08

Stage: phase 7 implementation

Active: `FINAL-DISPLAY-UI-01`; Slice 1 is physically verified and the StationModel-backed main-screen slice is next.

## Current result

- ESP-IDF 6.0.3 pins/security fixes are reviewed under `DEC-181`; the complete bounded MQTT, Weather, HTTP,
  browser-recovery, authority, and time corrections are recorded with tests/resources in the
  [correction evidence](docs/audits/AUDIT_CORRECTIONS_2026-09-05.md) and [SDK evidence](docs/audits/SDK_PATCH_2026-09-05.md).

## Validation

- `./tools/check.sh full` passes: 35 host executables, sanitizers, 103-file Clang-Tidy, Web/API recovery and
  deterministic assets (73,112 bytes), embedded policy/integration, exclusion evidence, and three target profiles.
  Images: ordinary 1,695,904 bytes; protected 1,704,752; no sensors 1,601,200.
- The connected image reports SDK 6.0.3. Cold Web snapshots use 21,000 PSRAM bytes; the 14,060-byte plaintext
  request buffer remains internal but moved from `.data` to `.bss`.
- The [48-hour connected soak](docs/archive/CURRENT_HARDWARE_SOAK_48H_2026-09-07.md) completed 2,881/2,881
  samples without restart, collection failure or device loss. Station maxima improved to 70.616 ms pass time
  and 91 ms steady-state lateness. Current free space stayed flat; boot low-water reached 42,728/263,883 bytes
  (16.2% reserve), below `NFR-009`.
- SCD41, SGP30, SGP41, SHT4x and SPS30 retained zero acquisition errors. SCD30 had one isolated CRC mismatch.
  BME280 returned 362 raw-unavailable sentinels, triggered eight short successful recoveries, then ran 22.8
  hours without another failure; this is a bounded driver/device investigation, not established bus failure.
- Live acceptance verifies LAN, HTTPS Weather, seven sensors, bounded HTTP handling and corrected IPv4-mapped
  authority. Minimum internal heap was 96,456/284,891 bytes after active Weather, MQTT and six parallel Web requests.
- Owner-controlled broker loss and restoration preserve local services and resources. The corrected target reports
  two connections, one disconnection, no publication failures, and 88,840/284,891-byte minimum internal heap.
- Waveshare 29318 passes the 480 by 320 test pattern, all touch corners, and a read-only sector-zero access on a valid
  32 GB card. A failed legacy card heated and disturbed module power; `HW-029`/`TEST-029` require final-carrier current
  limiting and fault isolation. Slice 1 now proves the shared `DisplayUi` through the exact SDL fixture and physical
  LVGL path: first partial flush 569 us at 20 MHz SPI, CPU1/priority 4, 2,368/6,144 GUI-stack bytes free after repeated
  touch, two 20-line PSRAM draw buffers, and LVGL's fixed 64 KiB pool in external BSS. The ordinary image is 1,695,904
  bytes (+265,712). A vertical light band reproduced by direct dark/gray solid fills but not saturated/white fills,
  isolating it from LVGL and DMA as panel-uniformity evidence. Full product pages and `TEST-026` remain future work.

## Exact next action

Implement Slice 2 of `FINAL-DISPLAY-UI-01`: define the bounded display projection of complete `StationModel`
generations and construct the full-scale main screen against simulator fixtures for valid, warm-up, degraded, stale,
unavailable, fallback, environmental-attention, and device-fault states before physical acceptance.
`BME280-NOT-READY-01` remains deferred until after display work and soldered sensor-bus rework. Protection-device
sizing remains `Q-HW-015`.

RTC/final display/final-bus/final-assembly gates remain hardware-blocked. Imported evidence publication hygiene
and release provisioning are separate outstanding gates, not implied by development flashing.
