# Project status

Last updated: 2026-08-25

Stage: phase 7 implementation

Active item: none; `NET-WEB-BRINGUP-01` is complete.

## Current outcome

Enenra publishes complete `StationModel` generations containing canonical measurements, derived/input
feedback, room assessment/action, and independent accepted-device health. Maintained sensor support covers
SCD40/SCD41/SCD42/SCD43, SCD30, BME280/BMP280, SGP30, and SPS30. The reference breadboard has observed
SCD41, SCD30, BME280, SGP30, and SPS30 on sensor I2C0 GPIO5/GPIO6. Local-system I2C1 GPIO15/GPIO7 runs the
temporary SSD1306 at 400 kHz. RTC and final display/input await hardware decisions or delivery.

The fixed-capacity configuration registry, project-NVS owner, and inventory service provide transactional
settings, secret-redacted reads, accepted-device reconciliation/rescan, and confirmed project-data reset.
The ordinary development composition deliberately uses plaintext project NVS; the maintained release path
requires pre-provisioned HMAC protection under `SEC-003`/`Q-SEC-003`.

The connected development composition now starts the bounded network coordinator, ESP-IDF Wi-Fi adapter,
24-hour volatile trend service, and read-only Web service. An unconfigured target starts
`Enenra-XXXXXX` with a fresh volatile eight-digit WPA2 passphrase shown on the local bootstrap display.
The adapter owns ESP-IDF system-NVS initialization, bounded station/captive transitions, mDNS
`enenra-XXXXXX.local`, and explicit/default SNTP policy. During captive access it advertises the AP as
DNS, services a fixed-buffer wildcard IPv4 responder from the shared network loop, and stops that responder
with the AP. Unknown HTTP paths receive a non-empty non-cacheable redirect to `/`; HTTPS is not
intercepted, client auto-opening remains best effort, and direct AP-address access remains supported.
Non-conforming DHCP option 114 advertisement has been removed.

The Web slice exposes current station, streamed trend history, configuration, system health, and platform
diagnostics. Its bundled Preact/uPlot client renders Status, read-only ordinary/expert Settings, and
Diagnostics. It is bounded to eight ordinary handlers plus one 404 fallback, six sockets, a 6,144-byte
server stack, and fixed serializer buffers. Configuration/inventory persistence share one allocation-free
CRC-32/ISO-HDLC implementation. The completed RGB and temporary SSD1306 projections are unchanged.

The engineering workflow now makes an official-component check a visible pre-implementation gate for
applicable ESP32 work: inspect the exact pinned ESP-IDF source/examples and official Espressif Component
Registry, then record `use`/`adapt`/`reject` in the active task packet. The current task rejected
`esp_wifi_service` 0.5.3 because adopting it would replace accepted single-profile/storage/runtime/Web
ownership with an unauthenticated provisioning subsystem and require a maintained fork. Pinned official
captive-portal implementations remain reference material for the narrow compatible behavior.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, project C++20 without exceptions or RTTI.
- Flash: separate system/project NVS, OTA metadata, coredump reserve, and two 4 MiB app slots.
- Current ordinary connected target build succeeds at 1,000,336 bytes (`0xF4390`), leaving 76% of either
  app slot free; the captive compatibility slice adds 512 bytes to the previously flashed
  whole image.
- All 22 normal and sanitized host executables pass, including bounded captive-DNS vectors. Clang-Tidy,
  formatting, context policy, graph/exclusion checks, fresh default/no-sensors target builds, and the
  complete quick/full repository gates pass.
- The ordinary 1,000,336-byte image is flashed on the reference target. A reset observed through UART
  confirmed SoftAP/DHCP, `network.captive_dns_started` at `192.168.4.1:53`, the registered HTTP redirect
  fallback, valid five-device inventory reconciliation, and normal sensor acquisition without reboot or
  watchdog failure. Owner testing on iOS confirmed delayed automatic captive-page opening, direct
  `http://192.168.4.1/` access, and redirect of an unknown path to the main page.

## Blockers and limits

- `REQ-I2C-01` remains blocked on final populated-bus electrical/timing/recovery decisions
  `Q-HW-005`/`Q-HW-008`; breadboard wiring is not that contract.
- RTC implementation awaits physical `Q-HW-014` acceptance. Final display/input hardware is unselected.
- Remaining settings/evaluator overrides require `Q-CFG-002`/`Q-CFG-005`; maintained release provisioning
  requires `Q-SEC-003`.
- Release acceptance still requires final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Select the next bounded implementation packet. First determine whether `Q-CFG-002`/`Q-CFG-005` must be
resolved before a Web configuration-mutation slice; do not change the development computer's network state.
