# Task `MANUAL-TIME-SYNC-01`: browser-owned manual wall-clock synchronization

Status: complete

Requirements: HW-041, HW-043, TIME-001, TIME-002, TIME-004, WEB-002, WEB-008, WEB-009, SEC-006, SEC-008,
DIAG-003

Depends on: `SYSTEM-TIME-FOUNDATION-01`, `WEB-OWNER-AUTH-01`

Blocked by: none

## Delivered outcome

- Added one bounded, non-persistent manual synchronization operation. The browser supplies current UTC Unix seconds;
  the configured IANA time zone remains presentation metadata and does not alter the stored instant.
- The system-time service accepts only years 2000 through 2199, delegates the actual update through a platform
  boundary, preserves an already usable current-boot clock after a later platform failure, and identifies manual time
  as a distinct source.
- The ESP32-S3 adapter uses the pinned ESP-IDF/POSIX `settimeofday()` facility. No new runtime, timer, task,
  allocation, persistence record, or external time dependency was introduced.
- Added a depth-one fixed-capacity mailbox from the authorized Web boundary to the station task and a separate
  secret-free operation observer. Owner credentials remain inside the HTTP authentication boundary and are scrubbed
  after use.
- Added private `POST /api/time/synchronize` and `GET /api/time/synchronization-operation` routes. Settings displays
  current system time in the configured zone, sends the browser's current UTC instant, and reports bounded operation
  progress and terminal success, warning, or failure without a free-form calendar editor.
- SNTP completion now carries a monotonically revised event snapshot which station composition consumes once. An
  unchanged historical SNTP snapshot cannot overwrite a later manual synchronization; a genuinely new SNTP event can.
- The future RTC boundary is explicit: a failed RTC write after an MCU update may surface
  `system_updated_rtc_failed`, but the current-boot wall clock remains usable.

## Existing-component assessment

- Adapted the pinned ESP-IDF v6.0.2 POSIX wall-clock facility behind `IWallClockPlatform`.
- Rejected `espressif/brookesia_service_sntp`, `espressif/esp_schedule`, and `embedblocks/time-service`: each owns a
  broader SNTP, scheduling, or fallback lifecycle that would duplicate Enenra's existing bounded network/time model
  for this single operation.
- Deferred the RTC component choice to physical `Q-HW-014` acceptance.

## Resource impact

- The ordinary image is 1,341,584 bytes, 5,520 bytes above the preceding recorded baseline. The full gate measured
  protected-storage at 1,350,112 bytes and no-sensors at 1,265,776 bytes.
- Generated compressed Web assets are 60,187 bytes, 1,288 bytes above the preceding package.
- Fixed target Web state is 42,536 bytes, 256 bytes above the preceding package and 472 bytes below its maintained
  42 KiB compile-time guard.

## Validation

- Host tests cover the accepted Unix-time boundaries, invalid input, platform failure with usable-time preservation,
  strict request parsing, mailbox correlation, operation serialization, warning projection, and secret exclusion.
- `./tools/check-host.sh normal`, `./tools/check.sh quick`, and `./tools/check.sh full` passed.
- The full gate passed 27 normal/sanitized host executables, formatting/policy/portability checks, Clang-Tidy over the
  production graph, protected-storage target, reproducible Web assets, and driver/OLED target profiles.
- A final ordinary `./tools/idf.sh build` passed and reproduced the 1,341,584-byte image. No firmware was flashed.

## Remaining boundary

RTC read/writeback and physical retention behavior remain blocked on the arriving DS3231-family module and
`Q-HW-014`. Final-display brightness/night settings remain blocked on selected display hardware under `Q-CFG-002`.
