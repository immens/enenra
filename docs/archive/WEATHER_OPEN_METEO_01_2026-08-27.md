# WEATHER-OPEN-METEO-01

Archived 2026-08-27.

Requirements: WTHR-001 through WTHR-012; TIME-001, TIME-002; CFG-001 through CFG-009; WEB-001 through WEB-010;
ARCH-021, ARCH-023, ARCH-025 through ARCH-027; SEC-001 through SEC-009.

## Objective and scope

Deliver one default-disabled Open-Meteo path from validated persisted settings through shared network/time
prerequisites, bounded Forecast acquisition/cache, public diagnostics/presentation snapshot, and the bundled Web UI.

The change includes five atomic live settings, a presentation-neutral fixed 24-hour cache with typed retry/freshness/
expiry behavior, a target-private HTTPS provider codec, a bounded read-only Web projection, browser-side location search,
manual location editing, attribution, host tests, target composition, and resource evidence.

Evaluator input, browser geolocation, paid profiles/API keys, persisted weather data, MQTT, final-display UI, manual time
setting, public-release terms, and live target commissioning remain outside this task.

## Existing-component assessment

- Pinned ESP-IDF v6.0.2 `esp_http_client`, `esp-tls`/Mbed TLS, and the x509 certificate bundle provide the target transport.
- The project-private allocation-free complementary `json::Reader`/`json::Writer` primitives were extracted and reused;
  provider and Web codecs retain explicit schema ownership.
- Registry `espressif/json_parser` 1.0.3, `json_generator` 1.2.0, and dynamic `cJSON` were rejected because they would add a
  second JSON contract or incompatible whole-document/dynamic ownership without improving this bounded schema path.
- No official Espressif Open-Meteo component was found; project code owns only provider mapping and policy above ESP-IDF.

## Outcome and evidence

- Configuration schema 4 adds enabled, latitude, longitude, display label, and refresh interval with an additive schema 3
  migration. Weather remains disabled by default.
- Provider and cache bulk state add 11,152 bytes of caller-owned external BSS. Hot control state remains internal, with no
  project-owned dynamic allocation or recurring RTOS object.
- `./tools/check.sh full` passed 25 normal/sanitized host executables, policy checks, Clang-Tidy over 80 production files,
  protected-storage, reproducible-Web, and driver/OLED target-profile gates.
- Images were 1,266,720 bytes default, 1,275,408 bytes protected-storage, and 1,193,952 bytes no-sensors. The ordinary
  image grew by 180,272 bytes from the preceding baseline.
- Live HTTPS/provider commissioning moved to `WEATHER-TARGET-VERIFY-01`; this task changed neither host network state nor
  connected-device flash.
