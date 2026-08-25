# Project status

Last updated: 2026-08-25

Stage: phase 7 implementation

Active item: none. `WEB-CONFIG-WRITE-01` is the next ready bounded task.

## Current outcome

- Complete fixed-capacity `StationModel` generations carry canonical measurements, derived/input feedback,
  Room condition/action, and independent accepted-device health. Maintained drivers cover SCD4x, SCD30,
  BME280/BMP280, SGP30, and SPS30; all five reference devices have been observed on sensor I2C0 GPIO5/GPIO6.
  Local-system I2C1 GPIO15/GPIO7 runs the temporary SSD1306. RTC and final display/input remain pending.
- One mandatory product graph composes station, transactional configuration/inventory, diagnostics, volatile
  24-hour trends, network/captive runtime, bundled Web, RGB, and optional temporary SSD1306. Captive and LAN
  access expose current state, history, secret-redacted settings, and diagnostics through bounded services.
  Ordinary development NVS is explicitly plaintext; maintained release protection remains `SEC-003`/
  `Q-SEC-003`.
- The composed owner-authorization path loads one exact versioned verifier from project NVS, fails closed on
  corruption/incompatibility, performs SDK-backed PBKDF2/constant-time comparison/zeroization, and owns one
  allocation-free volatile global throttle. Three strict bounded HTTP transactions create, replace, or remove
  the verifier with common anti-forgery guards and exact status mapping. Secret-free system health and every
  Web page expose persistent open-authority state; Settings discards submitted password fields after use.
- Tooling performs the official-component assessment before applicable implementation, cleans and validates
  the complete source path through one full gate, uses safe native parallelism, and bounds routine output while
  preserving complete failure logs. Repository-owned host scripts now enforce known macOS/BSD and Linux/GNU
  portability hazards, including trailing-`XXXXXX` temporary templates and platform-neutral hashing. It
  continuously checks structural context health and provides bounded event-driven audit/gate metrics.
  Functional build flags remain only for drivers and temporary SSD1306; HMAC NVS is an independent security
  profile.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, project C++20 without exceptions or RTTI.
- Flash: separate system/project NVS, OTA metadata, coredump reserve, and two 4 MiB app slots.
- Current ordinary connected target build succeeds at 1,021,072 bytes, protected-storage at 1,030,176 bytes,
  and no-sensors at 946,000 bytes. The driver/OLED dependency closure is 75,072 bytes; the ordinary image
  leaves more than 75% of either app slot free.
- All 23 normal and sanitized host executables pass, including owner-verifier/throttle, strict owner-password
  request/transaction vectors, and bounded captive DNS. Clang-Tidy over 60 translation units, formatting,
  context/tooling policy,
  protected-storage, reproducible Web assets,
  graph/exclusion checks, fresh default/no-sensors target builds, and the complete quick/full repository
  gates pass from clean build trees. The latest full gate completed all 13 stages with compact output and
  preserved full failure logs.
- Efficient-tooling policy and context routing pass at 4,296 / 4,600 live words. Always-read routing
  (`AGENTS.md` + `STATUS.md` + `PLAN.md`) is 3,181 words / 25,062 bytes; cold-start `MEMORY.md` remains
  separate. The active audit reports zero exact duplicate-prose candidates and 124 valid local links.
- The previously connected ordinary image is flashed on the reference target. A reset observed through UART
  confirmed SoftAP/DHCP, `network.captive_dns_started` at `192.168.4.1:53`, the registered HTTP redirect
  fallback, valid five-device inventory reconciliation, and normal sensor acquisition without reboot or
  watchdog failure. Owner testing on iOS confirmed delayed automatic captive-page opening, direct
  `http://192.168.4.1/` access, and redirect of an unknown path to the main page.
- The owner-password image is build-verified but was not flashed or exercised on target in its delivery cycle.

## Blockers and limits

- `REQ-I2C-01` remains blocked on final populated-bus electrical/timing/recovery decisions
  `Q-HW-005`/`Q-HW-008`; breadboard wiring is not that contract.
- RTC implementation awaits physical `Q-HW-014` acceptance. Final display/input hardware is unselected.
- Remaining settings/evaluator overrides require `Q-CFG-002`/`Q-CFG-005`; maintained release provisioning
  requires `Q-SEC-003`.
- Release acceptance still requires final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Start `WEB-CONFIG-WRITE-01` with the mandatory official-component assessment, then implement one bounded
stale-revision-safe transaction over only the settings already present in the enabled registry. Do not add
settings blocked by `Q-CFG-002`/`Q-CFG-005` or mix in disruptive network, recovery, or maintenance operations.
