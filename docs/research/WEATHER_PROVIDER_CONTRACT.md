# Weather-provider contract and implementation map

Reviewed 2026-10-23. See [SRS](../SRS.md) `WTHR-001` through `019` and `TEST-007` for requirements,
`DEC-195` for the decision and [PLAN.md](../../PLAN.md) for open work.

## Scope and current gap

The accepted adapters are Open-Meteo, WeatherAPI.com and Yandex Weather for Smart Home. The other
services illustrate where the common format may need to handle different data.
One provider is selected manually; there is no automatic regional ranking, failover, source blending,
proxy backend, persistent weather archive or third-party redistribution service.

The existing `weather_service/include/enenra/weather/weather.h` already defines `IWeatherProvider`,
`WeatherService` and fixed `WeatherSnapshot` storage. The current implementation still hardcodes Open-Meteo
identity, requires complete parser fields and six hourly records, passes raw weather codes into presentation,
and applies common acquisition-age expiry. `weather_api.cpp` has record-wide visibility rather than field
validity; `WeatherPanel.tsx` interprets source codes and substitutes zero for several missing values.
`EspOpenMeteoProvider` owns the static network worker. These are concrete migration sites, not reasons
to add a second weather framework or a worker per provider.

## Official-source compatibility evidence

Before adding an adapter, recheck account access, sample responses, endpoint availability
and terms. This review did not test authenticated requests or station connectivity. Fields may vary
by region and account.

