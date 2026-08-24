# Project status

Last updated: 2026-08-24

Stage: phase 7 implementation

Active item: none. Next candidate: `DATA-HISTORY-01`.

## Current outcome

Wi-Fi, local Web, MQTT telemetry, and external weather are in the connected standalone iteration. The
device remains fully useful offline. Local display remains the primary glance-oriented presentation with bounded local
controls/diagnostics, while one local Web application becomes the complete configuration client plus a
read-only main-status projection. It is served unchanged through LAN or captive access so the product
remains fully configurable with no external network. Ordinary/expert Web modes are progressive disclosure,
not separate authorization roles. The connected requirements baseline is complete. Network policy,
one-profile transactional configuration, a fixed coordinator, and a private ESP-IDF station/AP/IP adapter
are implemented and host/compile tested. Invalid settings never start radio work, explicit association/
authentication/IP rejection ends immediately, and only an inconclusive trial may consume 30 seconds.
The 120-second interval begins only after a usable station IP and successful configuration commit. The
network-owned local bootstrap snapshot and temporary SSD1306 projector can render the exact volatile
captive identity/passphrase and bounded transition/failure guidance when runtime composition supplies a
snapshot, without exposing them through `StationModel`, diagnostics, logs, or configuration reads. That
projector is scaffolded but has no ordinary-firmware caller. The ordinary image still does not start radio:
protected storage provisioning and runtime composition are not implemented.

The connected security boundary is owner-controlled. Release secrets use
HMAC-based NVS encryption only against passive external-flash dumps; general Flash Encryption, hardware
Secure Boot, TLS, and permanent debug/download restrictions are excluded. Captive access identifies as
`Enenra-XXXXXX` and uses one volatile random eight-digit WPA2 passphrase shown locally as physical PoP.
Web uses locally built Preact and a private API with per-transaction owner-password confirmation, no
session, and a warning while the password is unset. `DEC-118` fixes the target-measured PBKDF2 verifier,
volatile throttle, and local recovery. AP capacity is two clients; shared HTTP capacity is six connections
and one mutation. No eFuse has been changed.

`SEC-PROTECTED-NVS-01` now has one project-partition owner and compile-verified plaintext/protected paths.
The protected path only consumes a pre-provisioned read-protected `HMAC_UP` key and fails closed before
namespace access; it cannot generate or write an eFuse. Production block selection, provisioning,
project-data re-enrollment, and readout evidence remain open under `Q-SEC-003`.

A fixed-capacity volatile trend-history contract is now in the connected scope: 288 five-minute buckets
cover the latest 24 hours for seven canonical environmental metrics, consume a planned maximum of 36 KiB
of internal RAM, and are discarded on reboot. It consumes only complete `StationModel` generations and is
independent of Web and display projection; no measurement or trend sample is written to NVS.

`SYSTEM-CONTROL-01` is complete: bounded rescan proposals remain non-authoritative until explicit A/B
acceptance, and confirmed factory reset erases only `enenra_data`. Invocation remains a future local UI task.

`NET-CONFIG-01` is complete: configuration schema 2 owns variable values in a build-derived fixed arena.
The optional network component contributes one validated SSID/passphrase/hidden/IP-time profile as exactly
four settings/880 bytes; the passphrase is write-only through client reads. Optional RGB still contributes
only its calibrated `off|dim|normal|bright` byte when enabled.

The established station path remains otherwise unchanged: fixed-capacity orchestration publishes
complete `StationModel` generations with canonical metrics, derived/input feedback, evaluator attention,
and independent accepted-device health. Final display/input remains deferred under the existing hardware/UI
questions. RGB current-state output remains owner-accepted and reopens only for a correlated defect.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3 target, project C++20 without exceptions or RTTI.
- Reference controller: ESP32-S3-WROOM-1-N16R8 on the AI-S3/DevKitC-1-compatible carrier.
- Physically observed sensors: SCD41, SCD30, BME280, SGP30, and SPS30 on I2C0 GPIO5/GPIO6.
- Supported software families/products: SCD40/SCD41/SCD42/SCD43, SCD30, BME280/BMP280, SGP30, SPS30.
- Local-system I2C1 is active on GPIO15/GPIO7 at 400 kHz for the temporary OLED; RTC remains pending.
- Maintained storage layout: separate system/project NVS, OTA metadata, coredump reserve, and two 4 MiB
  application slots.
