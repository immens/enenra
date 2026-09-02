# Project status

Last updated: 2026-09-02

Stage: phase 7 implementation

Active item: none; `CORE-AFFINITY-01` is next.

## Current outcome

- The phase-7 baseline covers the connected foundation, maintenance, volatile history/events, RGB, optional SSD1306,
  project-data reset, manual time, and evaluator profiles.
- Forced/field calibration and calibration wizards are excluded; pending work covers fixed SCD30/SCD4x ASC policy and
  read-only diagnostics without a metrological claim.
- SCD4x, SCD30, and SPS30 bound ready-false progress; encoded SCD4x/SCD30/SGP30 inputs are changed-only and retain
  physical-application evidence. Common diagnostics preserve boot-lifetime acquisition counts and the latest cause.
- Absolute humidity is a consumer-gated stateless evaluator under `firmware/evaluators`; SGP30 owns wire encoding.
- The pre-fix image reached 24.034 h with five drivers operational: SGP30 retained 174 recovered NACKs (7.240/h);
  SCD30/SCD41/SPS30 retained zero errors; BME280 retained 50 `invalid_measurement` results (2.080/h).
- SGP30 now waits 16 scheduler ms from its pre-command timestamp before reading `measure_iaq`: 12 ms manufacturer
  processing, up to 3 ms for the command at the maintained 10 kHz minimum, and 1 ms timestamp truncation. Humidity and
  other driver-input exclusions remain enforced; typed diagnostics retain command/read attribution.
- The dependency-free soak helper records minute samples and full payloads at significant boundaries, survives
  interruption/truncated responses, and has a public issue flow.
- SPS30 now reads its non-clearing hardware status every 60 seconds independently of acquisition/lifecycle and exposes
  the common supported/unsupported projection through the station API and existing Web diagnostics.
- Web attention, device/service/time, inventory, driver-input, and maintenance vocabularies use exhaustive maps.
  Only extensible diagnostics retain the acronym-aware fallback.
- Canonical-source preference is now authored only in `firmware/main/station/source_preferences.h`, ordered separately
  per capability with explicit equivalent SCD4x tiers. Drivers expose source facts without product preference;
  composition resolves each pair to a compact ordinal. The integration analyzer requires every source ID once.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate system/project NVS.
- The complete gate passed 29 normal/sanitized host executables, Web, policy/static checks, protected target, and
  profile evidence. Images: ordinary 1,347,888 B; protected 1,356,496 B; no-sensors 1,267,920 B.
- The ordinary image was flashed. Desktop and 390x844 browser QA found no overflow or raw PM-label leakage; the expert
  profile renders `PM2.5`, `PM10`, `CO₂`, and `tVOC` through the catalogue.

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
- The 16 ms image completed a stationary 24-hour run on the replacement adapter without reboot or collector loss.
  SGP30 retained 79 recovered response-read NACKs (3.292/h); every other driver retained zero acquisition errors and
  SPS30 status stayed clear. All minute samples were ready; one SGP30 source gap lasted 277 ms.
- Two intentional SPS30 fan-cleaning operations paused its sources for 8.0 and 9.7 seconds, succeeded, and did not
  provoke an SPS30/SCD30 acquisition error or device-status fault.

## Exact next action

Keep the image and physical setup unchanged for the next controlled comparison. If the SGP30 NACK investigation
continues, change one variable: first run without SPS30, then with isolated SPS30 power. `CORE-AFFINITY-01` may proceed.
