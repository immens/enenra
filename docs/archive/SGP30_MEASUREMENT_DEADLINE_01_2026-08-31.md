# Completed task `SGP30-MEASUREMENT-DEADLINE-01`

Status: complete

Requirements: `SGP30-002`, `SGP30-005`, `MEAS-001`, `TEST-004`

Decision: `DEC-167`

## Outcome

The source-preference/runtime-input image accumulated nine recovered SGP30
`nack/measurement/read` errors in about 56 minutes while every physical absolute-humidity application
succeeded. This rejected the humidity-command exclusion as the explanation for the residual errors and
localized the next correction to the `measure_iaq` response boundary.

Sensirion specifies a 12 ms maximum processing duration and its official blocking driver waits 12,000 us
after the command write returns. Enenra instead captures a whole-millisecond timestamp before the write.
An exact 12 ms deadline could therefore become due before 12 physical milliseconds elapsed after the
command transfer.

The driver now uses a 16 scheduler-ms deadline. This covers the manufacturer maximum, the complete
two-byte command transaction at the maintained 10 kHz minimum bus speed, and up to one millisecond of
timestamp truncation. The one-second command cadence, four-second freshness, lifecycle thresholds, typed
read-NACK evidence, and no-blind-retry policy are unchanged. No field, task, allocation, or recurring I2C
operation was added.

## Existing-component assessment

- ESP-IDF v6.0.2 supplies I2C and scheduler primitives but no SGP30 command-completion policy.
- The Espressif Component Registry contains third-party `pedrominatel/sgp30` 0.1.0 and
  `chiehmin/sgp30` 1.0.0 but no Espressif-owned SGP30 component. Replacing Enenra's fixed driver,
  lifecycle, input, and diagnostic contracts for one deadline correction was rejected.
- The official Sensirion `embedded-sgp` implementation at reviewed revision
  `19fa58dcb428e7ddf2a8af56268e29d5880310b3` and the May 2020 datasheet were adapted as timing evidence;
  no manufacturer code was copied.

## Verification

- `./tools/check-host.sh normal`: passed, 29 executables.
- `./tools/check.sh quick`: passed.
- `./tools/check.sh full`: passed normal/sanitized host tests, formatting, policy/tool checks,
  Clang-Tidy, reproducible Web assets, protected target, and default/no-sensors/OLED profiles.
- Images: ordinary 1,345,728 B; protected-storage 1,354,112 B; no-sensors 1,265,824 B. The ordinary image
  size was unchanged from the preceding source-preference build.
- `./tools/idf.sh build`: passed; ordinary image 1,345,728 B.
- `./tools/idf.sh -p <serial-port> flash`: passed.
- Target build: `Aug 31 2026 11:26:25`.
- Initial LAN diagnostics reached `ready`; SGP30 was operational, absolute humidity was physically
  applied, and all five boot-lifetime acquisition-error counters were zero. SCD30 was still in its normal
  startup interval at the captured checkpoint.

## Remaining evidence

The timing argument and deterministic boundary are verified, but the guarded build recorded one recovered
`nack/measurement/read` at uptime 207.437 seconds during its first external-power run. The closest retained
physical humidity applications were separated from that event by ordinary minute-scale intervals, so the
new evidence does not support the humidity-command window. The guard fixes a real contract violation but
does not eliminate the observed NACK class. Complete the independent 24-hour observation before selecting
a breadboard/electrical, endpoint-speed, isolated-device, or device-replacement A/B; do not add a blind
response retry.
