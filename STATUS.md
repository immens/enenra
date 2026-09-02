# Project status

Last updated: 2026-09-02

Stage: phase 7 implementation

Active item: `SGP41-DRIVER-01` requirements/reference assessment.

## Current outcome

- The phase-7 baseline covers the connected foundation, maintenance, volatile history/events, RGB, optional SSD1306,
  project-data reset, manual time, and evaluator profiles; forced/field calibration remains excluded.
- SCD4x, SCD30, and SPS30 bound ready-false progress. Encoded SCD4x/SCD30/SGP30 inputs are changed-only and retain
  physical-application evidence; absolute humidity is a consumer-gated stateless evaluator.
- SGP30 now waits 16 scheduler ms from its pre-command timestamp before reading `measure_iaq`: 12 ms manufacturer
  processing, up to 3 ms for the command at the maintained 10 kHz minimum, and 1 ms timestamp truncation. Humidity and
  other driver-input exclusions remain enforced; typed diagnostics retain command/read attribution.
- The soak helper records minute samples and significant boundaries; SPS30 independently exposes its non-clearing
  hardware status every 60 seconds through common diagnostics.
- Canonical-source preference is now authored only in `firmware/main/station/source_preferences.h`, ordered separately
  per capability with explicit equivalent SCD4x tiers. Drivers expose source facts without product preference;
  composition resolves each pair to a compact ordinal. The integration analyzer requires every source ID once.
- The SHT4x slice exposes one provider across `0x44`/`0x45`/`0x46`, reports only family identity plus opaque serial,
  and adds bounded high-precision temperature/humidity acquisition ahead of BME280.
- Controlled inventory generation 2 contains six matched devices. The SHT4x endpoint at `0x44` is operational and
  supplies canonical temperature/humidity; derived absolute humidity reaches SGP30 with SHT4x provenance through
  the existing applied driver-input contract.
- The Web presentation catalogue now preserves the intentional `SHT4x` spelling while API/log/MQTT/inventory IDs
  remain `sht4x`. Driver integration explicitly requires a human-facing family/model mapping when generic casing or
  punctuation is insufficient. An accepted rescan also retains its browser correlation until a proposal, explicit
  restart state, or post-restart unchanged inventory is observed instead of producing a false terminal timeout.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate system/project NVS.
- The SHT4x ordinary image passed the complete 30-test host/sanitized, Clang-Tidy, protected-storage,
  reproducible-Web, and driver/OLED-profile gate. Images: ordinary 1,353,920 B; protected 1,362,608 B; no-sensors
  1,269,312 B. The final ordinary image is device-reported as build `Sep 2 2026 19:07:02`, build digest, matching the local ELF with fresh uptime.
  Browser QA rendered `SHT4x` correctly and an unchanged controlled rescan ended with an explicit unchanged-inventory
  result instead of timing out; generation 2 remained six matched devices.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical acceptance; final display/input
  and release HMAC provisioning remain unresolved.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.
- Rare SCD4x/SCD30 no-progress and recovered SGP30 NACK incidents remain observational risks without a reproduced
  root cause. Existing bounded recovery, typed diagnostics, and the soak collector remain the evidence path.
- The final unchanged-rescan restart retained one recovered SHT4x response-read NACK; the driver remained operational,
  canonical, and error-free consecutively. Treat recurrence rate as observation evidence, not a failed identity path.

## Exact next action

Begin `SGP41-DRIVER-01` with the mandatory official-component/manufacturer-reference assessment and resolve the
normative family identity, Gas Index capability, conditioning/input, algorithm-state, and SGP30 coexistence contract
before production implementation.