| Source / initial scope | Difference relevant to the contract | Consequence / requirement |
|---|---|---|
| [Open-Meteo Forecast](https://open-meteo.com/en/docs), maintained no-key profile | Model-current/hourly fields, source-specific weather codes, precipitation periods | Preserve the useful current field set and anchored range while converting codes and recording actual time/period semantics; `WTHR-007`, `015`, `016` |
| [WeatherAPI Forecast](https://www.weatherapi.com/docs/forecast-api/) and [API documentation](https://www.weatherapi.com/docs/) | Separate rain/snow chances, source condition codes, visibility in km, account-key access | Keep rain/snow probabilities separate; convert units and represent missing total probability honestly. Extract six UTC slots across local-date boundaries; `WTHR-014` through `018` |
| [WeatherAPI terms](https://www.weatherapi.com/terms) | Explicit maximum caching of current data for 60 minutes and forecast for 24 hours | Profile-specific retention can be shorter than the product ceilings; expiry clears values rather than just hiding them. Recheck applicability/terms before release; `WTHR-009`, `012` |
| [Yandex Smart Home](https://yandex.ru/pogoda/b2b/smarthome) and [official integration](https://github.com/yandex/pogoda-home-assistant) | Personal-key service advertises temperature, feels-like, wind speed and conditions for today/tomorrow; this is distinct from the commercial weather API | Admit the Smart Home protocol/schema from official material; do not assume humidity, dew point, visibility or precipitation probabilities are available. Partial values remain useful; `WTHR-011`, `014`, `017` |
| [MET Norway data model](https://docs.api.met.no/doc/locationforecast/datamodel.html) | Region-dependent fields and instantaneous versus next-1/6/12-hour quantities | Keep capabilities separate from response availability and retain period bounds; lack of a dedicated current block does not permit labelling future data as current; `WTHR-014`, `016` |
| [Pirate Weather data blocks](https://docs.pirateweather.net/en/latest/API/data-blocks/) | Probability uses 0..1; intensity, liquid-equivalent amount and snow accumulation have different meanings | Normalize probability and units, but do not reinterpret snow depth or instantaneous intensity as hourly water-equivalent amount; `WTHR-015`, `016` |
| [Visual Crossing Timeline](https://www2.visualcrossing.com/resources/documentation/weather-api/timeline-weather-api/) | Liquid-equivalent precipitation, separate probability, precipitation-type arrays, hourly offset metadata | Canonical quantities and UTC remain independent of provider object layout, multiple weather types and local time; `WTHR-015` through `017` |
| [OpenWeather 5-day forecast](https://openweathermap.org/api/forecast5) | Three-hour timestamps/amounts and probability on a 0..1 scale | A sparse/coarse-series fixture must retain actual coverage/periods without repeating each value into three hourly tiles; `WTHR-007`, `016` |
| [QWeather authentication](https://dev.qweather.com/en/docs/configuration/authentication/) | Header/query keys and JWT; examples use account-specific hosts | Keep authentication, validated destination and clock prerequisites behind the adapter. JWT/private-key storage and cryptographic dependencies need a separate admission assessment; `WTHR-017` through `019` |
| [Met Office DataHub](https://datahub.metoffice.gov.uk/support/faqs) | Separate model/product/update choices; exact Global Spot schema was not retrieved in this review | Retain an admission check for issue time, period placement, update cadence and request cost. Do not assert field-complete compatibility from product marketing; `WTHR-008`, `016`, `017` |

## Yandex operational-retention boundary

The [personal API terms](https://yandex.ru/legal/apib2c_weather_agreement) include a general database-caching
restriction, attribution/branding requirements and request limits. The intended use is as follows.
one volatile operational snapshot for their station and local UI, with no caching proxy or onward-distribution
service. This distinction is recorded as the product boundary, not a legal conclusion that the clause applies
only to proxies. Adapter development proceeds. Review the applicability to this concrete use and required
branding before public distribution under `WTHR-012`; do not silently promise permission or remove Yandex
from the requested scope. Each owner supplies their own key; no shared project key is shipped.

## Contract design checks

- Keep fixed typed records/arrays and bounded validity metadata; do not build a generic property bag or
  runtime schema interpreter. Potential fields in a descriptor and actual fields in a response are distinct.
- Treat source time, acquisition time, forecast time and aggregation interval separately. A stable six-hour
  window can have gaps. An old acquisition never slides forward when Web polls it, and old periods do not
  remain labelled future merely because the snapshot has not reached its retention ceiling.
- Missing optional data is not a failed request; malformed framing or absence of every usable temperature
  record is. Unknown condition codes map to `unknown`. Body-level errors, including a successful HTTP status
  with an API error envelope, must become the correct typed result.
- Keep current and forecast availability independent. If a source supplies only forecast/model data, retain
  that provenance and timestamp; do not copy the next forecast hour into an observational current record.
- Preserve the source meaning of apparent temperature and dew point. The initial scope does not add local
  weather derivation formulas to fill gaps. Optional fields remain unavailable when mapping is not defensible.
- Apply the configured cadence, profile minimum, request budget and server restriction together. A bounded
  multi-request acquisition counts every request, shares the total deadline and publishes one atomic result.
  Switching or reconnecting cannot reset a provider restriction into an immediate retry storm.
- Credentials belong to their provider; reject CR/LF and overlength data, redact query-key URLs, and never
  forward credentials through redirects to another destination. Future account-specific hosts need validated
  provider rules, not an unrestricted user URL or a generic token-distribution mechanism.
- Share transport/parser working capacity where compatible. Estimate static snapshot/scratch/stack/credential
  storage and dependency closure before choosing buffers; large day-shaped responses may require bounded
  selective parsing rather than increasing every adapter's resident payload to an unmeasured maximum.
- Do not repurpose API `revision` as a schema version. The private bundled firmware/client contract changes
  atomically; describe actual implementation separately from accepted pending behavior.

## Ordered implementation slices and traceability

All slices require their own active packet before code changes, with scope, exact sources, component decisions,
MCU cost estimate, acceptance and handoff. `quick` is the gate for this documentation task; code slices use
focused tests followed by the applicable full gate. Successful host fixtures do not establish target/network
success, and flashing remains a separate explicit owner action.

| Task / dependency | Requirements | Deliverable and observable acceptance |
|---|---|---|
| `DEPENDENCY-REVIEW-02`, before production changes | `DEC-180` engineering policy | Complete overdue review of authoritative pins and official advisories; record update/retain/defer, uncovered scope and next checkpoint. Do not blanket-upgrade dependencies |
| `WEATHER-CONTRACT-01`, after dependency review | `WTHR-002`, `007`, `009`, `014` through `017`; `TEST-007` | Introduce fixed normalized records, conditions, availability, periods and descriptors using Open-Meteo first. Update JSON/client/display consumers together. Fixtures prove full/partial/unknown/sparse/coarse data, independent current/forecast availability, no zero substitution and true period/probability mapping |
| `WEATHER-SELECTION-01`, after common contract | `WTHR-001`, `005`, `008`, `010`, `013`, `017` through `019`; `TEST-007` | Registry provider/secret settings, static adapter selection, one worker, generation-safe switch and effective policy. Synthetic second adapter tests provider/location/key changes, cancellation, rollback, wrong-destination prevention and policy persistence. Only implemented/validated profiles can be enabled; configuration schema/persistence bounds are assessed explicitly |
| `WEATHER-WEATHERAPI-01`, after selection | `WTHR-007` through `019`; `TEST-007` | Admit exact free-profile endpoint/auth/error/attribution mappings; implement real adapter. Fixtures cover midnight/two-date extraction, separate rain/snow probability, unavailable fields, overlarge responses, invalid key/quota and shorter expiry. Record authenticated/live validation separately when credentials are available |
| `WEATHER-YANDEX-01`, after selection | `WTHR-007` through `019`; `TEST-007` | Admit the actual Smart Home endpoint/schema using official docs/integration and a pinned reference; do not substitute commercial REST fields. Implement owner-key access, limited capabilities, condition mapping, quota-aware scheduling and attribution. Test missing extended fields and partial/error envelopes. Retention wording is a publication review item, not a development blocker |
| `WEATHER-CONFORMANCE-01`, after all three adapters | `WTHR-001` through `019`; `TEST-007` | Run the same normalized-result/UI suite across all adapters and synthetic future-provider cases. Verify switching during DNS/read/parse, one worker/one cache, bounded request count/deadline, effective expiry, secrets and attribution. Full gate plus explicit resource and live/target evidence before declaring the complete feature verified |

Before transport/auth/parser infrastructure changes, inspect the exact pinned ESP-IDF 6.0.3 sources/examples
and official Espressif registry candidates. Record `use`/`adapt`/`reject` with boundedness, allocation,
cancellation, TLS/auth, parsing, license and testability reasons in the active packet. Reuse the existing
worker/codec/secret-registry facilities when they fit. No new infrastructure library is selected by this note.

Minimum fixture scenarios: full response; absent versus zero values; forecast-only/current-only; unknown code;
rain and snow probabilities without total probability; km-to-m and m/s-to-km/h conversion; UTC/local midnight
and DST; non-hourly periods; missing middle slot; provider data older than acquisition; refresh crossing an
hour; failed refresh at effective expiry; quota delay surviving configuration/reconnect; stale generation;
partial multi-request acquisition; malformed/oversized payload; HTTP success with a provider error.
