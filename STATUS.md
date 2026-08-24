# Project status

Last updated: 2026-08-24

Stage: phase 7 implementation

Active item: none. `SYSTEM-DIAGNOSTICS-DETAIL-01` is complete.

## Current outcome

Enenra is a standalone connected indoor-environment station that remains useful offline. The production
flow publishes complete `StationModel` generations containing canonical metrics, derived/input feedback,
environmental assessment/action, and independent accepted-device health. Maintained sensor support covers
SCD40/SCD41/SCD42/SCD43, SCD30, BME280/BMP280, SGP30, and SPS30. The reference hardware has physically
observed SCD41, SCD30, BME280, SGP30, and SPS30 on sensor I2C0 GPIO5/GPIO6; local-system I2C1 GPIO15/GPIO7
runs the temporary SSD1306 output at 400 kHz. RTC and final display/input remain pending hardware work.

The fixed-capacity configuration registry and project NVS owner implement transactional persisted values,
secret-redacted reads, one station-network profile, and optional RGB brightness. Inventory enrollment,
reconciliation, bounded rescan proposals, and confirmed project-storage factory reset are implemented.
The optional network coordinator and ESP-IDF adapter implement station/captive modes, bounded retry and
immediate explicit-failure handling. The private adapter now also publishes captive URI option 114, uses
pinned official mDNS 1.11.3 for `enenra-XXXXXX.local`, and runs ESP-IDF SNTP against the configured fixed
server list or `pool.ntp.org`; DHCP option 42 is deliberately outside the selection policy. Captive access
uses `Enenra-XXXXXX` and one volatile random eight-digit WPA2 passphrase shown only through local bootstrap
presentation. Ordinary firmware still does not start the radio; this is a remaining composition gap, not
an HMAC policy gate. The accepted development profile may persist credentials in explicitly reported
plaintext project NVS, while maintained release artifacts remain subject to `SEC-003`/`Q-SEC-003`.

Configuration and inventory persistence now share one allocation-free CRC-32/ISO-HDLC implementation.
The refactor preserves the existing serialized bytes and is checked against the standard `123456789`
vector (`0xCBF43926`).

The optional trend service retains 288 five-minute buckets for seven canonical metrics: 24 hours of
mean/minimum/maximum/count, worst quality/reason, source changes, and explicit gaps in 32,256 bytes of
columnar static storage. It never persists measurements or history.

The optional read-only Web vertical slice exposes the latest station projection, revision-bound streamed
history, the enabled configuration registry, independent startup/storage health, and platform diagnostics
with entity validation and bounded errors. `/api/diagnostics/system` reports project storage,
configuration, inventory reconciliation, and station availability without persisted values or
sensor-private state. Non-cacheable `/api/diagnostics/platform` captures build/platform/reset identity,
uptime, enabled features, request-time heap/PSRAM/Web-task stack evidence, and the latest completed
30-second station-loop timing/stack window. The former serial-only system sampler and its special DEBUG
profile are removed. A safe-default, corrupt, incompatible, unavailable, or mismatch condition is shown as
a prominent system alert on Status without hiding current environmental data or entering `StationModel`.
The ESP-IDF adapter holds no mutex during socket I/O and is bounded to eight handlers, six sockets, a
6,144-byte server stack, and 5-second timeouts. The locally served Preact client renders data tiles, one
uPlot chart, system alerts, read-only Settings, and a dedicated read-only Diagnostics view. Generated
gzip/C++ assets remain ignored and reproducible. The completed temporary SSD1306 projection is unchanged.

The engineering workflow now requires a bounded existing-component assessment before reusable
infrastructure or protocol implementation. Human, agent, and delegated-task instructions share one
search order, fitness review, and recorded use/adapt/reject outcome without treating reuse as a goal.

Release secrets use HMAC-based NVS encryption only against passive external-flash dumps. General Flash
Encryption, hardware Secure Boot, TLS, and permanent owner/debug restrictions are deliberately excluded.
The protected path consumes only a pre-provisioned read-protected `HMAC_UP` key and cannot generate or burn
an eFuse. Concrete key-block selection, provisioning, project-data re-enrollment, and readout evidence
remain open under `Q-SEC-003`; no eFuse has been changed.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, project C++20 without exceptions or RTTI.
- Storage: separate system/project NVS, OTA metadata, coredump reserve, and two 4 MiB application slots.
- Fresh default image: 311,344 bytes; fresh no-sensors/RGB-off image: 148,240 bytes.
- Complete all-optional protected/network/RGB/bootstrap/history/Web image: 490,000 bytes with 88% of either
  application slot free. Embedded Web assets are 35,661 bytes. Runtime SDK-owned HTTP heap and browser
  concurrency still require target evidence.
- Web runtime dependencies incorporated into firmware are exact Preact 10.29.8 and uPlot 1.6.32. Exact
  TypeScript 7.0.2, Vite 8.2.2, and `@preact/preset-vite` 2.10.6 pins are build-only.

## Current blockers and limits

- `REQ-I2C-01` is blocked on `Q-HW-005`/`Q-HW-008`; a breadboard pull-up combination is not the final
  populated-bus electrical/timing/recovery contract.
- RTC implementation is blocked on physical `Q-HW-014` acceptance of the delivered module.
- Final display/input hardware remains unselected; the SSD1306 adapter is temporary.
- Remaining settings and evaluator overrides require `Q-CFG-002`/`Q-CFG-005`; release provisioning requires
  `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Current validation

- `./tools/check.sh quick` passes all 22 host executables, five optional-driver integration checks,
  formatting, embedded/context policy, shell syntax, and patch whitespace.
- `./tools/check.sh full` passes normal/sanitized host tests, Clang-Tidy, reproducible double-built Web
  assets, fresh default/no-sensors target builds, source-graph exclusion, capacity derivation, and the
  all-optional profile. The current Web output is byte-identical across two independent build roots.
- Standard-service target checks prove pinned mDNS and ESP-IDF SNTP/option-114 APIs are present only in the
  enabled adapter graph; host tests prove explicit/default SNTP selection without a DHCP-derived tier.
- Network runtime tests cover first captive/station startup, candidate rejection/timeout/commit,
  restoration, handover closure, reconnect deadlines, platform failure, and fixed bounds. Trend tests
  cover aggregation, degraded samples, gaps, duplicate suppression, source changes, rollover,
  discontinuity reset, range reads, and mutation rejection. Web tests cover startup/current station
  output, full/gap/expired chunked history, complete five-setting projection, structured IP/SNTP output,
  secret redaction, symbolic system-health priority, safe-default/incompatible configuration, malformed
  snapshots, entity tags, chunk bounds, sink failure, platform-diagnostic bounds, and secret-free
  serialization. The generated client was visually checked in a wide viewport and at 390 px without
  horizontal overflow; manual diagnostics refresh works without console errors.
- The last flashed ordinary native-USB image remains the pre-Web 326,080-byte build. It restored stored
  configuration, reconciled 5/5 inventory matches, initialized the OLED, and started all five sensor paths.
  The protected/Web all-optional image was not flashed.

## Exact next action

Execute `NET-WEB-BRINGUP-01`: compose the existing network coordinator, ESP-IDF adapter, captive bootstrap,
history, and read-only Web service in the ordinary plaintext development build; flash it and verify captive
access on the reference target. This work is independent from release HMAC provisioning and must retain an
explicit no-at-rest-protection diagnostic. RTC propagation remains gated by physical module acceptance.
