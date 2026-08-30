# Project status

Last updated: 2026-08-30

Stage: phase 7 implementation

Active item: `SGP30-TRANSIENT-NACK-01` — host-side command-duration and retained transport-phase correction while the
accepted target image continues its uninterrupted comparison run.

## Current outcome

- The phase-7 baseline covers configuration/inventory, diagnostics, network/time, Web, Weather, MQTT, maintenance,
  volatile history/events, RGB, optional SSD1306, project-data reset, manual time, and evaluator profiles.
- SCD4x, SCD30, and SPS30 bound ready-false progress; encoded SCD4x/SCD30/SGP30 inputs are changed-only and retain
  physical-application evidence. Common diagnostics preserve boot-lifetime acquisition counts and the latest cause.
- Absolute humidity is a consumer-gated stateless evaluator under `firmware/evaluators`; SGP30 owns wire encoding.
- The current changed-only image ran 12 h 6 min with SCD41/SCD30/BME280/SPS30 at zero acquisition errors and all five
  drivers operational. SGP30 retained 73 recovered measurement NACKs, approximately six per hour; aggregate evidence
  does not establish their distribution.
- The pinned SGP30 implementation requires 10 ms after humidity application. Enenra previously allowed the next
  measurement sooner; the same audit found a missing official 1 ms SCD4x pressure delay and confirmed SCD30's existing
  10 ms delay. Host code now enforces all three through existing deadlines and retains attempted I/O operation so a NACK
  is attributable to command write or response read. Fixed common results remain at most eight bytes.
- A dependency-free host helper now captures one bounded snapshot or a monotonic timed JSON-lines run. Minute samples are
  compact; complete endpoint payloads are retained only at start/end, restart, station transition, or device error/state
  changes. It records no target URL, remains usable after interruption, and has a documented public issue-report flow.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate system/project NVS.
- The last complete gate passed 27 normal/sanitized host executables, Web, policy/static checks, protected target, and
  profile evidence. Images: ordinary 1,344,240 B; protected 1,352,624 B; no-sensors 1,265,280 B.
- The running image is still the pre-fix gate build `Aug 30 2026 00:28:43`; it has not
  been interrupted or flashed during this host correction.
- The correction and helper pass seven Python regressions plus the complete normal/sanitized/Clang-Tidy/Web/target gate.
  New unflashed images: ordinary 1,345,216 B; protected 1,353,584 B; no-sensors 1,265,824 B.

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

## Exact next action

Keep the current target image uninterrupted until its 24-hour snapshot, capture that pre-fix evidence with the new host
helper, then flash the already verified correction and begin the corresponding monitored post-fix run.
