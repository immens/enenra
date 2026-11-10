# WeatherAPI.com free forecast adapter

`WEATHER-WEATHERAPI-01` implements the WeatherAPI.com portion of `WTHR-007–019` and `TEST-007`.
The target-private worker is named `WeatherProvider`. See the [normalized Web contract](../WEB_API.md#external-weather-representation).

## Admission and implementation

- One HTTPS GET to the fixed `api.weatherapi.com` forecast endpoint with two local dates and field
  filters. The shared worker validates the exact host, establishes verified TLS, and writes the
  percent-encoded owner key separately. The URL buffer, result and diagnostics contain no key.
  [Request parameters](https://www.weatherapi.com/docs/request-parameters/),
  [forecast schema](https://www.weatherapi.com/docs/forecast-api/).
- Native UTC epochs keep their original hour and offset, including across local midnight.
  The adapter retains at most six records, with independent condition, temperature, precipitation
  amount, rain probability and snow probability. The current precipitation field is omitted because
  the Realtime API gives no accumulation period. The hourly field describes the accumulation in its
  forecast hour. Unmapped condition codes stay unknown.
  [Realtime schema](https://www.weatherapi.com/docs/realtime-api/),
  [hourly accumulation](https://blog.weatherapi.com/precipitation-accumulation-windows-hourly-vs-daily-discrepancy/),
  [condition codes](https://www.weatherapi.com/docs/weather-icons/).
- Minimum cadence is 15 minutes for current updates. Retention ceilings are one hour for current
  conditions and 24 hours for forecast. The descriptor supplies linked credit and an end-user notice.
  Monthly quota exhaustion extends the monotonic retry floor to the next UTC month. Credential,
  profile and location failures have typed outcomes and carry only numeric error detail.
  [Terms and retention](https://www.weatherapi.com/terms), [quota reset](https://www.weatherapi.com/pricing),
  [error codes](https://www.weatherapi.com/docs/error-codes/).
- Reuse pinned ESP-IDF 6.0.3 ESP-TLS and the existing worker and bounded HTTP parser. The standard
  ESP HTTP client and Registry `idfxx_http_client` 2.0.0 do not fit the progression deadline and
  key-free URL boundary. Keep the fixed lexical reader. Registry `espressif/json_parser` 2.0.0
  would require a separate token workspace across the complete response.
- One PSRAM response buffer grows from 4 KiB to 16 KiB. Open-Meteo continues to accept at most
  4 KiB. The worker still has one request and one result and keeps its existing task stack size.
  There is no configuration schema change.

## Verification

Host fixtures cover two local dates, fractional offsets, gaps, valid zeros, absent fields, exact
HTTPS origin, query encoding, malformed and oversized payloads, typed errors and the UTC leap-month
quota boundary. The JSON projection exercises capability admission, notice and distinct probabilities.
Synthetic Chromium runs at 1280 and 390 px show the linked credit, separate rain/snow values and the
notice. The narrow page has no horizontal overflow. The Open-Meteo fixture retains its original credit.

The ordinary image is 1,834,432 bytes (+6,000) and compressed Web assets are 75,359 bytes (+35).
The linked shared transport block is 16,898 bytes (+12,288 in PSRAM). Linked station static
state remains 92,856 bytes.

`./tools/check.sh full` passed. The no-sensors image was rebuilt at 1,759,696 bytes. The protected
storage stage reused its existing fingerprint-selected evidence.

Continue with `WEATHER-YANDEX-01`. Target deployment and an authenticated provider run remain
separate from fixture verification. The actual response size with a free account is part of that run.

## Full two-date response

`WEATHERAPI-PAYLOAD-01` links this follow-up to `WTHR-007`, `WTHR-013`, `WTHR-019` and `TEST-007`.
The deployed image reported `response_too_large` with HTTP 200 under its 16 KiB limit. A supplied
authenticated response contained 38,155 bytes of compact JSON. All 48 hourly records included
40 keys each, although the request selected six. Hourly objects accounted for 35,593 bytes.
Projecting the supplied response to the selected current, daily and hourly fields leaves
10,463 bytes. The observation establishes the response shape for that request.

The existing field selectors remain in the request. The shared PSRAM buffer reserves another
32 KiB for a 48 KiB WeatherAPI.com body limit. Open-Meteo and Yandex retain their 4 and 8 KiB limits.
There is still one worker, one shared buffer and one 15-second deadline. The HTTP parser reports the
declared body size on overflow, or a lower bound if the size was unknown.

An offline run used the production HTTP framer and WeatherAPI.com decoder on the supplied body
in 256-byte chunks. It decoded current conditions and six native hourly periods. The regression
fixtures use synthetic data and cover the larger two-date payload and both overflow paths.

`./tools/check.sh full` passed. The ordinary image is 1,835,296 bytes, up 64 bytes from the
deployed ordinary image. The linked PSRAM transport block is 49,666 bytes, up 32,768 bytes.

The ordinary app was written to `ota_0` with hash verification and retained settings. The LAN API
reported the expected application hash and WeatherAPI.com HTTP 200 with current conditions and six
records spaced one hour apart. Before flashing, the station had reported `response_too_large`.
At approximately 130 seconds uptime, system health was healthy, inventory matched seven of seven,
and all seven sensors were operational with zero acquisition errors. The weather worker ran on
CPU0 at priority 4 with a 2,340-byte minimum free stack out of 6,144. Internal heap had a
56,196-byte lifetime minimum, marked degraded, while PSRAM headroom was healthy.
