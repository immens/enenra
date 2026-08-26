# Project status

Last updated: 2026-08-26

Stage: phase 7 implementation

Active item: none. `WEB-CONFIG-WRITE-01` is complete; no next slice has been promoted yet.

## Current outcome

- The mandatory fixed-capacity product graph composes maintained SCD4x, SCD30, BME280/BMP280, SGP30,
  and SPS30 drivers; canonical aggregation/evaluation; transactional configuration and accepted inventory;
  volatile 24-hour trends; network/captive runtime; generated Web; RGB; and optional temporary SSD1306.
- Shared captive/LAN Settings now has strict allocation-free credential and IP/time request schemas.
  Credential replacement carries only a complete SSID/passphrase/hidden tuple; profile editing carries
  DHCP/static IPv4, DNS, and explicit/default SNTP without receiving or returning the stored Wi-Fi secret.
  Firmware merges the authoritative other half before one depth-one mailbox lets the station task own
  trial, commit, rollback, and secret-free observation. An unconfigured profile may be stored without a
  meaningless radio trial. A configured candidate may now originate through captive or ordinary LAN
  access; LAN trials neither start an AP nor a captive handover, and failure restores the accepted station.
- The generated Settings client now presents credentials, IP/time, owner authorization, and device
  preferences in one vertical reading order. Ordinary Web can create or replace an owner password but has
  no removal action/route; clearing a verifier remains locally confirmed recovery or project-data reset.
- Network mutations carry a fresh JSON-safe client correlation value through the strict request, bounded
  mailbox, accepted response, and secret-free latest-operation projection. The browser records it before
  POST, so a lost `202` cannot leave an accepted radio trial permanently stuck in `Submitting`; polling
  identifies exactly that operation after LAN recovery. Each observer request has a bounded timeout, and a
  device restart produces an explicit lost-operation result. The receipt stores no credential or authority.
- Ordinary firmware compiles only WARN/ERROR records. Isolated diagnostic builds compile INFO/DEBUG only
  for selected stable project tags (including driver-owned tags discovered at runtime); unselected project
  owners and ESP-IDF remain at WARN. Periodic successful sensor, aggregation, input, evaluation, and station
  records are DEBUG. Common, ordinary, and debug Kconfig layers are independent, and the project default
  fixes fresh clean builds to ESP32-S3.
- Shared LAN/captive Settings now edits every eligible enabled live, non-secret scalar descriptor as one
  atomic draft, initially `indicator.brightness_level`. Strict bounded parsing, common owner authorization,
  expected-revision conflict detection, one-depth handoff, station-owned apply/persist/rollback, and a
  correlated secret-free result distinguish every terminal failure. Separately owned network, secret,
  structured, and restart-required settings cannot enter this route.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA app slots,
  separate system/project NVS, OTA metadata, and coredump reserve.
- `./tools/check.sh full` passes: all 23 normal/sanitized host executables, formatting,
  embedded/context/tooling/shell policies, parallel Clang-Tidy, protected target, reproducible 42,018-byte
  Web assets, and ordinary/no-sensors dependency-graph evidence.
- Clean images: ordinary 1,032,432 B; protected-storage 1,041,104 B; no-sensors 963,600 B. Ordinary compile
  commands have zero diagnostic defines; periodic measurement/aggregator records remain absent.
- Reference-target smoke confirmed ordinary-configuration acceptance, typed correlated success, live
  `bright` to `dim` application, generation `2` to `3`, persistence across reset, and a successful restoring
  transaction to `bright` at generation `4`. The generated Settings draft and button state were checked in
  the bundled browser with no console errors. The ordinary WARN image is flashed; the serial port is free,
  and no host network interface was changed.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Remaining setting families/evaluator overrides require `Q-CFG-002`/`Q-CFG-005`; release HMAC provisioning
  requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Review and promote `DIAGNOSTIC-EVENT-RING-01`: implement the mandatory bounded volatile significant-event
ring from `DIAG-010` and expose it through the existing diagnostics ownership so transient recovery,
inventory, source-selection, and maintenance outcomes remain observable without DEBUG logging.
