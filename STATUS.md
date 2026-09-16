# Project status

Last updated: 2026-09-16

Stage: phase 7 implementation

Active: `BME280-NOT-READY-01` awaits its first spontaneous raw-unavailable capture after target verification.
`FINAL-DISPLAY-UI-01` is paused; its observed display defects remain unchanged.

## Current result

## Validation

- `BOSCH-007` retains one fixed volatile first raw-unavailable frame, field mask, trigger interval, and one
  best-effort `0xF2`--`0xF4` register read. The original `not_ready` and recovery policy remain unchanged; ordinary
  samples add no bus read. The common station API and Web Diagnostics expose the capture or `null`.
- `./tools/check.sh full` passes 37 host executables, sanitizers, Clang-Tidy, reproducible Web assets, policy,
  ordinary/protected/no-sensors target profiles. Ordinary image: 1,811,232 bytes. Browser QA confirms the existing
  sensor list on desktop and narrow viewport; the fault-only row and captive view await a reachable fault/portal.
- The ordinary image on target reports build `2026-09-16 08:18:47Z`, ESP-IDF 6.0.3, and the ELF digest, matching the local ELF. NVS was
  preserved. All seven accepted sensors were visible with zero acquisition errors and BME280 capture `null` immediately
  after boot; this is not evidence that the intermittent fault has stopped.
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

Leave the station on external power. After the next BME280 acquisition error, inspect the first-fault object on the
Web Diagnostics sensor row or in `/api/station`; read raw-field mask, trigger interval, and `0xF2`--`0xF4` bytes before
reboot/rescan. Then decide whether timing, Bosch mode, power, or module hardware needs testing. Do not change display
layout or measurement policy before reading the evidence. Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI work is active. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