- Fresh default image: 297,232 bytes with 93% of each 4 MiB slot free; fresh no-sensors/RGB-off image:
  134,368 bytes. The all-optional protected/network+RGB/bootstrap profile is 326,864 bytes with 92% free.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on `Q-HW-005`/`Q-HW-008`; endpoint profiles are not the final populated-bus
  electrical/timing/recovery contract.
- RTC implementation remains blocked on physical `Q-HW-014` acceptance of the delivered module.
- Final display/input hardware and runtime remain unselected; the SSD1306 adapter is temporary.
- The remaining Web, MQTT, weather, time/display, and evaluator settings remain open under
  `Q-CFG-002`/`Q-CFG-005`; indicator brightness and one station-network profile are implemented.
- Release still requires final actual-assembly evidence, resource reserves, and a 72-hour run.

## Current validation

- `./tools/check.sh quick` passes all 19 host executables, all five optional-driver integration checks,
  formatting, embedded/context policy, shell syntax, and patch whitespace.
- `./tools/check.sh full` passes normal/sanitized host tests, Clang-Tidy, fresh default/no-sensors target
  builds, capacity derivation, and the resource report. Network-enabled target builds also pass: disabling
  RGB removes its graph and derives exactly four settings/880 bytes. Variable credentials/profile codec,
  validation, persistence reload, redaction, and rollback are covered without storing real credentials.
- The all-optional GCC/Clang profile compiles and links the manual HMAC-provider path. The ordinary
  `project_nvs_partition` object references only plaintext NVS init/deinit/erase, while the protected object
  references eFuse preflight, HMAC derivation, and secure partition init. Source policy rejects implicit
  HMAC-key generation and eFuse-write calls. No protected image was flashed and no eFuse was changed.
- Network-runtime host cases cover first captive/station startup, candidate rejection/timeout/commit and
  restoration, handover closure, reconnect deadlines, platform-command failure, and fixed bounds. The
  all-optional Clang and GCC profiles compile the ESP-IDF adapter and its Wi-Fi/IP dependency graph;
  disabled profile maps reject Wi-Fi/netif runtime symbols.
- SPS30 protocol/driver tests cover exact accuracy thresholds, unchanged value propagation, warning
  suppression and recurrence, absence of recovery for accepted degraded output, and retained recovery for
  hard failures. Aggregator/evaluator tests cover common-domain rejection and degraded numeric propagation.
- Native-USB hardware verification passed with the flashed 326,080-byte ordinary image. On clean project storage,
  configuration defaults persist as generation 1 before RGB initialization; after reset, the same record
  loads as stored and applies `brightness_level=3`. The Enenra inventory namespace is now `enenra_inv`
  because the earlier renamed spelling exceeded ESP-IDF's 15-character NVS namespace limit; compile-time
  checks protect both configuration and inventory namespace/key lengths. Inventory generation 1 then
  reconciles 5/5 exact matches, the OLED initializes at 400 kHz, and all five sensor paths start without a
  storage, watchdog, or reboot fault.
- Bootstrap host tests cover exact credentials, available/trial/usable-IP/handover/failure projection,
  immediate secret withdrawal, and restoration of the retained station summary. Fresh default/no-sensors
  graphs exclude the projector and Wi-Fi closure; the all-optional GCC/Clang graph includes both.
- An out-of-repository PSA benchmark measured 3,200 PBKDF2 iterations at approximately 402 ms on the
  160 MHz target; 10,000–100,000 took 1.26–12.60 seconds and repeated long calls reached the watchdog
  boundary. The ordinary image was restored and passed 5/5 startup; no NVS/eFuse provisioning occurred.

## Exact next action

Create and implement the bounded `DATA-HISTORY-01` packet from `DATA-007` through `DATA-015`/`DEC-117`.
Production HMAC key-block selection and provisioning/readout remain blocked on explicit `Q-SEC-003`
acceptance and are not an automatic next action.
