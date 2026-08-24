# Project status

Last updated: 2026-08-24

Stage: phase 7 implementation

Active item: none; select the next bounded phase-7 slice before implementation.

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
immediate explicit-failure handling. Captive access uses `Enenra-XXXXXX` and one volatile random eight-digit
WPA2 passphrase shown only through local bootstrap presentation. Ordinary firmware still does not start the
radio or accept real credentials pending protected-storage provisioning.

The optional trend service retains 288 five-minute buckets for seven canonical metrics: 24 hours of
mean/minimum/maximum/count, worst quality/reason, source changes, and explicit gaps in 32,256 bytes of
columnar static storage. It never persists measurements or history.

The optional read-only Web vertical slice exposes the latest station projection, revision-bound streamed
history, and the complete enabled configuration registry with entity validation and bounded errors. The
configuration route validates and copies one fixed snapshot, owner-decodes the network IP/SNTP profile,
and returns only configured/unconfigured state for secrets. The ESP-IDF adapter holds no mutex during
socket I/O and is bounded to six handlers, six sockets, a 6,144-byte server stack, and 5-second timeouts.
The locally served Preact client renders data tiles, one uPlot chart, and a read-only Settings view with
ordinary/expert progressive disclosure. Checked-in human-readable sources and exact lock/configuration
files are authoritative; generated gzip/C++ arrays remain ignored and reproducible.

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
- Fresh default image: 297,232 bytes; fresh no-sensors/RGB-off image: 134,368 bytes.
- Complete all-optional protected/network/RGB/bootstrap/history/Web image: 478,448 bytes with 89% of either
  application slot free. Embedded Web assets are 32,724 bytes; fixed project-owned Web-adapter state is
  10,000 bytes. Runtime SDK-owned HTTP heap and browser concurrency still require target evidence.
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

- `./tools/check.sh quick` passes all 21 host executables, five optional-driver integration checks,
  formatting, embedded/context policy, shell syntax, and patch whitespace.
- `./tools/check.sh full` passes normal/sanitized host tests, Clang-Tidy, reproducible double-built Web
  assets, fresh default/no-sensors target builds, source-graph exclusion, capacity derivation, and the
  all-optional profile. The current Web output is byte-identical across two independent build roots.
- Network runtime tests cover first captive/station startup, candidate rejection/timeout/commit,
  restoration, handover closure, reconnect deadlines, platform failure, and fixed bounds. Trend tests
  cover aggregation, degraded samples, gaps, duplicate suppression, source changes, rollover,
  discontinuity reset, range reads, and mutation rejection. Web tests cover startup/current station
  output, full/gap/expired chunked history, complete five-setting projection, structured IP/SNTP output,
  secret redaction, malformed snapshots, entity tags, chunk bounds, and sink failure.
- The last flashed ordinary native-USB image remains the pre-Web 326,080-byte build. It restored stored
  configuration, reconciled 5/5 inventory matches, initialized the OLED, and started all five sensor paths.
  The protected/Web all-optional image was not flashed.

## Exact next action

Select the next unblocked phase-7 packet against the SRS and open questions. Configuration mutation,
owner-password persistence, remaining setting families/evaluator overrides, and production HMAC-key
provisioning remain separate and shall not be inferred from the completed read-only slice.
