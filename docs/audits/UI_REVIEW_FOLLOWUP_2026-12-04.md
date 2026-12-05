# UI review follow-up

Updated 2026-12-04.

## Review items

Impeccable critique and the December 4 Unslop pass inform these follow-ups. Live Diagnostics
already updates its overview and loads technical details on disclosure. Its navigation and
visual hierarchy still need review.

| Area | Disposition and next acceptance check |
|---|---|
| Display overflow and navigation | Fixed Devices, Network and System pages pass in SDL under `DISPLAY-FIXED-PAGES-01`. The check includes About, Time, Services, Resources and bounded long captions. On the panel, check viewport fit, swipe discoverability, Back and idle return (`UI-023`, `UI-040`, `TEST-026`). |
| Display bootstrap and storage recovery | Network opens dedicated Wi-Fi setup for the active AP (`NET-007`, `UI-037`). The storage flow shows the blocker, a restart to retry, and physical reset guidance (`UI-029`, `REC-006`). SDL checks UI behavior with synthetic input. Verify the AP and recovery flows on the panel. |
| Display Status and details | Fixed Status uses the selected muted per-reading Gases trends, including dashed limited history (`DEC-206`). Measurement details are in Devices → Readings (`DEC-207`). SDL checks layout at 320 × 480. Verify reading distance, touch and states on the panel under `TEST-026`. |
| Web Status freshness | Startup, retained readings/advice, retry and boot-scoped ETags pass in host/Chromium checks under `WEB-STATUS-FRESHNESS-01`. The live Diagnostics overview handles a separate snapshot (`PROD-007`, `WEB-001`, `WEB-006`, `WEB-011`). |
| Web navigation and history | Section links, direct sensor-fault navigation, source labels, a history data table, and the narrow forecast cue passed Chromium checks (`PROD-011`, `WEB-001`, `WEB-003`, `WEB-005`, `HIST-008`). |
| Web setup and drafts | First-run entry, handover addresses, draft-discard guidance and valid evaluator loading passed fixture checks. Verify on device over LAN and captive access (`NET-008`–`NET-010`, `WEB-002`, `WEB-003`, `WEB-007`, `WEB-008`). |
| Web visual polish | Status uses a flat background, Diagnostics uses sentence-case card labels and grouped evidence, and Settings groups the existing forms. Shared palette and chart semantics are retained (`WEB-004`, `WEB-012`). |

## Web Status freshness

- The `/api/station` ETag includes the existing boot identity. The host test confirms that a tag from
  a different boot fails validation even when the generation repeats. Same-boot lookups retain 304s.
- Chromium at 1440 × 900, 390 × 844 and 320 × 680 exercised startup, 200/304, a failed read, the
  retained condition/measurements/advice, reconnect and a repeated generation on the next boot.
  A 304 preserved the original receipt time. The primary navigation worked with mouse and keyboard,
  and the tested views had no horizontal overflow. A fresh browser with unavailable data showed the
  retry and password notices without presenting an old snapshot.
- The browser run replayed synthetic API responses. Physical LAN and captive-browser verification
  remain pending for deployment. Display acceptance (`TEST-026`) stays deferred.
- The full gate passed all 14 stages in 98 seconds. Embedded Web assets total 94,060 bytes, up 97 bytes
  from the previous local bundle. The ordinary ESP32-S3 app is 1,883,440 bytes.
- The Web heading uses the display's palette for the current Room condition (`UI-033`). After a
  failed read, the retained label uses muted text alongside its existing receipt notice. Chromium at
  1440, 390 and 320 px confirmed the four labels, neutral startup and unavailability, loss and recovery
  via 304, contrast and fit. The embedded bundle is 95,795 bytes, 61 bytes above the trend-only build.
  The full gate passed 14 stages in 101 seconds. The ordinary image is 1,885,472 bytes.

## Designer's second Web concept

- The supplied Status variants use a compact condition/action area and disclose history beneath the
  summary. Keep the existing indoor-first order and separate connection, equipment, and assessment
  meanings. Retain all independent readings and the accepted three-hour per-reading trends.
