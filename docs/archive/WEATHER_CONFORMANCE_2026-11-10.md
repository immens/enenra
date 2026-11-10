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

## Target acceptance

WeatherAPI.com passed on the 48 KiB ordinary image with the retained configuration. The station
published current conditions and six hourly records after an authenticated HTTP 200 response.
[WeatherAPI.com target and resource evidence](WEATHER_WEATHERAPI_2026-11-10.md#full-two-date-response).

After the owner enabled Yandex on the same image, the station published current conditions and
six hourly records after HTTP 200. The next acquisition was scheduled one hour after completion.
The weather worker retained 2,228 of its 6,144 stack bytes at its minimum, with all seven
environmental sensors reporting zero acquisition errors at the sample.

An independent client request for the compact Open-Meteo profile returned HTTP 200 with current
conditions and six hourly points. On the deployed image, the owner switched from WeatherAPI.com
to Open-Meteo. The station reported `provider_failed` with a timeout and no HTTP response.
Current conditions, forecast records, and acquisition metadata from the previous source were
cleared. Web remained reachable and all seven sensors were operational with zero acquisition
errors. The successful Open-Meteo request on the station remains externally blocked.

After the owner selected Yandex, the target first published an empty forecast in `fetching`,
then returned HTTP 200 with current conditions and six records spaced 3,600 seconds apart.
It scheduled the next request exactly 3,600,000 ms after acquisition. The station stayed on the
same boot and reported zero sensor acquisition errors. The weather worker had a 2,228-byte
lifetime minimum free stack out of 6,144. Internal heap had 117,683 bytes free and a 27,520-byte
lifetime minimum. These counters cover the boot, including all three providers in this sequence.

Same-provider outage recovery and deterministic cancellation timing at individual transport phases
remain separate checks.

Use `/api/diagnostics/platform` and `tools/capture-soak-evidence.py capture` or `monitor` to record
weather-worker core/priority and minimum free stack, internal heap, PSRAM and station-loop latency.
Keep raw captures local and omit keys and environment identifiers from published results.
Yandex retention/branding review and release security are separate publication gates.

## Fixed Yandex refresh

`WEATHER-REFRESH-01` applies `WTHR-005`, `WTHR-008`, `WTHR-017`, `WEB-004` and `TEST-007`.
The scheduler uses one hour with a saved three-hour preference, preserves provider retry bounds,
and reuses the preference when switching to a configurable provider. The private provider catalogue
projects the fixed interval from the same descriptor used by the scheduler.

Chromium checks used synthetic data at 1280 px and 390 px, with simulated captive entry on the phone
viewport. Expert settings showed the fixed Yandex interval and kept all choices for the configurable
providers. Switching to Yandex with an edited interval draft omitted the preference from the mutation.
The mobile layout had no horizontal overflow. `./tools/check.sh full` passed. The compressed Web
bundle is 75,471 bytes and the ordinary image is 1,835,472 bytes.

The ordinary image was written to `ota_0` and its hash verified over LAN after reboot. Settings
loaded successfully and all seven inventory entries matched. WeatherAPI.com was active and returned
HTTP 200, current conditions and six hourly records. The live Web form retained four WeatherAPI.com
choices and showed Yandex's fixed hour when selected in the browser draft. The subsequent live
switch to Yandex verified the one-hour deadline on the deployed image.

## Condition catalogue audit

`WEATHER-CONDITIONS-01` applies `WTHR-014`, `WTHR-015`, `WEB-004` and `TEST-007`.
Four live hourly records with `unknown` matched hours with code 1039 in the supplied response.
The WeatherAPI.com JSON and tab-separated exports agree on 60 codes. The adapter previously
covered 48. It now maps all 60, with five additional normalized visibility categories for the
12 newly covered codes. Codes absent from the published catalogue retain the unknown fallback.
[WeatherAPI.com codes](https://www.weatherapi.com/docs/weather-icons/).

The existing Open-Meteo and Yandex mappings cover their documented WMO and GraphQL sets.
[Open-Meteo WMO table](https://open-meteo.com/en/docs#weather_variable_documentation),
[Yandex GraphQL specification](https://yandex.ru/dev/weather/doc/ru/concepts/spectaql).

Host tests exercise all 12 codes in current and hourly records and distinguish missing from
unmapped conditions. Replaying the supplied response through production framing and decoding
covered all 48 hourly records in six-hour windows and returned seven smog records with no
unknown conditions. Chromium rendered the new labels and both fallbacks at 1280 and 390 px.
`./tools/check.sh full` passed. The compressed Web bundle is 75,516 bytes and the ordinary image
is 1,835,760 bytes.

The ordinary app was written to `ota_0` with hash verification. The station reported the expected
application hash, healthy configuration and inventory matching seven of seven. WeatherAPI.com
returned HTTP 200 with `smog` in current conditions and three of six hourly records. Chromium
confirmed `Smog` in the heading and those three cards on the live Web page.

## Provider source layout and Web attribution

`WEATHER-PROVIDER-LAYOUT-01` applies `ARCH-017`, `WTHR-011`, `WTHR-012`, `WTHR-019`, `WEB-004`
and `TEST-007`. The three private protocol implementations and shared decoder helpers now live
under `providers/`. Host and target builds discover sources in that directory. Open-Meteo tests
exercise the same public protocol lookup as the other adapters.

Development Web forms one linked source label from the provider's name and attribution URL.
The separate credit and notice fields were removed from the descriptor and private API.
Chromium verified the three links and forecast views at 1280 and 390 px. `./tools/check.sh full`
passed, including rebuilt driver/OLED profile evidence. The compressed Web bundle is 75,458 bytes
and the ordinary image is 1,835,040 bytes.

The ordinary image was written to `ota_0` with hash verification and the station reported its
expected build hash. The saved provider returned HTTP 200 with current conditions and six hourly
records. The private API returned the provider name and attribution address. Configuration was
healthy, seven inventory entries matched, and sensor acquisition error counts were zero.
Chromium confirmed one WeatherAPI.com source link next to the live forecast.

Review the visible WeatherAPI.com notice and additional Yandex branding obligations before
providing data to end users.
[WeatherAPI.com terms](https://www.weatherapi.com/terms),
[Yandex personal API terms](https://yandex.ru/legal/apib2c_weather_agreement/ru/).
