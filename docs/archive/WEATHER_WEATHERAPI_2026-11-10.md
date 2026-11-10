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
