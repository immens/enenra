# Weather provider conformance

`WEATHER-CONFORMANCE-01` links this evidence to `WTHR-007`–`WTHR-019`, `DIAG-020`, and `TEST-007`.
The [normalized Web contract](../WEB_API.md#external-weather-representation) applies to all three
admitted providers.

## Host evidence

- `weather_http_response_test` feeds nine synthetic responses through the pinned ESP-IDF HTTP
  parser, each production codec, the weather service and the Web JSON writer. Every provider
  exercises current plus forecast, current only and forecast only. It preserves real zero values,
  optional nulls, unknown conditions, source versus acquisition time and a missing middle UTC
  hour. Each profile's effective expiry clears its records and a failed refresh preserves the
  original expiry. Attribution comes from the active profile and fixture keys stay out of JSON.
- Each switch in the Open-Meteo → WeatherAPI.com → Yandex → Open-Meteo sequence checks the key
  submitted to the worker boundary, cache invalidation and rejection of a decoded
  completion from the old generation. The separate service and protocol cases cover failed
  configuration, reconnect, retry/quota floors, malformed and oversized responses, HTTP and
  GraphQL errors, coarse periods and credential destination validation.
- Loss of network or valid wall time updates the weather revision when it changes the published
  lifecycle or deadline. Repeated observations of the same unavailable state leave it stable.
  The HTTP route sends `Cache-Control: no-store`.
- The unchanged Web bundle already passed synthetic three-provider Chromium attribution checks
  at 1280 and 390 px. An authenticated Yandex response was captured separately and decoded on
  the host. [Prior browser and Yandex evidence](WEATHER_YANDEX_2026-11-10.md).

`./tools/check.sh full` passed all 38 normal and sanitized host test targets, Clang-Tidy,
reproducible Web assets and the target build gates. The ordinary image is 1,840,000 bytes
(+96 bytes from the Yandex build). The context audit and patch whitespace check passed.

## Target resource and cancellation review

- One static CPU0 priority-4 worker has a 6,144-byte stack in internal RAM and one slot each
  for commands and results. Its worker owns DNS/TLS/HTTP work under a 15-second deadline.
  Code review found generation/deadline checks before and after connection, during send/read
  progression, and after successful decode. Publication and receipt filter generation again.
  Host tests inject cancellation at the service boundary.
- The linked ordinary image still places 16,898 bytes of shared transport and 792 bytes of service
  storage in PSRAM. Each acquisition makes one request. The transport has one 16 KiB response buffer with admission limits of
  4 KiB for Open-Meteo, 16 KiB for WeatherAPI.com and 8 KiB for Yandex. The weather service
  holds one normalized cache with a separate result scratch.

## Target acceptance still pending

After owner-authorized deployment, provision the current configuration schema and set each
owner key locally. Capture the build, provider identity, `/api/weather` state and forecast
coverage for all three providers on the station. Observe a switch and an outage/recovery while
local sensors and Web stay available. Record which request phases were actually exercised.
Deterministic DNS/connect/read/parse cancellation timing and live resource high-water marks
remain unverified.

Use `/api/diagnostics/platform` and `tools/capture-soak-evidence.py capture` or `monitor` to record
weather-worker core/priority and minimum free stack, internal heap, PSRAM and station-loop latency.
Keep raw captures local and omit keys and environment identifiers from published results.
Yandex retention/branding review and release security are separate publication gates.
