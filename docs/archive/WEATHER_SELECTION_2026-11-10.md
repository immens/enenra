# Weather provider selection and protocol interface

`WEATHER-SELECTION-01` implements `WTHR-001/005/008/010/013/017–019` and
the corresponding portions of `TEST-007`. See the [API contract](../WEB_API.md#external-weather-representation)
and
[remaining adapters and tests](../research/WEATHER_PROVIDER_CONTRACT.md#ordered-implementation-slices-and-traceability).

- Use the pinned ESP-IDF 6.0.3 NVS, ESP-TLS, static queues and existing bounded HTTP response path.
  Keep the connection deadline under the existing worker owner. The complete `esp_http_client`
  progression does not meet that deadline boundary. Registry `esp_secure_cert_mgr` provisions device
  credentials and does not provide transactional owner-entered provider settings.
- Open-Meteo and a keyed host fixture implement `IForecastProtocol`. The shared worker validates the
  exact HTTPS destination before connection and owns one payload buffer. Only Open-Meteo is admitted
  on target. WeatherAPI.com and Yandex have separate, write-only staging fields.
- The station applies weather settings after persistence succeeds. Switching cancels the previous
  acquisition, clears its cache and rejects late results. Per-provider monotonic retry restrictions
  survive provider, location, and key changes and loss of prerequisites.
- Configuration schema 10 adds three descriptors and 513 value bytes. The generic PATCH body limit
  falls from 14,060 to 11,730 bytes because Wi-Fi has separate routes. The worker stack size and
  4 KiB response limit stay fixed. The development schema requires explicit project-configuration
  reinitialization at the next target deployment.

## Verification

Host tests exercise both key fields at the size boundary, redaction, exact-origin rejection, request
cancellation, late-result rejection and preservation of the server retry delay through switching and
reconnection. In Chromium, synthetic responses exercised the Settings form at 1280 and 390 px,
expert cadence disclosure, disabled activation for staged profiles, and a successful write followed
by an empty password field with a configured indicator. Two unrelated fixture endpoints for time
diagnostics and zone lookup intentionally returned unavailable. No live keys were used.

The linked ordinary ESP32-S3 image is 1,828,432 bytes (+4,736) and compressed Web assets are
75,324 bytes (+565). The combined internal Web adapter state and request buffer is 26,930 bytes
(-90), below 28 KiB. Static station state grows by 3,920 bytes, chiefly for larger configuration
arenas. The shared transport block remains 4,610 bytes in PSRAM.

`./tools/check.sh full` passed, including normal and sanitized host tests, Clang-Tidy, deterministic
Web assets, the ordinary target, protected storage (1,837,312 bytes) and no-sensors (1,753,760 bytes).

Continue with `WEATHER-WEATHERAPI-01`. Target flashing and connected-provider acceptance are separate.
