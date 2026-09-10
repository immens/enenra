# Project status

Last updated: 2026-09-10

Stage: phase 7 implementation

Active: `BUILD-TIMESTAMP-01` is complete and target-verified. `FINAL-DISPLAY-UI-01` remains the next feature slice;
the display defects observed during fallback testing were intentionally not changed.

## Current result

- ESP-IDF 6.0.3 pins/security fixes are reviewed under `DEC-181`; the complete bounded MQTT, Weather, HTTP,
  browser-recovery, authority, and time corrections are recorded with tests/resources in the
  [correction evidence](docs/audits/AUDIT_CORRECTIONS_2026-09-05.md) and [SDK evidence](docs/audits/SDK_PATCH_2026-09-05.md).

## Validation

- Incremental `./tools/check.sh full --metrics` passes 37 host executables, sanitizers, 105-file Clang-Tidy,
  deterministic Web assets, policy/integration, the ordinary target, protected storage, and one inverse driver/OLED
  profile. Images: ordinary 1,809,696 bytes; protected 1,818,544; no sensors plus OLED 1,740,016.
- The generated ordinary timestamp is `2026-09-10 17:15:46Z`; a consecutive no-op `idf.sh build` retained timestamp,
  Web asset, ELF, and BIN mtimes/SHA. Repeated profile checks report `refreshed=false`. The ordinary
  graph excludes SSD1306 project objects and U8g2 symbols. Generated Web dependencies exclude `node_modules`.
- The flashed ordinary image reports that exact UTC timestamp, fresh 30,718 ms uptime, SDK 6.0.3, ELF digest, and `ssd1306_output=false`; its SHA matches
  the local ELF. Existing NVS settings were preserved.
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
- Waveshare 29318 passes LCD, direct four-corner touch, event-driven input, and read-only card bring-up. Slice 2 renders
  the portrait 320 by 480 four-group `StationModel`/36-bucket summary with fixed external projection storage, bounded
  coalescing, and simulator state coverage. The module-specific display-function init supersedes the earlier X-mirror
  compensation; direct four-corner touch and the separately introduced 40 MHz SPI clock pass physically.
  Boot heap reserve remains below `NFR-009`; readability, sustained resources, and `TEST-026` remain open. The known
  panel-uniformity band and `HW-029` card isolation are separate.

## Exact next action

Resume `FINAL-DISPLAY-UI-01` only on owner direction; do not fold the observed display-layout defects into the
completed build task.
`BME280-NOT-READY-01` remains deferred until after display work and soldered sensor-bus rework. Protection-device
sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI work is active. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
