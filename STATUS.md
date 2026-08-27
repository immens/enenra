# Project status

Last updated: 2026-08-27

Stage: phase 7 implementation

Active item: none. The next unblocked phase 7 item requires owner selection.

## Current outcome

- The fixed-capacity product graph has five sensor families, canonical evaluation, transactional configuration/inventory,
  volatile history/events, network/captive Web, RGB, optional SSD1306, one UTC/time-zone service, and a default-disabled
  bounded Open-Meteo weather path.
- Bulk trend storage is external BSS; the N16R8 target uses stable 80 MHz Octal PSRAM. The minimum eventual memory profile
  remains a complete-feature measurement rather than a current product constraint.
- The project JSON reader/writer is now one shared allocation-free complementary codec used by Web and weather schemas;
  no second JSON parser/generator dependency was introduced.
- The repository weather contract now requests model-current conditions plus six native-hourly records,
  including current dew point, wind direction/gusts, and visibility. Daily and interpolated 15-minute provider data
  are absent; sunrise/sunset remains a separate future local derivation.
- The connected target runs the compact-weather image with current dew point. Its boot completed, system time
  synchronized, and the live local weather API reported ready/fresh state with a non-null dew-point value.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA app slots,
  separate system/project NVS, OTA metadata, and coredump reserve.
- `./tools/check.sh full` passes all 25 normal/sanitized host executables, policy gates, parallel Clang-Tidy over
  80 production files, protected target, reproducible Web, and driver/OLED graph evidence. Images are ordinary
  1,265,712 B, protected-storage 1,274,400 B, and no-sensors 1,192,912 B.
- Weather provider/cache bulk storage uses 5,248 bytes of caller-owned external BSS; trend history remains 32,256 bytes
  in external BSS. Compared with the preceding ordinary baseline, the weather/Web/HTTPS vertical slice adds 179,264
  image bytes. No project-owned dynamic allocation or recurring RTOS object was added.
- At 342 seconds uptime with live weather, internal heap was healthy at 181,111/314,571 bytes free/total, PSRAM at
  8,325,952/8,330,972 bytes, Web stack minimum free at 2,680/6,144 bytes, and station stack minimum free at
  2,464/8,192 bytes. The 30-second station window reported 20.65% wall share, 105.7 ms maximum pass, and 58 ms maximum
  scheduler lateness.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and the remaining setting families/evaluator overrides require
  `Q-CFG-002`/`Q-CFG-005`; release HMAC provisioning
  requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Select the next unblocked phase 7 slice. `REQ-I2C-01` remains blocked by its hardware acceptance questions.