- Settings v2 groups distinct transactions. Reuse those groups and add jumps to them, preserving
  current validation, authorization and secret handling. Diagnostics uses compact overview cards and
  evidence rows. Keep technical reads behind disclosure and make sensor evidence reachable from Status.
- Under `DEC-208`, Chromium at 1440, 390 and 320 px confirmed no full-history request on entry, one
  selected series on opening, a conditional read on reopening, and cancellation on closing. The data
  table kept gap rows and the chart stayed within the viewport. The fixture used synthetic readings.
- At the same three widths, keyboard activation of the Status hardware notice focused sensor
  acquisition. Maintenance and Expert section links were reachable. Detailed Diagnostics started
  its requests after disclosure, and those test views fit without horizontal overflow.
- First-run Wi-Fi setup opened the network group. At all three widths, mocked handover sent one POST,
  observed one trial and one terminal result, and showed the connected IPv4 and mDNS name or mDNS
  alone when no address could be read. The page cleared the input secrets. The API host checks cover
  null, failed and successful address projections; actual Wi-Fi switching still awaits hardware.
- In a 3.3-second Settings window, the earlier Web build made three station reads and the current
  build made zero at 390 and 320 px. Status resumed on return. A valid Expert profile opened without
  a malformed-state flash, and the SSID draft was discarded on leaving as indicated by the notice.
  At 320 px, the forecast hint was visible and the forecast strip scrolled by keyboard.
- The combined full gate passed all 14 stages in 132 seconds. The ordinary ESP32-S3 image is
  1,885,552 bytes and its compressed Web assets total 95,910 bytes.
