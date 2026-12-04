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
| Web Status freshness | Verify startup, disconnect and recovery. Distinguish transport from model readiness and identify retained values and the retained action as belonging to the last received update (`PROD-007`, `WEB-001`, `WEB-006`, `WEB-011`). The live Diagnostics overview handles a separate snapshot. |
| Web navigation and history | Make the fault notice take the owner to the relevant Diagnostics section. Give Diagnostics and Settings their own primary heading and clear section navigation, including Expert content. Provide a textual equivalent for the 24-hour chart, a path to measurement provenance, and a visible cue for the rest of the phone forecast strip (`PROD-011`, `WEB-001`, `WEB-003`, `WEB-005`, `HIST-008`). |
| Web setup and drafts | Add a first-run Wi-Fi entry and a clear continuation address after handover. Fix the open-authority warning's joined text. Check that internal navigation preserves non-secret drafts or explains their discard, and that valid evaluator settings render without a false error during loading (`NET-008`–`NET-010`, `WEB-002`, `WEB-003`, `WEB-007`, `WEB-008`). |
| Web visual polish | Review the radial background wash, repeated small uppercase labels, and nested assessment cards in the same pass as headings and section navigation. Use the existing semantic palette and chart signals. At desktop and phone widths, give the current task and measurements the strongest hierarchy (`WEB-004`, `WEB-012`). |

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
