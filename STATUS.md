# Project status

Last updated: 2026-09-09

Stage: phase 7 implementation

Active: `FINAL-DISPLAY-UI-01`; the portrait StationModel/history-backed main summary is flashed and awaits owner
physical-layout acceptance. The mode-3/vendor-init/direct-touch cleanup and separate 40 MHz SPI validation pass.

## Current result

- ESP-IDF 6.0.3 pins/security fixes are reviewed under `DEC-181`; the complete bounded MQTT, Weather, HTTP,
  browser-recovery, authority, and time corrections are recorded with tests/resources in the
  [correction evidence](docs/audits/AUDIT_CORRECTIONS_2026-09-05.md) and [SDK evidence](docs/audits/SDK_PATCH_2026-09-05.md).

## Validation

- `./tools/check.sh full` passes: 37 host executables, sanitizers, 105-file Clang-Tidy, Web/API recovery and
  deterministic assets, embedded policy/integration, exclusion evidence, and three target profiles. Images: ordinary
  1,821,824 bytes; protected 1,830,640; no sensors 1,727,200.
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
  compensation; direct four-corner touch and the separately introduced 40 MHz SPI clock pass physically. The running
  ordinary image reports build digest.
  Boot heap reserve remains below `NFR-009`; readability, sustained resources, and `TEST-026` remain open. The known
  panel-uniformity band and `HW-029` card isolation are separate.
- `/api/diagnostics/platform` currently exposes ESP-IDF `esp_app_desc` compilation metadata. Its date/time can remain
  from configuration across an incremental relink even when the ELF SHA changes; the Web label must not imply an exact
  image-build instant until that tradeoff is resolved.

## Exact next action

Review text and graph readability, adverse/fallback/device-fault semantics, and sustained GUI/internal-memory
evidence against the corrected portrait frame, then iterate the exact layout and promote later detail, diagnostics,
maintenance, brightness/night-mode, and navigation slices.
`BME280-NOT-READY-01` remains deferred until after display work and soldered sensor-bus rework. Protection-device
sizing remains `Q-HW-015`.

RTC/final display/final-bus/final-assembly gates remain hardware-blocked. Imported evidence publication hygiene
and release provisioning are separate outstanding gates, not implied by development flashing.