- USB `app-flash` deployed the ordinary image. The running ELF matched the local build. Configuration revision 26 and
  all six accepted inventory identities in generation 2 matched their pre-flash state. At 124 s,
  all six devices supplied fresh readings with zero acquisition errors. Driver inputs, SNTP, MQTT
  and weather were ready. Chromium confirmed on-demand history and suspended Settings polling on LAN.
  [Short API timing comparison](WEB_API_AUDIT_2026-11-25.md#lan-measurement-after-ordinary-app-deployment).
  Captive access and Wi-Fi handover remain pending for this image.

## Fixed trend windows

- `TREND-WINDOW-01` implements `DEC-209` (`UI-038`, `WEB-012`, `HIST-008`) with stock pinned LVGL
  and uPlot. The display retains 36 slots and the existing shared ring. The history API is unchanged.
- Host tests verified empty, right-aligned, rolling and expired buckets and preserved gaps and quality.
  The ten SDL scenario smokes passed and the Status capture showed the subdued guide lines.
- Chromium at 1440, 390 and 320 px verified one keyboard-operable history row open at a time, zero
  initial full-series requests, an ETag hit on reopen and cancellation on switching. Synthetic data
  verified an empty plot frame, no singleton dot, a right-aligned line, a one-bucket left shift and
  gaps in the table. The chart and table fit all three widths.
- The trend-only build passed 14 stages in 108 seconds. USB `app-flash` deployed the subsequent
  1,885,472-byte build with the Web heading. The running ELF matched the local build.
  Secret-redacted configuration revision 26 and six accepted identities in generation 2 matched
  the pre-flash state. At 127 seconds all six sensors were operational with fresh canonical readings
  and zero consecutive errors. All three driver inputs were active. SNTP synchronized, MQTT published
  successfully, and weather was ready. All four Web assets matched the build, and LAN Chromium at
  390 px confirmed the condition color and one history request on opening a row.

## Compact tiles and history point inspection

- `TREND-INSPECTION-01` implements `DEC-210`. Compact Web and panel plots omit grid lines, and the
  Web summary omits source names. The three Microclimate readings reuse the existing 36-bucket
  projection. The 24-hour chart has one tooltip per observed interval and one open row at a time.
- Chromium at 1440, 390 and 320 px confirmed mouse hover, mobile emulated tapping, arrow keys and
  Escape. A gap cleared the tooltip. The layout fit with all three Microclimate sparklines and no
  table. The status capture and all ten SDL scenario smokes passed.
- The full gate passed 14 stages in 94 seconds. The 1,886,080-byte ordinary image embeds 96,520 bytes
  of Web assets. After USB `app-flash`, the running ELF matched the local build. Configuration revision 26 and
  all six accepted inventory identities in generation 2 matched their pre-flash state. The live
  Web assets matched, and LAN Chromium verified a pressure-tooltip reading in hPa.
- At 147 seconds all six sensors were operational with fresh canonical readings and zero consecutive
  errors. The three declared driver inputs were active. SNTP synchronized, MQTT was usable, and weather
  was ready.

## Web navigation, tab return and chart scale

- `WEB-SECTION-NAV-01` implements `DEC-211`. Baseline LAN Chromium at 320 px reproduced a 24 px
  tab-row shift between Status and other pages. At 1440 px, the two Settings links jumped to the
  same vertical position and keyboard focus outlined the full section. The revised client keeps
  the tabs fixed at the top, focuses the actual headings, and stacks the Settings groups in order.
- Chromium at 1440, 390 and 320 px confirmed stable tab geometry across statuses and scroll, heading
  focus, Details disclosure, Expert ordering, the hardware-fault shortcut and no horizontal overflow.
- A browser fixture simulated document visibility. With a new bucket during two minutes in the
  background, the former compact chart missed the return refresh. It now revalidates immediately.
  The opened 24-hour series refreshes on return; closed rows stay lazy. Unchanged series returned 304.
- Actual station pressure means near 1001.75–1001.95 hPa produced labelled ticks close to the data.
  Host-side Web checks cover a constant series, tight pressure variation, negative values and zero.
  The full gate passed 14 stages in 93 seconds. The ordinary ESP32-S3 image is 1,886,240 bytes.
- After USB `app-flash`, the running ELF matched the local build and all four Web assets matched
  the 96,673-byte embedded bundle. Configuration revision 26 and six accepted identities in inventory
  generation 2 matched their pre-flash state. LAN Chromium at 320 px confirmed navigation and focus;
  at 390 px a single pressure bucket near 1002 hPa kept the value axis close to that reading.
- At 124 seconds all six sensors were operational with fresh canonical readings and zero consecutive
  errors. The three declared driver inputs were active. SNTP synchronized, MQTT was usable, and weather
  was ready.

## History frame and shared page width

- `WEB-LAYOUT-STABILITY-01` keeps history loading, empty and retry feedback inside the plot frame.
  Settings uses the common page width and a single vertical sequence (`HIST-008`, `WEB-004`).
- The baseline browser run at 1440 px measured 768 px for Settings versus 1120 px on Status and
  Diagnostics. A delayed history response reduced the open row from 323 to 303 px. The revised
  build kept all three page widths equal at 1440, 390 and 320 px. The open row stayed at 303 px during
  delayed success, an empty reply, a failure and retry. The full-series read remained on demand.
- The full gate passed 14 stages in 86 seconds. USB `app-flash` deployed the 1,886,352-byte ordinary
  image. The running ELF matched the local build
  and the four served Web assets matched the 96,779-byte bundle. Configuration revision 26 and six
  accepted identities in inventory generation 2 matched their pre-flash state. LAN Chromium at
  1440 and 390 px confirmed shared page widths and a live pressure row of 302 px before and after a delayed response.
- At 131 seconds all six sensors were operational with fresh canonical readings and zero consecutive
  errors. The three declared driver inputs were active. SNTP synchronized, MQTT was usable, and weather
  was ready.

## Compact reading quality and mixed history

- `WEB-TREND-QUALITY-01` implements `DEC-212`. The chosen MDI metric and quality symbols share
  the name row with the evaluator result. The hint opens by pointer, touch or keyboard. Units remain
  visible for missing current readings when present in station metadata.
- A stock uPlot monotone curve is built per contiguous sample run and clipped to bucket boundaries
  for valid and limited-quality stroke styles. The browser test checked both colors, dashed spans,
  smoothing and a real gap in a synthetic response at 1440, 390 and 320 px.
- A synthetic SCD41-to-SCD30 takeover kept the canonical CO2 tile with valid quality and no proxy
  indicator. The recorded transition appeared in the 24-hour tooltip. The attached station's
  accepted inventory does not include SCD41; the test uses synthetic API responses for both sources.

## Shared 24-hour trend styling

- `DEC-213` applies the compact curve and bucket strokes to the lazy 24-hour accordion. Each row
  uses the existing MDI artwork. The point marker and tooltip show the selected interval's quality
  and any recorded source change.
- [Synthetic station and history responses](../../firmware/web/scripts/fixtures/station-history.mjs)
  provide a full ring of 288 five-minute buckets, true gaps, limited intervals, constant pressure
  and the SCD41-to-SCD30 transition. Run `node firmware/web/scripts/test-history-metric-choices.mjs`
  from the repository root with Web dependencies installed. The fixture is outside the shipped Web
  bundle and can also fulfill station and history requests in a browser test.
- Chromium verified both charts at 320, 390 and 1440 px, including finite spline coordinates,
  isolated warning strokes, real gaps, one inspection marker, mouse/touch and keyboard tooltip
  access, source change and on-demand full-series requests. The full gate passed all 14 stages
  in 103 seconds. The ordinary image is 1,887,520 bytes.
- USB app flash deployed the application.
  The station served all four matching Web assets. Configuration revision 26 and inventory generation 2
  matched their pre-flash state. Chromium on LAN verified the Pressure row's icon, tap-to-load
  behavior and hPa tooltip against live data at 390 px.
- At 137 seconds all six accepted sensors delivered fresh canonical readings with zero consecutive
  errors. All three driver inputs were active, SNTP was valid, MQTT was usable, and weather was ready.
  The full ring and the SCD41 transition were verified with synthetic data.

## Summary alignment and anchored tooltips

- `WEB-STATUS-ALIGN-01` keeps the canonical pressure reading in Microclimate. The three-column
  grid uses card width. Shared rows align readings and plots when a heading wraps.
- `DEC-214` uses pinned DaisyUI tooltips for current quality and 24-hour inspection. The chart
  points to the selected marker and keeps the tooltip inside both chart edges. The compressed
  Web bundle grew by 2,033 bytes to 99,986 bytes.
- Synthetic Chromium checks at 320, 390, 1110, and 1440 px covered the Microclimate layout,
  hover and touch, keyboard inspection and dismissal, and both chart edges.
- The full gate passed all 14 stages in 95 seconds. USB app flash deployed the application (1,889,552 bytes).
  Configuration revision 26 and inventory generation 2 matched their pre-flash state. Live Chromium
  at 390 and 1110 px verified aligned values and the anchored pressure hint in hPa.
- At 130 seconds all six sensors had fresh canonical readings and zero consecutive errors.
  The three driver inputs were active, SNTP was valid, MQTT was usable, and weather was ready.

## Compact Microclimate and plain history rows

- `DEC-215` restores paired temperature and humidity in compact Web Microclimate. The metric name
  and native disclosure marker identify each 24-hour row. Pressure is available in 24-hour history.
- With the same synthetic Particles and Microclimate data, the previous bundle produced cards of
  239 and 257 CSS px at a viewport of 1181 px. The revised cards matched at 320, 390, 1181, and
  1440 px. Chromium confirmed both compact climate trends, plain row headers, keyboard and touch
  disclosure, and pressure requested only when opened.
- The full gate passed all 14 stages in 102 seconds. USB app flash deployed the application (1,889,424 bytes).
  All four served Web assets matched, and configuration revision 26 and inventory generation 2 were
  preserved. Live Chromium at 1181 px confirmed aligned cards and on-demand Pressure with an hPa tooltip.
- At 161 seconds all six sensors had fresh canonical readings and zero consecutive errors. All three
  driver inputs were active, SNTP was valid, MQTT was usable, and weather was ready.

## Icon placement in the Web Status summary

- `DEC-216` places the existing molecule, grain and thermometer artwork in the Gases, Particles
  and Microclimate headings. Reading rows retain their quality hints and evaluator results.
- Synthetic Chromium checks at 320, 390, 1181 and 1440 px covered group icons, reading quality
  hints, weather condition artwork, matching card heights, and plain 24-hour row headers.
- The full gate passed all 14 stages in 89 seconds. The embedded Web bundle is 99,789 bytes,
  64 bytes smaller than the preceding build. USB app flash deployed the application (1,889,360 bytes).
- All four served assets matched. Configuration revision 26 and inventory generation 2 were
  preserved. Live Chromium at 390 and 1181 px verified the three group icons, plain history rows,
  and current weather artwork after WeatherAPI recovered on its scheduled retry.
- At 134 seconds all six sensors had fresh canonical readings and zero consecutive errors.
  Driver inputs, SNTP, MQTT, and weather were ready.

## Reading tooltip touch dismissal

- On December 5, multiple reading tooltips remained open on a phone.
  `WEB-STATUS-HINT-DISMISS-01` closes the active hint on outside pointer input (`WEB-012`,
  `DEC-214`). The application owns the forced-open state and keeps DaisyUI's pinned styling.
- On the previous app, Chromium with touch input and unfocused buttons reproduced two open hints
  after a second tap and still showed two after an outside tap.
- The reproducible embedded Web bundle is 99,860 bytes (+71). The 1,889,424-byte ordinary
  app passed all 14 repository checks and was written application-only. The running ELF matched,
  and configuration revision 26 and inventory generation 2 were preserved.
- On the new app the same 390 px Chromium touch check left one hint after a second tap and zero
  after an outside tap. Page navigation dismissed the hint. Desktop Chromium at 1181 px verified
  mouse hover, focus from the keyboard and Escape.
- After warm-up all six sensors were operational with zero acquisition errors. SNTP was valid and
  MQTT was usable. Weather reported a transport timeout and was waiting for its scheduled retry.
  The optional WebKit run was skipped after its browser download exceeded the allotted wait.

## Devices layout evidence

- [Devices mockup](../research/display-devices-mockup.html): four devices per page, a fault summary
  that opens diagnostics directly, and separate Readings and Diagnostics. Browser checks covered 26
  screen states at exactly 320 × 480. All nine devices and ten SPS30 readings were reachable, Back
  restored each list page and focus, and enabled controls were at least 62 × 62 px.
- `DEC-205` accepts the Devices grouping and controls under `Q-UI-001`. The shared LVGL screen uses
  stock 9.5.0 buttons, labels and gestures. The projector preserves individual canonical reading
  captions in a fixed array for pagination (`PROD-009`, `PROD-012`, `UI-023`, `UI-026`–`028`,
  `UI-032`, `UI-041`).
- The SDL `device-fault` smoke paged through a nine-device list and ten SPS30 readings without scrolling.
  It verified both carousel directions, the fault shortcut, Back to the originating page, first-page
  reset on re-entry, nested swipe isolation, unchanged redraw and idle return. The root carousel
  used a measured peak of 33,792 bytes in SDL against a 65,536-byte target LVGL pool budget.
- The ordinary ESP32-S3 image is 1,809,216 bytes. Its diagnostic PSRAM storage is 22,260 bytes for
  three 7,420-byte views (outgoing, mailbox and incoming), from the linked ELF.
- `./tools/check.sh full --metrics` passed all 14 stages in 437 seconds, including normal and sanitized
  host tests, Clang-Tidy, and fresh default/no-sensors profile evidence.
- Physical touch, readability and latency still require `TEST-026`. Buffer and CPU defaults are
  tracked under `Q-HW-002`.

## Combined display verification

- `DISPLAY-FIXED-PAGES-01`: System, Network, Time, Services, Resources and About fit the fixed
  viewport in SDL. Coverage includes a long station SSID, time zone and connection-failure text.
- `FINAL-DISPLAY-UI-01`: the four-gas fixture and the adjacent Particles and Microclimate groups fit
  together. The original smoke covered group details before the owner consolidated measurement
  details in Devices. The host projector verifies stale-value withdrawal, fallback and bounded
  history gaps.
- `DISPLAY-LOCAL-RECOVERY-01`: SDL checks that Network opens a separate setup page with a synthetic
  AP and a password with a leading zero, Back withdraws the visible code, replacement updates it,
  and expiry closes the page and removes the entry. The storage fixture covers Status and System,
  fixed reset guidance and the one-shot retry request.
- The shared SDL smoke passed all ten diagnostic scenarios. Six additional Status captures exercised
  sparse, warm-up, limited, stale, unavailable and fallback data. The measured SDL root peak was
  38,800 bytes against the target's 65,536-byte LVGL allocation budget.
- `./tools/check.sh full --metrics` passed all 14 stages in 177 seconds. The ordinary image is
  1,882,912 bytes. Linked PSRAM symbols reserve 22,452 bytes for display diagnostics and 6,652 bytes
  for the main projection storage. Physical RAM/PSRAM behavior and touch latency remain unmeasured
  for this build.
- At the combined `TEST-026` panel check, verify the ordinary and night modes, Status at about 1.5 m,
  arm's-length detail and touch, root wrap, nested Back, Devices paging and 60-second idle return.
  Check real AP association, local Web handover and credential withdrawal in a provisioning run.
  Exercise recovery and retry only with controlled storage-fault evidence. Preserve the active
  station configuration and inventory during ordinary firmware acceptance.

## First panel run

- The ordinary app installed with `app-flash`. The running ELF matched the image, configuration
  revision 26 and all six accepted inventory records in generation 2 were identical before and
  after flashing. All six devices became operational and published fresh readings. SGP41 logged one
  measurement-read NACK; subsequent samples were current, and the counter stayed at one over five
  minutes. SCD30 reported active BMP58x pressure compensation. SNTP synchronized, MQTT connected
  and weather returned HTTP 200 after startup.
- After the first five-minute rollover, all four Gases series had samples in both intervals. This
  verifies the live history input. The first boot began with an empty volatile history ring.
- Devices rows looked inactive on the panel during review. Separate high-contrast model
  names and chevrons from the quieter status line, with visible pressed feedback. The SDL check
  opens a healthy device while Previous on the first page is disabled.
- With the row update, the full gate passed 14 stages in 96 seconds. The 1,883,152-byte ordinary
  image was installed with `app-flash`; running ELF SHA-256 matched the local build. At 124 seconds, settings
  revision 26 and inventory generation 2 remained identical. All six devices had fresh readings
  and zero acquisition errors in this smoke. SNTP, MQTT and weather were ready. The owner verified
  that available Devices rows and disabled Previous were visually distinguishable.
- The carousel position cue follows the Devices mockup with three muted 4 px circles and a 7 px
  accent circle for the selected screen. All four active positions and native swipes passed in SDL.
  The quick gate and ordinary ESP32-S3 build passed. The 1,883,200-byte image was installed with
  `app-flash`; running ELF SHA-256 matched the local build.
  At 126 seconds, configuration revision 26 and inventory generation 2 were unchanged, all six
  devices published fresh readings with zero acquisition errors, and SNTP, MQTT and weather were
  ready. Physical review of the revised cue is pending.
- The maintained network profile reconnects to LAN; captive access was inactive in this run.
  The full AP setup and blocked-storage journeys still require a suitable physical test state.

## Status summary consolidation

- `DEC-207` makes the Status groups passive and uses Devices → Readings for measurement age,
  quality, and source. Removed the group-detail screens and their caption storage. Device readings
  accept both canonical floating-point and integer values. A stale value keeps its age and status.
- The host test checks numeric VOC Index and stale NOx Index. SDL checks passive Status cards,
  carousel swipes, and the SGP41 device readings. All ten SDL scenario smokes passed.
- The full repository gate passed 14 stages in 97 seconds. The 1,882,000-byte ordinary image was
  installed with `app-flash`. Running ELF SHA-256 matched the local build. At 126 seconds, configuration
  revision 26 and inventory generation 2 matched their pre-flash state. Six devices supplied fresh
  samples with zero acquisition errors. VOC and NOx indices were present in the live station model.
  BMP58x compensation, SNTP, MQTT and weather were ready. Panel review of the revised Status is pending.

## Local Wi-Fi recovery

- `DISPLAY-LOCAL-RECOVERY-01` adds the locally confirmed start and stop to Network under
  `NET-002`, `NET-007`, and `NET-008`. Host tests exercise the offline-station recovery path, the
  ordering of STA stop before protected AP startup, restoration after an AP error, and code renewal
  on the next activation. The existing network transaction tests still cover rollback and handover.
- The implementation adapts `NetworkRuntime`, ESP-IDF v6.0.3 `softap_sta` and LVGL 9.5.0 controls.
  Espressif `network_provisioning` v1.4.0 would add a second credential protocol beside shared Web
  transactions. The target configures WPA2 before resuming the saved STA profile and uses a byte-sized
  display action and result mailbox over the existing GUI and station cadences.
- All ten SDL scenario smokes passed. The fixture checks cancellation, one command per confirmation,
  retry after failure or a busy transaction, opening setup on activation, and password withdrawal.
  The measured fixture peak was 37,968 bytes against the panel's 65,536-byte LVGL pool.
- The full repository gate passed 14 stages in 171 seconds. The ordinary ESP32-S3 app image is
  1,883,312 bytes and `image-info` validated its image hash.
- `app-flash` deployed that ordinary app. The running ELF matched the local build. The public configuration
  snapshot (revision 26) and all six accepted inventory identities (generation 2) matched the
  pre-flash state. The accepted STA profile reconnected to LAN on boot.
- After the recovery AP became available, LAN diagnostics confirmed simultaneous captive and station
  access with one associated AP client. The confirmed stop returned captive access to `closed`
  without rebooting. Configuration revision 26 and inventory generation 2 still matched baseline.
  All six devices had fresh readings with zero acquisition errors. SNTP synchronized, MQTT
  reconnected and weather recovered on retry after an initial provider timeout.
- The owner opened the local Web UI from a phone connected to the recovery AP and verified that
  the display withdrew the password after stopping the AP.

## Display prototype reference measurements

| Task | Priority | Status | Outcome |
|---|---|---|---|
| DISPLAY-BUFFER-SIZE-01 | P1 local UI | `measured` | PSRAM 20→48 rows: FPS 8→11, render 89→66 ms; strongest tested candidate |
| DISPLAY-INTERNAL-BUFFERS-01 | P1 local UI | `measured` | Internal vs PSRAM: median 9 vs 8 FPS, render 85.5 vs 89 ms; no large acceleration |
| DISPLAY-CPU-COMPARISON-01 | P1 local UI | `measured` | CPU 160→240 MHz: 7–8→8–9 FPS, render ~105→90 ms |
| DISPLAY-SCROLL-PERFORMANCE-01 | P1 local UI | `measured` | Native baseline: 7–8 FPS, median render/flush 104/11 ms |

The paired measurements are recorded in the [buffer-size](../archive/DISPLAY_BUFFER_SIZE_2026-11-18.md),
[memory-placement](../archive/DISPLAY_INTERNAL_BUFFERS_2026-11-18.md),
[CPU-rate](../archive/DISPLAY_CPU_COMPARISON_2026-11-18.md), and
[native-scroll](../archive/DISPLAY_SCROLL_PERFORMANCE_2026-11-18.md) archives.
