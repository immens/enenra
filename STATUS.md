# Project status

Last updated: 2026-09-07

Stage: phase 7 implementation

Active: no implementation task; `BME280-NOT-READY-01` is next for bounded investigation.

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
  assets and exclusion evidence. Images: ordinary 1,363,184 bytes; protected 1,371,968; no sensors 1,263,856.
- Target reports SDK 6.0.3 and the ELF digest.
  Exactly 21,000 bytes of non-secret cold Web snapshots moved to PSRAM; the 14,060-byte plaintext request buffer
  remains internal but moved from `.data` to `.bss`, reducing flash without changing runtime placement.
- The [48-hour connected soak](docs/archive/CURRENT_HARDWARE_SOAK_48H_2026-09-07.md) completed 2,881/2,881
  samples without restart, collection failure or device loss. Station maxima improved to 70.616 ms pass time
  and 91 ms steady-state lateness. Current free space stayed flat; boot low-water reached 42,728/263,883 bytes
  (16.2% reserve), below `NFR-009`.
- SCD41, SGP30, SGP41, SHT4x and SPS30 retained zero acquisition errors. SCD30 had one isolated CRC mismatch.
  BME280 returned 362 raw-unavailable sentinels, triggered eight short successful recoveries, then ran 22.8
  hours without another failure; this is a bounded driver/device investigation, not established bus failure.
- Live acceptance found and fixed IPv4-mapped dual-stack authority handling; native socket regression passes.
  LAN, HTTPS Weather, seven operational sensors and bounded progressing-header/unread-body handling are verified.
  The flashed split reports 96,456/284,891 bytes (33.9%) minimum internal heap after active Weather, connected MQTT
  publication and six parallel Web requests; all recurring task reserves remain healthy. This closes the heap
  correction but not deliberate broker-fault behavior or longer final-assembly stability.
- Owner-controlled broker loss entered MQTT `fault` with native detail `0x8004`; Station, Weather, Web, seven sensors,
  heap low-water and all stack minima remained unaffected. Restoration created connection 2 and a fresh publication,
  and the broker independently logged the new client. The SDK emitted `ERROR` without `DISCONNECTED`, so the existing
  counter incorrectly stayed zero; the host-tested correction counts one usable-session loss for either event. A
  repeated target cycle now reports exactly two connections, one disconnection and zero publication failures. Its
  88,840/284,891-byte (31.2%) heap minimum and all recurring task stacks remain healthy.

## Exact next action

Define and run `BME280-NOT-READY-01`: inspect the exact Bosch behavior and current cadence, then distinguish conversion
timing from reset/contact/device failure using bounded evidence before changing the driver.

RTC/final display/final-bus/final-assembly gates remain hardware-blocked. Imported evidence publication hygiene
and release provisioning are separate outstanding gates, not implied by development flashing.
