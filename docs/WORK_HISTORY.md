# Work history

[Open tasks](../PLAN.md) · [Station status](../STATUS.md) · [Recording rules](README.md#recording-rules)

## 2026-12-09

### Shared firmware code

The [sharing rules](CODING_STANDARD.md#sharing-code) keep protocol state in each driver.
Explicit capability lists remain mandatory. Seven families reuse stateless unsupported responses,
removing duplicate handlers without another base class. Four providers share probe result updates.
Temperature and humidity share range evaluation with independent trackers. HTTP completion and
NVS reads stay local to their adapters. Record owners use the same bounded byte cursors.

Both host suites passed (38 each), including version 1 network bytes and unsupported operations.
The combined check resumed after focused Clang-Tidy fixes. Production C++ shrank by 413 lines
against the preceding baseline, including new files. The ordinary image went from 1,861,776 to 1,860,240 bytes.

The ordinary, protected-storage and no-sensor profiles passed, including driver exclusion.
USB `app-flash` verified the ordinary image. The running ELF SHA-256 matched the local build.
Public settings (revision 6) and inventory identities (generation 1) were unchanged.
All six devices, MQTT and SNTP were operational after startup. Minimum free station task stack
was 3,788 bytes (previous boot 3,980), Web 2,104 bytes on both boots. These are boot observations
with different uptimes, not worst-case bounds.

On the repeat USB check, esptool found no changed sectors, verified the image and rebooted without
writing flash. The running hash and stored revisions matched. All six sensors reported zero
acquisition errors after warm-up. Temperature and humidity assessments were valid, history had
started, MQTT published and SNTP synchronized. A read-only Chromium check opened Settings,
Expert fields and Diagnostics. Physical panel acceptance remains open.

### Second simplification pass

`SIMPLIFY-02` / `DEC-221` keeps a written resume point for multi-step work. Seven drivers now
share diagnostic event construction. SCD30 and SCD4x share pressure validation and tracking
while retaining their command timing. All 16 SDL smoke scenarios passed in one simulator mode.

Chromium on synthetic data caught a late password reset after toggling Expert. Repeating the
same sequence after the fix preserved location and expert drafts, cleared the old password,
accepted immediate re-entry, sent only visible changes and reloaded the new revision. Switching
between revisions still replaces drafts. No live settings were submitted.

All 14 stages of `./tools/check.sh full --metrics` passed. The driver check reused the ordinary
build. After the Web timing fix, TypeScript, the browser scenario and the ordinary rebuild passed.
The bundled files matched the browser fixture byte for byte. The clean release check was not part of this test.

The ordinary image shrank from 1,864,720 to 1,861,776 bytes. USB `app-flash`
verified the write. The running ELF SHA-256 matched the local build.
Public settings (revision 6) and inventory identities (generation 1) matched the previous boot.
All six devices reached operational state. MQTT connected and SNTP supplied valid time.

### Checks by scope

`CHECK-SCOPE-01` / `DEC-220` removes the automatic full run for local handoffs. The
[scope table](../CONTRIBUTING.md#required-checks) covers docs, firmware, Web, tooling and release.
The preceding full firmware run took 271 seconds, including 192 seconds rebuilding extra profiles
after build graph changes. Unchanged profile inputs normally reuse earlier evidence.

The revised `quick --metrics` passed five stages in 4.43 seconds on a warm macOS tree. Tool
portability, Python regressions and shell syntax moved to `full`. A dispatch comparison retained
all 14 full commands and the extra cleanup for sign-off. The full builds were not repeated after
this tooling change. A focused Clang-Tidy retry passed on the display adapter using the existing
database. An unknown source was rejected. Tool checks passed.

Combined working-tree change for both tasks, counting each file once.

| Area | Added | Removed | Net |
|---|---:|---:|---:|
| Firmware | 127 | 1471 | −1344 |
| Web | 82 | 173 | −91 |
| Tests | 19 | 385 | −366 |
| Tools and build | 108 | 584 | −476 |
| Documentation and project instructions | 237 | 261 | −24 |
| Generated dependency lock | 1 | 10 | −9 |
| Retired third-party license copy | 0 | 25 | −25 |
| Total | 574 | 2909 | −2335 |

### DEC-219 simplification

The [owner review](audits/SIMPLIFICATION_2026-12-09.md) led to these changes.
Sensor coverage, evaluator options, stored formats and the recovery paths stay intact.

- `MQTT-SETTINGS-RECEIPT-01` fixes the [lost confirmation](#mqtt-commissioning). Four forms share
  submission, receipt matching and feedback by revision. Chromium against the bundled UI and
  synthetic responses at 320, 390 and 1280 px covered all four saves, edits, a different revision,
  conflict reload, rejected authorization and clearing password and weather key fields. Wait for
  the new values before editing again. Loading a new revision still replaces form drafts.
- `OLED-RETIRE-01` removes the temporary adapter, its projections, flag, U8g2 pin and dedicated
  tests. Waveshare remains the panel. All ten SDL prototype smoke scenarios passed, including setup
  and recovery. Physical checks remain in the [queue](../PLAN.md#current-work-queue).
- `SD-STARTUP-01` keeps the SDK card initialization ahead of LCD traffic on shared SPI. A missing
  card is optional. Failure to attach or release the shared device stops panel setup. Only display
  debugging reads sector zero. See the [hardware procedure](HARDWARE_POC.md) and `HW-029`.
- `DIAGNOSTICS-READS-01` removes three standalone handlers. The [overview](WEB_API.md#diagnostics-overview)
  keeps the same serializers, independent missing sections and secret exclusion. The September
  security probe is historical. External scripts that still use these paths need the overview.
- `CANONICAL-LOG-01` shares current and snapshot formatting. Both event templates matched the
  previous fields for present and missing values after event substitution. The diagnostic build
  (`./tools/idf-debug.sh aggregator,display build`) contains both names and the card read event.
- `SENSIRION-STATUS-01` shares the decode mapping across SCD4x, SGP30, SGP4x and SFA4x. Host tests
  cover success, length and checksum errors. Device-specific handling remains local.
- `COMPONENT-FLAGS-01` shares the project compiler policy. The final explicit C++20 option matters
  because SDK options can override the standard selected by CMake alone.

The ordinary image went from 1,866,976 to 1,864,720 bytes (−2,256). Embedded Web assets went
from 99,195 to 99,046 bytes. The ordinary linker map shows internal BSS falling from 120,152 to
119,624 bytes (−528). Internal initialized data, IRAM text and external BSS sizes were unchanged.
This comparison does not measure runtime heap, stack peaks, startup latency or loop time. Removing
the OLED mainly affects source maintenance and the no-sensors image because ordinary builds already
excluded it.

All 14 stages of `./tools/check.sh full --metrics` passed, including sanitized host tests,
Clang-Tidy, reproducible assets and all three profiles. Protected storage went from 1,876,240
to 1,873,968 bytes. No-sensors went from 1,788,464 to 1,773,232 bytes. No profile map includes
U8g2. Comparing retained project sources in the three compilation databases found matching
warning and optimization flag sets. VEML7700 now ends in GNU C++20 instead of the SDK's GNU C++26.
The two diagnostic event names and sector-read event were absent from the ordinary ELF.

USB `app-flash` verified the ordinary application at `0x40000`. The running ELF SHA-256 matched the local build.
Read-only Web checks matched the pre-flash settings (revision 6), configured authority and six
device identities (inventory generation 1). On the preceding image, the three individual response
shapes matched their overview sections. The new image returned all overview sections and omitted
the retired platform feature flag. SNTP and MQTT connected after the update.

The owner cold-started with the slot empty and confirmed readings and swipe navigation. The
platform reported power-on and the same running ELF. The three retired paths returned HTTP 403
on the tested LAN requests. A healthy-card cold start, the diagnostic read on this build and
physical commissioning remain unverified. After cold start all six devices reached operational
state, SNTP was valid and MQTT connected without publication failures. A read-only Chromium check
at 390 px opened settings, expert inputs and live diagnostics. No live settings were submitted.

### Simplification review

`SIMPLIFICATION-REVIEW-01` recorded the [review outcomes](audits/SIMPLIFICATION_2026-12-09.md).
`SIMPLIFICATION-ANSWERS-01` closed the review. `DEC-219` and SRS 0.153 retain all nine editable
threshold groups. `CFG-005` already covers development schema changes. Sensor additions
generally aim to improve accuracy at low cost. No freeze was adopted. `DEC-218`
already covers recovery. The handoff rule now reports task deltas. No firmware or saved data changed.

`SIMPLIFICATION-PLAN-01` recorded the approved queue and reopened review items 3.1.2 and 3.1.3
under `Q-AQI-009`. SRS 0.154 retains the configurable evaluator and clarifies that PM warm-up follows
the selected window, as implemented. Both restrictions were rejected and `Q-AQI-009` was closed
under `DEC-219`. The profile and its storage format remain unchanged.

### Reliability requirements

`REL-REVIEW-01` (`DEC-218`) revised the draft recovery and sustained operation criteria.
The [touch adapter](../firmware/main/platform/display/waveshare_29318_display.cpp) leaves the
I2C transfer timeout at its SDK default. The [station loop](../firmware/main/station/sensor_station.cpp)
has no explicit progress subscription to the task watchdog. Check delayed touch reads and a
stalled station task with HTTP still responding when evaluating `Q-NFR-006`. Neither fault
was injected in this review. `Q-NFR-011` tracks the observation window. No firmware changed.

## 2026-12-08

### Documentation and context review

- `DOC-CONTEXT-01` (`DEC-132`): reconciled live guides and project skills with implementation and
  target evidence. Archived historical SRS notes and resolved questions. Reduced always-read context
  and scoped the Markdown checker to repository documents. [Findings and validation](archive/DOC_CONTEXT_REVIEW_2026-12-08.md).

### Project build cleanup

- `TOOL-CLEAN-01` (`DEC-131`): the repository cleanup now removes complete maintained build trees,
  recognized SDK migration backups, local npm installs and generated assets. ESP-IDF's pinned
  Component Manager continues to handle managed dependencies and preserve locally modified components.
- The quick gate and disposable-directory tests verified the preview, deletion and path safeguards.
  The pinned Component Manager removed an untouched copy and refused a locally modified copy.
  The working checkout preview listed 20 targets totaling 3.34 GiB, including about 1.21 GiB of
  migration backup data. No deletion was run in that checkout.

### ESP-IDF 6.1.1 migration

- `HW-002`/`DEC-217`: the firmware manifest owns the exact SDK pin. The native wrapper and quality
  tools select its matching EIM bundle. The [dependency follow-up](audits/DEPENDENCY_REVIEW_2026-12-08.md#sdk-and-remaining-pins-follow-up)
  records official fixes, compatible Web transitive updates and Sensirion 3.2.2.
- All 14 full-gate stages and ten SDL scenarios passed. The ordinary app is 1,866,976 bytes,
  24,304 bytes more than its predecessor. The partition table and embedded Web assets matched
  the preceding release byte for byte.
- USB `app-flash` deployed the ordinary application at `0x40000`. The running build matched the local ELF.
  Settings revision 6, accepted inventory generation 1 and owner authority matched the pre-flash state.
- The broker received QoS 1 `offline` during the flash interruption. The first boot timed out waiting
  for SNTP. MQTT correctly waited for valid UTC. An additional USB reset performed no flash writes.
  On that boot SNTP succeeded at approximately 78 seconds with the same configuration. LAN mDNS, six
  operational sensors, the three active driver inputs, nine populated trend series and broker-retained
  `online` plus fresh state with UTC all passed. MQTT reported zero publication failures.
- The newer SDK logged GPIO reservation warnings when the existing panel and SD initialization
  handed preconfigured pins to their drivers. Physical display and touch acceptance remains open.

### History under read contention

- `HIST-001`/004/007: forcing the Web reader's lock previously dropped the earlier of two samples.
  The station extracts trend readings once, acquires the pinned FreeRTOS mutex without waiting,
  and retains two compact publications for ordered replay. Overflow remains separately observable.
- The regression covers a busy reader, overflow, replay across a bucket boundary, and duplicate
  suppression. The history and Web projection tests and all 14 full-gate stages passed.
  The ordinary target image is 1,822,432 bytes, 96 bytes above the preceding deployed image.

### December dependency maintenance

- [Dependency review](audits/DEPENDENCY_REVIEW_2026-12-08.md) records the Web and display updates,
  retained pins, official sources, and SDK migration boundary. Both Web batches and the display batch
  passed the full gate. Chromium covered fixtures at 320, 390 and 1,440 px. The ten SDL scenarios passed.
- The display batch produces an ordinary image of 1,842,624 bytes, a protected-storage image
  of 1,851,552 bytes and a no-sensors image of 1,764,016 bytes.

### Web status publication cadence

- `ARCH-021`: coalesce ordinary Web snapshot copies at 100 ms while preserving immediate first
  publication, withdrawal and clock rewind. All 14 stages passed. USB app-flash installed the
  1,842,672-byte image, and LAN verified the running ELF plus the existing settings and inventory.
- The minimum observed gap between distinct published generations rose from 37 ms to 100 ms under
  the same 45-request probe. The latest response age stayed within 153 ms, four history trends
  already had samples, and internal heap headroom was healthy. LAN multicast A resolution and HTTP
  over the discovered name worked with the saved Wi-Fi profile before the clean-start test.

### Clean commissioning

- The on-chip partition table matched the maintained app and project-data layout. The authorized
  bench cable erase succeeded for the 32 KiB `enenra_data` partition at `0x12000`. The app and
  bootloader were outside the erase range. USB observed a normal flash boot afterward.
- The owner joined the fresh AP from a phone, received the automatic portal, and configured owner
  authority and Wi-Fi. LAN diagnostics confirmed stored configuration revision 2, configured authority,
  DHCP connectivity, a closed AP with no captive clients, and valid SNTP time. A direct multicast A query
  matched the STA address and HTTP through the system resolver returned 200. This verifies LAN mDNS
  after handover. The [direct captive multicast retest](#captive-ap-mdns) was completed separately.
- Initial enrollment stored six devices in inventory generation 1. All six were operational and nine
  history series had samples. Before enabling MQTT the internal-heap low-water mark was 50,352 bytes
  (19.53% of total), with about 104 kB currently free and a 31,744-byte largest free block.
  MQTT reported the expected reset default of disabled and zero connections or publication failures.

### MQTT commissioning

- The owner applied MQTT settings in Web. The operation succeeded at configuration revision 4,
  shared UTC was valid, and the station opened one usable session without send failures.
- An independent subscriber received the retained `online` availability and schema-1 state.
  The next state arrived live 60 seconds later with a newer complete generation, a valid UTC
  publication timestamp, 17 metrics, and six devices. The internal-heap low-water mark with MQTT
  connected was 40,432 bytes and the largest free block was 31,744 bytes.
- The owner disabled and re-enabled MQTT through Web. The broker reported QoS 1 `offline` followed
  by QoS 1 `online`. A new subscription received the newer retained QoS 0 state and retained QoS 1
  `online`. The station kept Wi-Fi and history available and reported two established sessions and
  zero publication failures. This verifies graceful transitions. Unexpected-loss recovery and the
  broker-managed Will remain open.
- The MQTT form briefly displayed success, then cleared it when its own accepted configuration
  revision loaded. See the [subsequent fix](#dec-219-simplification).

### MQTT broker power interruption

- The owner powered down the separate broker host. A direct TCP check timed out and the station
  reported one MQTT disconnection, `fault`, and an unusable session. Automatic retries reported
  connection failure. The station stayed ready on LAN, retained history, and advanced acquisition
  timestamps for all 17 reported metrics while the broker was unavailable.
- After power restoration the station reconnected automatically without reboot or configuration changes.
  An independent broker subscription received retained QoS 1 `online` and a retained QoS 0 state
  with all 17 metrics and a valid UTC timestamp. Its generation advanced from 24,461 to 34,095,
  beyond the station generation observed while the broker was offline. The session reported
  two connections, one disconnection and zero publication failures.

### Captive AP mDNS

- The owner activated local Wi-Fi recovery and queried the station's name from a client on the
  captive AP. The query targeted multicast UDP `224.0.0.251:5353`. The responder at `192.168.4.1:5353`
  returned an authoritative IPv4 record of `192.168.4.1` in 86 ms.
- After local shutdown of the AP, LAN diagnostics confirmed connected STA, closed captive access
  and a usable MQTT session on the maintained ESP-IDF 6.1.1 application.

## 2026-12-06

### Station loop efficiency

- **Baseline (`ARCH-017`).** A temporary ESP timer probe measured stages in two 30-second
  windows after sensor warm-up. Across 2,167 passes, 293 accepted a new reading. Mean pass wall
  time was 2,920 µs, including 723 µs for evaluation, 634 µs for due drivers, 247 µs for canonical
  selection, and 185 µs for history. The samples describe one station task.
- **Rejected evaluator index.** Replacing linear metric lookup with a position table increased
  mean evaluation from 723 to 754 µs on this target. The experiment was reverted.
- **Source selection and profile metadata (`AGG-003`/006).** The aggregator finds the configured
  preference and the best eligible source in one scan. Evaluation reuses the factory-profile marker
  that is already set on reset. A host comparison matched 90,000 canonical results against the
  pre-change implementation. The focused pipeline, station model, and history suites passed.
  The repeated target run covered 2,176 passes, of which 297 accepted a new reading. Mean canonical
  selection fell from 247 to 197 µs, evaluation from 723 to 672 µs, and full pass wall time from
  2,920 to 2,831 µs. The implementation is 37 lines shorter and adds no runtime storage.
- **Ordinary image.** All 14 full-gate stages passed after removal of the measurement code.
  USB `app-flash` verified the 1,822,336-byte app at `0x40000`, down 80 bytes from the preceding
  panel build. LAN confirmed the ELF digest,
  identical settings and inventory, fresh readings from six sensors, SCD30 pressure compensation,
  history, SNTP, fresh MQTT sends, and WeatherAPI HTTP 200.

### Panel efficiency

- **Wi-Fi code font (`NET-007`).** The 40 px font now contains the ten decimal digits. The offline
  LVGL converter and the pinned LVGL source preserve all 3,148 bitmap bytes, glyph metrics, 100
  digit-pair kerning values, baseline and line height. The SDL captive setup screenshot matched the
  original byte for byte.
- **Selective Status updates (`UI-023`, `ARCH-017`).** The GUI reuses its existing label buffers and
  applies text, color and visibility changes only when needed. SDL verified zero invalidations on
  an identical view, an updated reading and the latest label after page reconstruction.
- **Physical panel comparison.** The paired USB measurements used the same eight-reading Status fixture on
  the Waveshare 29318, alternating one reading over 24 updates at the same SPI clock and buffer size.
  Submitted pixels fell from 126,776 to 5,928 per update and flush calls from 23 to 1. Median UI update
  time fell from 22.276 to 1.016 ms. Median update plus `lv_refr_now` fell from 198.849 to 11.680 ms.
  The timings end at flush submission and apply to this one-reading workload.
- **Ordinary image.** Flash attribution for the large font fell from 70,177 to 3,421 bytes. The
  application is 1,822,416 bytes, down 66,240 bytes from the previous 1,888,656. All ten SDL scenarios
  and all 14 full-gate stages passed. USB `app-flash` restored the ordinary image at `0x40000` after
  removing the measurement code. LAN verified the ELF digest, identical settings and inventory,
  fresh readings from all six sensors, BMP58x pressure compensation, SNTP, MQTT sends, and WeatherAPI HTTP 200.

### Follow-up audit of untouched subsystems

- **Weather cadence (`WTHR-008`).** A host fixture ran the current `WeatherService` with a successful
  three-hour profile. Changing only the display label cleared current data and moved the next request
  from 10,802,000 ms to 902,000 ms. Keep cached data and pacing for presentation-only edits. A refresh
  preference edit should recompute the deadline from the last successful acquisition and the provider
  restrictions. Provider, coordinates and selected key own the request identity.
- **Local inactivity (`UI-023`).** The SDL fixture advanced the clock by 60,001 ms with a pending
  Wi-Fi setup command. The primary panel returned to Status before receiving the result. The target
  touch path also uses event-driven reads, so a held pointer can outlast the same timer without
  another activity sample. Gate the timeout on touch state and open confirmations or pending actions.
  Retain the normal idle return for read-only pages. Held touch on the panel remains unverified.
- **MQTT latest-only handoff (`ARCH-028`, `MQTT-006`/`008`).** The pinned SDK stores QoS-0 messages when
  `store` is set. A harness using the production `publish_pending()` body and a stalled mock SDK queued
  two generations and emitted two `state_published` events before sending either. The current diagnostic
  timestamp reflects SDK acceptance. Assess direct QoS-0 publication on the existing CPU0 owner worker
  to remove the second state queue. Preserve separate availability and Last Will handling. Broker-side
  delivery under backpressure remains unverified.
- **Small removals.** SCD30 and SCD4x duplicate pressure-input validation, freshness and encoded-value
  comparison. Share the common checks and retain each device's bounds and command schedule. The primary
  Status GUI writes 36 points per visible chart on each changed view, even when only a numeric reading
  changed. Diff trend content at the existing update boundary and measure panel invalidation before any
  layout change. The optional SSD1306 remains in `ARCH-003` and `UI-036` and has its own build coverage.
- **Documentation.** Updated the implemented architecture, read-only panel configuration boundary,
  supported weather flows, split network and SNTP diagnostics, MQTT queue semantics, source map, and
  reference evidence. Nine focused CTest tests and the active documentation link and budget checks passed.

### Follow-up audit remediation

- **Weather (`WTHR-008`).** Label and zone edits preserve cached and in-flight data. Interval edits
  recompute the successful deadline from the last acquisition, with the existing provider floor.
  Host fixtures covered relabeling, reconnect, interval changes during a request, and retry backoff.
- **Panel (`UI-023`, `ARCH-017`).** LVGL pointer state and open confirmations or pending actions
  postpone the idle return. The GUI reuses the previous projection to skip unchanged chart series.
  Ten SDL smokes passed, including held touch, confirmation, pending Wi-Fi, untouched chart points
  during numeric updates, changed points, reappearance and page rebuild.
- **MQTT (`MQTT-006`).** The existing CPU0 owner worker sends state directly with pinned ESP-MQTT
  1.1.0, retained at QoS 0. The SDK outbox retains the QoS 1 availability path. The native telemetry
  suite and a transport stub exercised local handoff, send order, failure and stale-generation handling.
- **Pressure (`DRV-037`).** SCD30 and SCD4x share descriptor-based eligibility and unchanged-value
  handling. The pinned manufacturer command and completion delay remain driver-owned. Both driver
  suites and the common Sensirion suite passed. SCD30 accepted 1300 hPa and SCD4x rejected it.
- **Gate and deployment.** `./tools/check.sh full --metrics` passed 14 stages, including 39 CTest
  tests in both host modes, Clang-Tidy, reproducible Web assets and the target profile gate. USB
  `app-flash` wrote and verified the 1,888,656-byte application at `0x40000`. LAN reads verified identical
  settings revision 26 and six accepted identities at inventory generation 2. All six sensors became
  operational with current readings after warm-up. SCD30 applied canonical BMP58x pressure, SNTP set UTC,
  and MQTT sent new generations. The CPU0 priority-4 MQTT worker retained at least 2996 of 6144 stack bytes.
  After two boot-time timeouts, the scheduled third WeatherAPI request produced fresh data at 426 seconds
  and set the next deadline 900,000 ms later. The installed Status HTML, JavaScript and CSS returned HTTP 200.
  Touch and chart behavior were exercised in SDL. On-device MQTT evidence covers successful QoS 0 sends.

### Architecture and simplification batch

- **Architecture audit and snapshot delivery.** The controlled-rescan contract and maintenance diagnostics could
  lose a publication when the station lock was busy. The station now retries the latest inventory and maintenance
  snapshots and withdraws paused acquisition as a group. The browser shares publication ordering across bulk and
  operation reads. With forced lock contention in a host harness, production publication bodies retained their
  pending state and delivered it after release. Chromium at 1280×900 and 390×844 kept the proposal visible after
  a delayed older bulk response and submitted one intercepted POST. All 14 repository stages passed. Compressed
  Web assets are 100,238 bytes. Forced contention and changed topology were fixture checks.
- **Profile evidence inputs.** The previous driver/OLED fingerprint ignored changes to `dependencies.lock` in
  a fixture with the exact script logic. Both target profile gates now hash shared component inputs through
  one tool. A host test verifies invalidation on either lockfile or component manifest changes. Both gates
  rebuilt their profiles and a subsequent full run reused the verified exclusion evidence.
- **Configured sensor composition.** A compile-time provider table now owns registration, available families,
  and full discovery. A host probe compiled the production table and confirmed the previous registration and
  discovery orders with all families, the shared-address subset, and an empty profile. The integration guide
  now reflects the implemented Web rescan controls and the station's responsibility for topology changes.
- **Mutation handoff.** Five command types share reservation, request IDs, receipt release, cancellation and
  consumption. Six HTTP handler families share request validation and the plaintext receive scope. Existing
  host checks passed for typed admission, execution and observer results.
- **Core binary and evaluator reuse.** Configuration and inventory share bounded little-endian cursors. A host
  comparison against the previous source produced identical fixture bytes, including cleared storage tails.
  CO₂, particulate and formaldehyde reuse the same increasing-band classification. Averaging spans and recovery
  thresholds retain their per-factor policy.
- **Web transport and contributor guidance.** Six browser mutation methods share one HTTP-error type with
  endpoint wording and retry metadata. The regression distinguishes a refusal from a lost connection. The
  bounded HTTP intake passed method, header length, body length, partial receive and cleanup fixtures. The
  Web QA skill now requires releasing an older response after the newer state becomes visible.
- **Inventory verification recovery.** An unreadable post-write verification previously left acquisition
  paused with a proposal whose authoritative generation was unavailable. The control now restarts without
  replay and the browser observes the resulting authority. A host test injected the read failure after a
  successful write and recovered the new generation. Chromium verified an unchanged generation after a
  known write failure, a newly confirmed generation after restart, and storage unavailable after restart.
  Each flow issued one intercepted acceptance request.
- **Combined verification and deployment.** The final 14-stage gate passed, including 39 CTest tests,
  sanitizers, Clang-Tidy, reproducible Web assets and the target profiles. Implementation and tooling are
  401 lines shorter, excluding tests and documentation. Ordinary USB `app-flash` installed the 1,888,080-byte
  image. LAN verified the ELF digest, identical
  settings and accepted identities (revision 26, inventory generation 2), and the tested Web bundle. All six
  sensors were operational after warm-up, the station model advanced, maintenance diagnostics were ready,
  SNTP acquired UTC, MQTT published, and WeatherAPI returned HTTP 200. Live mutation guard responses were
  403, 400, 413 and 400 for an invalid request marker, malformed time body, oversized time body and malformed
  settings body. No live rescan, NVS fault injection or configuration write was needed for that smoke.

- **Bounded Web observation and route ownership.** The active plan covers one command observer,
  shared visibility scheduling, and target HTTP read, mutation and publication units. The coding
  standard now gives the rules for adding future commands and polls. The Web build checks repeated
  active results, correlation, teardown and visibility with a deterministic clock.
  Chromium verified bounded manual time and maintenance, cancelled configuration observation on
  navigation, Wi-Fi and inventory receipt recovery, and startup HTTP 304 polling. All 14 repository
  stages passed. Compressed Web assets are 100,237 bytes and the ordinary app is 1,891,056 bytes.
  USB deployment verified the ELF digest.
  The served JavaScript matched the tested build. All 21 JSON reads matched the baseline response
  field sets and cache headers, including configuration HTTP 304. All four compressed assets loaded.
  Settings revision 26 and inventory generation 2 survived startup. All six sensors were operational,
  maintenance capabilities matched, SNTP acquired UTC, MQTT published fresh data, and WeatherAPI
  returned HTTP 200 during the smoke. Browser mutation scenarios used intercepted API responses.

- **Operation ownership refactor.** Browser network and inventory operations share receipt handling,
  monotonic deadlines, and single submission. The ESP-IDF Web adapter shares receipt delivery and
  mailbox settlement across five mutation routes. Station maintenance owns admission, progress,
  its capability snapshot, and events. Chromium fixtures covered Wi-Fi acceptance, failed and lost
  responses, bounded observation, captive setup, inventory rescan proposal retention, and recovery
  via the authoritative generation. All 14 repository stages passed. Compressed Web assets are
  100,103 bytes (119 bytes above the deployed baseline), and the ordinary app is 1,890,624 bytes
  (272 bytes above the baseline).
- **Refactor deployment.** USB `app-flash` verified the running ELF digest on LAN and mDNS. The served
  JavaScript matched the browser-tested build. The station kept settings revision 26 and inventory
  generation 2. All six sensors became operational, history populated, SNTP acquired UTC, and MQTT
  published fresh data. The live maintenance capability list matched the baseline. The live test
  read maintenance diagnostics; mutation coverage came from the host tests and Chromium fixtures.
  WeatherAPI reported `tls_failed` before an HTTP response.

- **Audit remediation.** The scope covers all unresolved findings from both audits. The plan
  records the execution order, combined owner review of any unresolved questions and app-flash gate.
- **Implementation and regression checks.** Late NVS writes now expose uncertain persistence and
  deny credential authority until reload. Manual time and maintenance keep their result until
  published. The browser bounds network and inventory observation with monotonic time and keeps
  the health startup cadence across HTTP 304. Trend history tracks per-metric occupancy through
  rollover and refreshes the catalogue when a reading appears or disappears. Weather preserves
  refresh pacing across dependency loss and keeps its cache through zone edits. Initial SNTP
  diagnostics time out after 60 seconds with usable station IP, while the SDK continues retrying.
  Diagnostics reads acquisition rows through its overview. All 14 repository stages passed.
  Chromium fixtures passed for HTTP 503 and active-operation deadlines, backward wall-clock changes,
  startup HTTP 304 and retained pressure. Host tests modeled the documented late NVS write outcome.
- **USB deployment.** `app-flash` verified the application at offset `0x40000`. The running ELF matched the local build over LAN and mDNS.
  Settings revision 26 and inventory generation 2 were preserved. All six accepted sensors became
  operational after startup. The station returned fresh readings and populated history, acquired UTC
  from SNTP and published an MQTT generation. In a 13-second dual-page Chromium run, Diagnostics made
  zero station reads and one 9,757-byte overview read. Status made 11 station reads.
  WeatherAPI reported `timeout` without an HTTP status before and after the flash. The weather
  scheduling regression passed with a host provider fixture. Flash fault injection and a forced SNTP
  outage were outside this target smoke.

## 2026-12-05

- **Mobile Status.** On phones, reading tooltips accumulated after taps. `WEB-STATUS-HINT-DISMISS-01` added outside-tap dismissal to the application handler.
  The full gate passed before USB deployment, and live Chromium confirmed touch and keyboard behavior.
  [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#reading-tooltip-touch-dismissal).

## 2026-12-04

- **Display.** The owner confirmed the Devices affordances and completed the phone Wi-Fi setup check.
  Physical display acceptance stays deferred while Web work proceeds.
  [Display evidence](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery).
- **Web deployed.** The request covered temperature and pressure trends. The implementation also added
  the current pressure value to Microclimate and recorded it in `DEC-210`. The expanded scope was
  identified during owner review. `WEB-TREND-QUALITY-01` verified shared 3- and 24-hour styles and a
  synthetic full-day dataset. The USB flash preserved configuration and inventory, and six sensors
  passed a short target check. [Deployment](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#shared-24-hour-trend-styling).
- **Web review.** Pressure was under review. Readings were misaligned and tooltips blended into the card.
- **Web deployed.** `WEB-STATUS-ALIGN-01` aligned readings and anchored tooltips to icons and chart points.
  The full gate passed, and the station served matching assets. Live browser checks confirmed both
  changes. [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#summary-alignment-and-anchored-tooltips).
- **Context routing.** `CONTEXT-ROUTING-01` documented request lookup and record ownership, replacing stale
  memory snapshots with topic links. Walked the pressure, tooltip, and build routes. The context audit
  and quick gate passed. [Request routing](../AGENTS.md#request-and-context-routing).
- **Web scope correction.** The review identified uneven card heights and extra accordion icons. `WEB-STATUS-SCOPE-01` restored temperature and humidity in compact Microclimate, kept
  pressure in 24-hour history, and removed metric artwork from the row headers. The full gate passed
  before USB deployment and LAN checks passed on the new image.
  [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#compact-microclimate-and-plain-history-rows).
- **Web deployed.** Group headings can include artwork. `WEB-GROUP-ICONS-01` moved the
  existing icons to Gases, Particles and Microclimate and kept reading quality hints. The full gate
  and LAN checks passed. [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#icon-placement-in-the-web-status-summary).
