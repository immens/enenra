# Display-aligned Web Status

`WEB-STATUS-ROOM-CONDITION-01` implements `WEB-012` / `DEC-197` with `WEB-001`, `UI-033`,
`UI-038`, `UI-039` and `HIST-008`. The change covers the Web summary. Physical display
layout and target deployment remain separate.

## Implementation and component assessment

- Reuse `EnvironmentSummarySelector` for CO2/eCO2 and VOC Index/tVOC alternatives. Extend its
  independent members with formaldehyde; NOx, PM2.5/PM10 and temperature/humidity remain independent.
- Retain four already-computed `ConditionResult` values in `AttentionSnapshot` before PM/comfort
  domain combination. Existing thresholds, window state, hysteresis, exclusions and evaluator outputs
  remain unchanged. The allocation-free station JSON encoder streams `summary` choices and each
  contributing metric's nullable `assessment` from the same captured complete station snapshot.
- Reuse pinned Preact, daisyUI card/badge/alert facilities and uPlot 1.6.32. The component guides and
  pinned local TypeScript API were consulted. Existing Espressif HTTP handling and the project's
  bounded JSON writer remain the transport; this projection adds no reusable protocol or UI runtime
  needing another Registry component. The dependency review checkpoint remains due December 10.
- Web consumes four groups: carbon dioxide, particles, gases and comfort. Independent NOx and HCHO
  stay visible. Expected unavailable members retain their place; stale/invalid numeric values become
  an explicit dash. A fallback is honestly named eCO2/tVOC with a Proxy badge, and does not clear a
  persistent accepted-device fault. eCO2 receives no invented measured-CO2 assessment.
- Assessment badges use evaluator results, including window/dwell semantics. Accuracy limitation,
  assessment warm-up and hardware failure have separate text/icon treatment. Profile modification
  metadata and an absent recommendation remain hidden as previously accepted.
- Pollutant sparklines fetch only selected supported series, sequentially, using `buckets=36`.
  At most six recent three-hour suffixes refresh every five minutes while continuously visible;
  leaving/hiding cancels that work. Unsupported alternatives have no invented graph. Existing gaps
  remain null; limited-quality evidence has a separate colour and visible explanatory text. Comfort
  has current values only. The selected full-day chart retains its lazy metric-specific requests.
- Stock responsive grids provide two desktop cards per row and one phone card per row. Native CSS
  subgrid aligns member labels, bands, values, caveats and graphs even when text wraps. Source-backed
  icons are shared with the display; the former all-metric card style map was removed when unused.

## MCU cost boundary

The estimate is four fixed `ConditionResult` values, bounded by 128 bytes per retained attention
snapshot, plus a small stack-local selector result while encoding. Existing snapshot owners account
for the corresponding fixed copies. There is no new window, history ring, project heap allocation,
RTOS task, stored setting or NVS migration. The JSON writer retains its 256-byte chunk bound.
Charts, suffix-response objects and their rendering live in the browser. Six serial suffix reads
export at most 216 existing buckets per refresh; the existing selected full-day export is independent.

## Verification

- All 38 normal and sanitized host suites passed. New cases cover distinct PM and comfort bands,
  unchanged warm-up semantics, clearing excluded factors, independent HCHO selection, honest proxy
  identity, and bounded JSON chunks. Tests extend the existing evaluator/selector/Web suites.
- Existing Web tests now also exercise selected/supported suffix IDs, unsupported eCO2, explicit
  gaps, limited-quality points and the 36-bucket bound. Byte-identical double generation passed.
- Real-browser synthetic source previews at 1280, 390 and 320 pixels showed no horizontal overflow
  or overflowing reading cells. Mixed Good/Poor comfort, provisional HCHO and limited VOC evidence
  remained distinct. Proxy/failed/stale cases retained all expected slots while hiding stale numbers.
  Empty summary selection displayed an explicit waiting state.
- On desktop, measured plot top coordinates matched across both PM members and all three gas
  members after the subgrid correction. The phone view retained paired PM/comfort and wrapped HCHO
  below the VOC/NOx pair. The existing full-day selector accepted a formaldehyde selection.
- The temporary request log confirmed six distinct 36-bucket reads for the full summary and five
  for the eCO2 fallback case. No unsupported eCO2 series or all-metric history body was requested.
- `./tools/check.sh full --metrics` passed on the final source: all 14 stages, including normal/
  sanitized host suites, Clang-Tidy, reproducible Web assets and ordinary/protected-storage/profile
  gates. The final run took 98 seconds and reused eligible exclusion evidence under the existing
  profile-sensitive cache; both profiles had also passed fresh builds.
- The ordinary application is 1,855,792 bytes, 2,800 bytes above the preceding shared-icon image.
  Combined compressed Web assets are 91,712 bytes, an increase of 1,613 bytes. These totals cover the whole change.
- `./tools/check-context.sh audit` and `git diff --check` passed.

These browser fixtures contain synthetic environmental states; target evidence is recorded separately below.

## Target deployment and acceptance

The November 11 deployment was authorized. `./tools/idf.sh -p <serial-port> app-flash`
completed without erasing settings. The running ELF SHA256 matched the checked file.
The application remains 1,855,792 bytes. No production source change or new resource variant was needed.

- The station returned in configured STA mode. The accepted inventory retained seven matched devices.
  At 187 seconds uptime, SCD41, SCD30, SHT4x, BME280, SGP41, SFA40 and SPS30 were operational,
  all with zero boot-lifetime acquisition errors and zero manufacturer fault masks.
- `/api/station` returned all eight selected summary members and individual evaluator results.
  Temperature/humidity were valid; pollutant source/assessment warm-up remained independently typed.
  The bounded CO2 history route returned the first retained bucket after restart.
- Real LAN Web loaded four cards, eight readings and six trend plots at 1280 pixels without
  horizontal overflow. HCHO and PM assessment warm-up were visible separately from source quality.
  The saved WeatherAPI.com configuration returned fresh weather and six forecast records.
  No configuration, inventory or external service settings were changed during verification.
- At 64 seconds, internal heap free/minimum/largest block was 111,087/44,880/32,768 bytes.
  At 187 seconds after Web use, those values were 109,603/28,572/31,744 bytes. The resource diagnostic
  marked lifetime headroom degraded; current free heap remained above the 25% `NFR-009` floor.
  The measurements do not isolate a cause for the lower lifetime minimum.
- The completed loop windows reported 9.584 ms maximum pass / 12 ms maximum lateness at the earlier
  sample and 11.417 ms / 14 ms later. Web/station stack minimum free at the earlier sample was
  3,040/6,144 and 4,288/8,192 bytes respectively. This is bounded startup/Web evidence, not a soak.

Physical-panel icon readability remains owner review under `FINAL-DISPLAY-UI-01`.
The live review also exposed two non-blocking Status polish items: the weather card touches the indoor
grid, and uPlot's automatic horizontal range is misleading with only one post-reboot history bucket.
They were corrected in [the next Web update](WEB_STATUS_POLISH_2026-11-11.md), together with
resize overflow and first-point readiness. No additional firmware changes were made during this initial flash task.
