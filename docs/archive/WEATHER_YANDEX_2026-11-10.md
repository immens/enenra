# Yandex Weather Smart Home adapter

`WEATHER-YANDEX-01` implements the Yandex portion of `WTHR-007–019` and `TEST-007`.
The [Web contract](../WEB_API.md#external-weather-representation) describes the normalized output.

## Admission and implementation

- Use the personal Smart Home profile. Its official Home Assistant integration at
  `044dedb3fbda6e54314564894cd7f0deb6f940b7` uses GraphQL POST and a personal key in
  `X-Yandex-Weather-Key`. The worker verifies the fixed HTTPS host before sending credentials.
  The URL and JSON body are key-free. [Pinned integration](https://github.com/yandex/pogoda-home-assistant/blob/044dedb3fbda6e54314564894cd7f0deb6f940b7/custom_components/yandex_pogoda/updater.py).
- A REST request succeeded with the personal API profile. The captured two-day REST body was 17,154 bytes.
  The fixed GraphQL selection returned the needed fields in 3,837 bytes. GraphQL keeps the existing
  16 KiB shared transport allocation and follows the official Smart Home integration. The adapter
  accepts up to 8 KiB and reuses that buffer for the request body before receiving the response.
  [REST endpoint documentation](https://yandex.ru/dev/weather/doc/ru/concepts/forecast-rest).
- The adapter reads current temperature, apparent temperature, wind speed and condition, plus
  native hourly temperature and condition. It uses `serverTime` for the current snapshot
  timestamp. Valid partial GraphQL results remain usable, and missing fields remain explicit.
  [Personal profile and fields](https://yandex.ru/pogoda/b2b/smarthome).
- A monotonic one-hour floor applies to every submitted attempt, including failures and
  cancellations. That bounds one continuously running station to 24 attempts in a rolling day
  and at most 744 in a month. A longer numeric `Retry-After` is honored. The floor is volatile
  and does not coordinate use of the same key on other clients. Current and forecast use one-hour
  volatile retention and linked textual attribution for development. Review full branding and
  operational retention before public distribution under `DEC-195`.
  [Personal API terms and quotas](https://yandex.ru/legal/apib2c_weather_agreement/ru/).
- Reuse ESP-IDF 6.0.3 ESP-TLS, the incremental HTTP parser, one worker, and the bounded lexical JSON
  reader. The SDK HTTP client and Registry `idfxx_http_client` 2.0.0 have blocking progression.
  Registry `espressif/json_parser` 2.0.0 adds a whole-response token workspace.

## Verification

Host fixtures cover the request and credential boundaries, fractional UTC offsets, leap-day
rollover, missing and unknown fields, GraphQL partial/error responses, oversized responses,
and request pacing across cancellation, reconnect, switching and HTTP 429. The captured
authenticated GraphQL response contained 48 hourly rows over two local dates. The production
decoder accepted it on the host, validated all four supported current fields, and returned six
ordered future records. The captures are local evidence.

Chromium rendered the same linked source format for Open-Meteo, WeatherAPI.com and Yandex at
1280 and 390 px. The Yandex profile displayed its distinct credit adjacent to the shared source
line. Unsupported Yandex precipitation probabilities were absent and the narrow pages did not
overflow horizontally.

`./tools/check.sh full` passed. The ordinary image is 1,839,904 bytes (+5,472), compressed Web
assets are 75,415 bytes (+56), and the linked shared PSRAM transport remains 16,898 bytes.
The protected-storage and driver-exclusion stages reused their fingerprint-selected evidence.

Continue with `WEATHER-CONFORMANCE-01`. The authenticated capture verifies the API and codec.
The station's transport and resource behavior still need target evidence.
