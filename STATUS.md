# Project status

Last updated: 2026-08-28

Stage: phase 7 implementation

Active item: none. `SYSTEM-LOCATION-01` is complete; the next connected-product slice requires owner
selection or resolution of its remaining material questions.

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
- The accepted always-powered MQTT model is one retained QoS-0 complete-state snapshot plus separate retained
  QoS-1 online/offline availability/LWT. It coalesces latest state without offline history and exposes no commands,
  per-metric topics, or current Home Assistant Discovery.
- One mandatory allocation-free `system_location` component now owns `system.location.{latitude,longitude,label}`.
  Weather owns only enablement/cadence and consumes the shared location; Web provisionally edits it under Device
  preferences while keeping an explicit, separate IANA time-zone choice. Configuration schema 5 intentionally
  rejects the obsolete Weather-owned schema-4 layout without compatibility or migration code.
- Future ambient illuminance is classified as a local-system I2C1 peripheral for device behavior, not a sensor
  driver, accepted-inventory device, canonical environmental metric, evaluator input, or Weather dependency.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA app slots,
  separate system/project NVS, OTA metadata, and coredump reserve.
- `./tools/check.sh full` passes all 26 normal/sanitized host executables, policy gates, parallel Clang-Tidy,
  protected target, reproducible Web, and driver/OLED graph evidence. Images are ordinary 1,265,600 B,
  protected-storage 1,274,304 B, and no-sensors 1,192,816 B.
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
- MQTT implementation still requires exact device-ID derivation, versioned JSON schema, cadence/transition triggers,
  and broker/plaintext/TLS trust and credential bounds under the narrowed `Q-MQTT-001`.
- The connected bench target still runs the preceding schema. Its project configuration must be explicitly erased
  or factory-reset when schema 5 is next flashed; no automatic migration or compatibility fallback exists.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Resolve the remaining `Q-MQTT-001` device identity, payload, cadence, bounded settings, and transport/trust
choices before starting the MQTT implementation slice.
