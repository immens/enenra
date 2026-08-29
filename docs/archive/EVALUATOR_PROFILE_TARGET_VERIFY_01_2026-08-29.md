# Task `EVALUATOR-PROFILE-TARGET-VERIFY-01`: live profile transaction feedback

Status: complete

Requirements: AQI-019, CFG-004, CFG-010, CFG-012, WEB-002, WEB-003, WEB-007, WEB-008

Depends on: `EVALUATOR-PROFILE-01`

Blocked by: none

## Outcome

- The evaluator editor now associates terminal success with the mutation observer's exact `resulting_revision`.
  The expected configuration refresh keeps that acknowledgement visible, while a different external revision still
  replaces the stale draft and clears stale feedback.
- Password confirmation remains browser-local and is cleared after each completed transaction.
- The adjacent Weather editor no longer renders two warnings for one missing-location prerequisite. Its location
  summary now provides the single explanation and the disabled enable control remains the behavioral guard.

## Target evidence

- The ordinary 1,341,600-byte image was built and flashed on the connected ESP32-S3 profile. Its application ELF digest was recorded.
- Live expert editing changed worsening dwell from 30 to 31 seconds. The success acknowledgement remained visible
  after revision refresh, the password input was empty, and diagnostics reported the modified generation.
- Selecting and applying factory values returned worsening dwell to exactly 30 seconds. The same durable terminal
  acknowledgement and password clearing held; diagnostics reported `indoor_attention_v1`, factory version 1,
  configuration generation 5, and `modified=false`.
- Web remained responsive. At more than thirteen minutes uptime, SCD41 and SCD30 were operational and accepting fresh
  frames, and the other three accepted sensors were operational during the preceding complete snapshot.

## Validation

- `./tools/check-web-assets.sh` passed with byte-identical double output and 60,206 embedded bytes.
- `./tools/check.sh quick` passed.
- `./tools/check.sh full` passed on the final source: ordinary 1,341,600 B, protected-storage 1,350,128 B, and
  no-sensors 1,265,792 B.

## Remaining observation

An earlier snapshot showed SCD41 still labelled operational while its last accepted frame was over nine minutes old.
SCD30 was not a fallback in that snapshot: its fixed CO2 priority is higher, so it was the expected canonical source.
The SCD41 age remains a separate readiness/lifecycle observation. It did not reproduce during the more-than-
thirteen-minute post-flash check and needs focused evidence before any recovery-policy change.
