# Project status

Last updated: 2026-08-29

Stage: phase 7 implementation

Active item: none. `SCD4X-DATA-READY-STALL-DIAG-01` is the next ready item.

## Current outcome

- `MANUAL-TIME-SYNC-01` is complete. Settings now exposes one authorized, non-persistent browser-to-system UTC
  synchronization operation with bounded progress/result feedback and no free-form calendar editor.
- Manual time passes through a fixed-capacity Web/station mailbox and the common wall-clock service. The pinned target
  adapter uses `settimeofday()`; accepted input is limited to 2000..2199. SNTP events are consumed once, so an old
  snapshot cannot undo a later manual update while a genuinely new synchronization can supersede it.
- Owner credentials never leave the HTTP authentication boundary. The observer is secret-free, current-boot manual
  time remains usable after a later platform/RTC-side failure, and no time value or operation state is persisted.
- The connected baseline remains: five sensor families, transactional configuration/inventory, SPS30 maintenance,
  volatile history/events, Weather, MQTT, network/time diagnostics, RGB, optional SSD1306, and GPIO8 bootloader-owned
  project-data reset. Automatically changing sensor/measurement/evaluator/maintenance state is never persisted.
- `PHASE7-CLOSURE-AUDIT-01` found no forgotten ready runtime subsystem. It corrected stale SRS composition wording
  left behind by `DEC-130`: current product services are mandatory in the source graph, while MQTT and Weather remain
  runtime-optional. The remaining boundaries are physical/owner decisions or release evidence, not hidden code tasks.
- `MANUAL-TIME-TARGET-VERIFY-01` is complete: the ordinary image is flashed, authorized browser UTC reached
  `succeeded/applied`, the password cleared, and source `manual` survived unchanged SNTP snapshots for 148 seconds.
- `EVALUATOR-PROFILE-TARGET-VERIFY-01` is complete. Profile success feedback now survives only its exact resulting
  configuration revision; external revisions still reset stale drafts. Live target review applied 30-to-31-second
  dwell, cleared the password, and restored exact factory value 30 with `modified=false` and generation 5.
- Weather's missing-location prerequisite now has one explanation in its summary instead of a duplicate error.
- `WEB-LOCATION-TIME-COPY-01` is complete. Settings now distinguishes saved coordinates from Weather's conditional
  display-label prerequisite and presents the typed wall-clock source as `SNTP` through the shared label mapper.

## Current verified baseline

- Native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA slots and separate
  system/project NVS.
- `./tools/check-host.sh normal`, `./tools/check.sh quick`, and `./tools/check.sh full` pass: 27 normal/sanitized host
  executables, TypeScript, formatting/policy gates, Clang-Tidy over 89 files, protected target, reproducible Web, and
  target profile evidence.
  Images: ordinary 1,341,616 B; protected-storage 1,350,144 B; no-sensors 1,265,808 B.
- Generated compressed Web assets are 60,224 B. The fixed target Web state is 42,536 B against its 42 KiB guard,
  leaving 472 B of guard headroom.
- The final ordinary image was flashed and live-verified with application ELF digest. Live Web showed the saved coordinates,
  conditional Weather label prerequisite, and acronym-correct SNTP source; target resource headroom remained healthy.
- The phase-7 closure update passes `./tools/check.sh quick`; `./tools/check-context.sh audit` passes with 3,006
  always-read words, no exact duplicate prose candidates, and valid active-document links.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Final-display brightness/night settings remain under `Q-CFG-002`; release
  HMAC provisioning requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Start `SCD4X-DATA-READY-STALL-DIAG-01`: inspect the readiness path and run bounded focused SCD4x diagnostics for at
least the previously observed nine-minute interval before proposing any lifecycle/recovery change.
