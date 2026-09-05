# Project status

Last updated: 2026-09-05

Stage: phase 7 implementation

Active: `CONNECTED-RUNTIME-ACCEPTANCE-01` for the complete owner-approved audit correction batch.
All selected corrections are implemented and the final full-gate image is flashed. Combined MQTT fault/load
acceptance remains open. NVS is preserved; no erase, eFuse change, calibration or host-network change occurred.

## Current result

- Official ESP-IDF 6.0.3 pins/tooling/lock and installed security fixes are reviewed under `DEC-181`.
  The SDK-only clean gate passed; it is not the final image. See [SDK evidence](docs/audits/SDK_PATCH_2026-09-05.md).
- `DEC-182`, SRS 0.109: MQTT SDK calls move to a static CPU0 owner; asynchronous completion, generation
  invalidation, latest-only payload and bounded offline PUBACK/fallback keep SDK locks outside the station.
  Added worker stack/placement diagnostics. Extra transport payload is fixed 12 KiB PSRAM, stack 6 KiB internal.
- Weather retains its worker but uses native ESP-TLS bounded steps plus the SDK HTTP parser, with a complete
  15-second deadline, immediate overflow stop, cancellation and pre-success checks. DNS may delay only the worker.
- HTTP session hooks bound header/body/response transport to five seconds and close unread rejected bodies.
  API authority is bound to the receiving IPv4/device name; captive navigation redirects to its actual address.
- Web reads now time out through JSON consumption and recover using existing pacing. Same-UTC synchronization
  at a new monotonic time reanchors correctly; exact repeated observations remain idempotent.
- Scope and requirement/test mapping: [correction evidence](docs/audits/AUDIT_CORRECTIONS_2026-09-05.md).

## Validation

- Focused normal host gate passes: 35 CTest executables, including exact-SDK Weather framing and the actual
  HTTP transport-budget adapter with native socket/clock tests. MQTT asynchronous and same-UTC regressions pass.
- Web checks pass: API header/body timeout/recovery/304/cancellation, TypeScript and byte-identical double build;
  embedded assets 73,112 bytes. Embedded policy/integration checks pass.
- Final `./tools/check.sh full` passes, including clean builds, sanitizers, 101-file Clang-Tidy, reproducible Web
  assets and exclusion evidence. Images: ordinary 1,398,272 bytes; protected 1,407,040; no sensors 1,296,464.
- Target reports SDK 6.0.3 and final ELF digest.
  Ordinary delta from the pre-batch reference is +2,384 bytes. Desktop/phone, ordinary/expert Settings and
  interrupted-read/reload behavior were checked in a real browser; no settings were submitted.
- Previous target evidence remains the [25-hour baseline](docs/archive/CURRENT_HARDWARE_SOAK_25H_2026-09-04.md).
- Live acceptance found and fixed IPv4-mapped dual-stack authority handling; native socket regression passes.
  LAN, HTTPS Weather, seven operational sensors and bounded progressing-header/unread-body handling are verified.
  Native dynamic TLS record buffers corrected a measured heap shortfall while keeping internal secret placement,
  record limits and certificate validation. Final boot minimum is 75,516/263,883 bytes (28.6% reserve); another
  tested boot retained only 25.3%. This is not proof of enabled-MQTT concurrency or long-run stability.

## Exact next action

MQTT is disabled; await owner confirmation for temporary enable/restore testing. Then exercise broker delay,
retained offline/PUBACK/Will, reconnect and combined heap/timing reserve before closing this gate. Keep remaining
isolated TLS/captive/long-run cases explicit in the correction evidence; do not treat unit tests as end-to-end proof.

RTC/final display/final-bus/final-assembly gates remain hardware-blocked. Imported evidence publication hygiene
and release provisioning are separate outstanding gates, not implied by development flashing.
