# Normalized Open-Meteo contract (2026-11-10)

`WEATHER-CONTRACT-01` covers `WTHR-002`, `WTHR-007`, `WTHR-009`, `WTHR-014` through `WTHR-017`
and the relevant portion of `TEST-007`. The [private API](../WEB_API.md#external-weather-representation)
documents the implemented wire fields.

## Implementation boundary

- Use the existing ESP-IDF 6.0.3 ESP-TLS connector and HTTP response path, the static CPU0 worker,
  and the bounded project JSON reader/writer. The SDK REST example and Registry cJSON 1.7.19~2 use
  heap-backed objects. Registry json_parser 2.0.0 uses a separate jsmn token workspace. Neither
  provides the fixed weather records, so the adapter owns only the schema and source mapping.
- The Open-Meteo free non-commercial descriptor declares potential fields, one request per refresh,
  attribution and product retention/cadence limits. The codec publishes independent current/forecast
  records with validity masks, UTC time, model origin and actual periods. Unlisted source codes become
  `unknown`. Short/misaligned optional arrays do not shift observations to another hour.
  [Forecast variable and response documentation](https://open-meteo.com/en/docs),
  [access terms](https://open-meteo.com/en/terms).
- The same volatile cache applies effective expiry, clears expired values and discards elapsed
  periods without re-anchoring the requested window. LAN/captive Web Status and Diagnostics use the
  common projection. A local-display weather page remains future work. Provider settings, credentials
  and generation-safe adapter switching belong to the next change.

## Verification

- Host fixtures exercise full/current-only/forecast-only results, real zero versus unavailable,
  unknown codes and explicit error envelopes, UTC refresh-start anchoring, sparse slots, retention
  across failed refresh, and true three-hour periods. Web JSON fixtures cover nulls, independent
  any/rain/snow probabilities, expiry and bounded chunks.
- TypeScript and the two byte-identical Web builds passed. Compressed assets are 74,759 bytes
  (+599 from the preceding dependency patch).
- Linked static PSRAM grew by 368 bytes for the weather cache/result scratch and 416 bytes for the
  two Web snapshot copies. The transport/URL block stayed 4,610 bytes, including the same 4 KiB
  response buffer. The existing worker stack and request-count limits remain in place.

- `./tools/check.sh full` passed host, sanitizer, static, reproducibility and target gates. The ordinary
  ESP32-S3 image is 1,823,696 bytes (+4,464). The gate also passed the protected-storage and driver/OLED
  profile checks.
- Headless Chromium rendered the full fixture at 1280 and 390 px without horizontal page overflow.
  The narrow full forecast scrolled inside its panel. At 390 px the sparse fixture showed missing
  humidity and precipitation fields as unavailable, real zero wind and probability as zero, an
  unknown condition, and an explicit coverage gap. The forecast-only fixture rendered its forecast
  alongside the missing-current message. No console errors were reported.

Verification used synthetic payloads and the target build. Live provider reachability, on-device
resources and captive-browser behavior remain connected acceptance evidence.

Next task: `WEATHER-SELECTION-01`.
