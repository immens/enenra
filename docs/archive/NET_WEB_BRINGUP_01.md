# NET-WEB-BRINGUP-01

Completed: 2026-08-25

Requirements: `NET-001`, `NET-002`, `NET-007` through `NET-012`, `WEB-001`, `WEB-004` through `WEB-006`,
`SEC-002` through `SEC-004`, `DIAG-003`, `TEST-005`.

## Outcome

The ordinary plaintext-development image composes the bounded network coordinator, captive/LAN Web,
generated Preact client, volatile history, diagnostics, and complete reference sensor graph. Captive mode
advertises the AP as DNS, services fixed-buffer wildcard IPv4 DNS from the shared network loop, and sends
unknown HTTP paths to the main page with a non-empty non-cacheable redirect. HTTPS is not intercepted and
direct AP-address access remains the deterministic fallback.

The official-component gate rejected `espressif/esp_wifi_service` 0.5.3 because its multi-profile storage,
scanner/selector, independently owned AP/DNS/HTTP services, unauthenticated `/prov/*` mutations,
save-before-confirm behavior, dynamic ownership, and license boundary conflict with the accepted Enenra
services. The pinned ESP-IDF v6.0.2 captive-portal example and Espressif `esp-claw` `captive_dns` commit
`fb7b248114bb1b12ba0fe8e03d4b59bdbec292c1` were adapted as behavioral references instead.

## Evidence

- `./tools/check.sh quick` and `./tools/check.sh full` passed, including 22 normal/sanitized host tests,
  Clang-Tidy, generated assets, profile graph checks, and fresh default/no-sensors target builds.
- The ordinary image measured 1,000,336 bytes (`0xF4390`) and was flashed to the reference ESP32-S3.
- UART confirmed SoftAP/DHCP, captive DNS at `192.168.4.1:53`, HTTP fallback registration, five-device
  inventory reconciliation, and normal acquisition without reboot or watchdog failure.
- Owner iOS testing confirmed automatic captive-page opening after a short delay, direct IP access, and
  unknown-path redirect to the main page.

Web mutations, maintained HMAC provisioning, RTC, MQTT, weather, `DIAG-010`, multi-client stress, and the
release 72-hour run remained outside this task.
