# WEB-NETWORK-DIAGNOSTICS-01

Archived 2026-08-28.

Requirements: NET-004; UI-037; DIAG-001; DIAG-003; DIAG-007; DIAG-008; WEB-009; NFR-015.

## Delivered outcome

- The existing network runtime now exposes one allocation-free, presentation-neutral diagnostics snapshot with
  station/captive state, accepted public SSID, usable IPv4 address, DHCP/static assignment, public device names,
  typed failure/reconnect evidence, candidate/captive state, client count, and dropped platform-event count.
- The target adapter obtains IPv4 from the typed `IP_EVENT_STA_GOT_IP` event. HTTP serialization never polls or
  mutates the radio and creates no second network owner, task, queue, or cache.
- `GET /api/diagnostics/network` streams stable symbolic JSON with no entity cache. Station/candidate/captive
  passphrases, owner secret/verifier, BSSID, and platform-native structures cannot enter its source contract.
- The bundled Diagnostics page reads the endpoint in its existing sequential explicit-refresh pass and renders a
  dedicated Network card. Network configuration and trial outcomes remain owned by their existing transaction API.
- The target Web adapter now owns 27 fixed routes. No dependency was added.

## Existing-component assessment

- The implementation reuses pinned ESP-IDF v6.0.2 `esp_wifi`/`esp_netif` event facilities already behind
  `EspWifiPlatform`. Direct `esp_wifi_sta_get_ap_info()` and `esp_netif_get_ip_info()` reads were inspected but
  rejected as duplicate polling for this event-derived snapshot.
- Official Registry `espressif/esp_diagnostics` 1.3.x was rejected because its ESP Insights/RainMaker data-store
  dependency closure and remote-diagnostics ownership do not fit Enenra's bounded local projection.

## Resource impact

- Fixed runtime/Web copies add only bounded value storage and one short copy at the existing network-service
  cadence; there is no dynamic allocation, recurring RTOS object, radio scan, or response-sized buffer.
- The reproducible embedded Web bundle is 54,060 B, 436 B above the preceding bundle.
- The ordinary target image is 1,312,176 B, 2,944 B above the preceding 1,309,232 B image.

## Validation

- Host tests cover connected/reconnect/captive-only projection, accepted identity and IPv4 clearing, typed failure,
  deadline fields, sink failure, bounded chunking, and absence of representative secret text.
- `./tools/check.sh quick --metrics` passed all seven stages.
- `./tools/check.sh full --metrics` passed all 13 stages, including sanitized tests, parallel Clang-Tidy,
  protected-storage target, reproducible Web assets, and driver/OLED profile evidence.
- The ordinary image flashed to the attached target. Bounded UART observation showed normal boot and acquisition
  without panic or reset loop; only previously known physical-sensor warnings appeared.
- Live target JSON and browser inspection confirmed connected-state network identity/address, captive/reconnect
  evidence, explicit Refresh, and normal grid placement without changing device configuration.
