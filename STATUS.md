# Project status

Last updated: 2026-08-31

Stage: phase 7 implementation

Active item: none; the guarded SGP30 image is ready for independent observation.

## Current outcome

- The phase-7 baseline covers configuration/inventory, diagnostics, network/time, Web, Weather, MQTT, maintenance,
  volatile history/events, RGB, optional SSD1306, project-data reset, manual time, and evaluator profiles.
- SCD4x, SCD30, and SPS30 bound ready-false progress; encoded SCD4x/SCD30/SGP30 inputs are changed-only and retain
  physical-application evidence. Common diagnostics preserve boot-lifetime acquisition counts and the latest cause.
- Absolute humidity is a consumer-gated stateless evaluator under `firmware/evaluators`; SGP30 owns wire encoding.
- The unchanged pre-fix image reached 24.034 h with all five drivers operational. SGP30 retained 174 recovered
  measurement NACKs (7.240/h); SCD30, SCD41, and SPS30 retained zero acquisition errors. BME280 changed from zero errors
  at 12 h 6 min to 50 `invalid_measurement` results (2.080/h), including bounded recovery episodes.
- SGP30 now waits 16 scheduler ms from its pre-command timestamp before reading `measure_iaq`: 12 ms manufacturer
  processing, up to 3 ms for the command at the maintained 10 kHz minimum, and 1 ms timestamp truncation. Humidity and
  other driver-input exclusions remain enforced; typed diagnostics retain command/read attribution.
- The dependency-free soak helper records compact minute samples and full payloads only at significant boundaries. It
  retains no target URL, survives interruption, supports the old image without `io_operation`, and has a public issue flow.
- Canonical-source preference is now authored only in `firmware/main/station/source_preferences.h`, ordered separately
  per capability with explicit equivalent SCD4x tiers. Drivers expose source facts without product preference;
  composition resolves each enabled pair once to a private compact ordinal and the steady-state aggregator retains one
  fixed-size comparison. The integration analyzer requires every driver source ID exactly once in the catalogue.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate system/project NVS.
- The last complete gate passed 29 normal/sanitized host executables, Web, policy/static checks, protected target, and
  profile evidence. Gate images: ordinary 1,345,728 B; protected 1,354,112 B; no-sensors 1,265,824 B.
- The captured image is the pre-fix gate build `Aug 30 2026 00:28:43`. Its complete
  24.034-hour evidence bundle remains outside the repository and contains no configured target URL.
- The complete gate passed after the SGP30 correction without changing image sizes. Ordinary build
  `Aug 31 2026 11:26:25`, was flashed and reached `ready`; all five initial acquisition
  counters were zero and SGP30's absolute-humidity command had been physically applied.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Final-display brightness/night settings remain under `Q-CFG-002`; release
  HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.
- SCD4x exposes no safe runtime reset-cause/measurement-mode discriminator. The observed valid ready-false stream
  proves sensor-side no-progress but cannot distinguish a sensor-only supply reset into idle state from an internal
  measurement-state stall. External pressure compensation correlates with the reproduced failures but is not yet
  identified as their cause; the manufacturer documents both runtime pressure-update commands as supported.
- The pressure correlation is not a reproduced root cause. A current 20-minute run of the former ordinary image also
  remained healthy; the earlier incidents were much rarer. The changed-only image therefore needs a long run, and an
  infrequent scheduled SCD30 refresh remains the first fallback if the official in-band path still correlates with stalls.
- The source-preference image reproduced nine recovered SGP30 response-read NACKs in about 56 minutes while every
  humidity application succeeded; its owner-run soak was stopped before this timing correction. Other drivers had none.
- The image recorded an SGP30 response-read NACK at uptime 207.437 seconds, away from humidity application. It
  stayed operational; every other driver retained zero errors.

## Exact next action

Run the guarded image for 24 hours on external power, capture the final diagnostics, and compare SGP30's read-NACK rate
with the saved 7.240/h pre-fix evidence before changing transport or hardware.
