# Task `MANUAL-TIME-TARGET-VERIFY-01`: live manual wall-clock verification

Status: complete

Requirements: TIME-002, TIME-004, WEB-002, WEB-008, WEB-009, SEC-006, SEC-008, DIAG-003

Depends on: `MANUAL-TIME-SYNC-01`

Blocked by: none

## Target evidence

- Flashed the ordinary 1,341,584-byte image through native USB without erasing the project-data partition. Target
  identity was ESP-IDF v6.0.2, board profile `ai-s3-devkitc1-n16r8`, and application ELF digest.
- The previously running target still contained schema 6. The new schema-7 image correctly rejected that record and
  entered safe defaults/captive access without a migration; the owner restored settings through captive access.
- Settings displayed the shared clock and accepted one authorized browser-time operation. The UI reported success
  and `Source: Manual`; the password field was empty after completion.
- The public observer reached `succeeded/applied` with one correlated request, zero detail, and no credential. Time
  diagnostics reported `valid/manual` with the same accepted UTC.
- After 148 seconds and many station cycles, diagnostics still reported source `manual`; the unchanged historical
  SNTP snapshot did not replay. No genuinely new SNTP event occurred in the bounded observation, so normal later
  supersession remains host-tested rather than forced on target.
- LAN Web remained responsive and a complete current `StationModel` continued publishing five operational accepted
  devices and current environmental metrics.

## Resource observation

At roughly ten minutes uptime, internal heap was 163,587 of 295,067 bytes free with a 137,455-byte minimum; Web and
station task peak stack use were 60.22% and 33.79%. The 30-second station window reported 20.02% wall share,
76.977 ms maximum pass, and 43 ms maximum scheduler lateness. All reported headroom states were healthy.

## Remaining boundary

No accepted RTC is present, so RTC writeback/warning behavior remains blocked on `Q-HW-014`. The live station snapshot
also exposed a separate pre-existing observation: SCD41 remained labelled operational while its success age exceeded
nine minutes. SCD30 was the expected canonical CO2 source because its fixed priority is higher, not a fallback caused
by that age. The SCD41 readiness/lifecycle observation requires focused diagnosis.
