# Web API coherence and responsiveness audit

The private HTTP API and the bundled client ship together. LAN and captive access use the same
handlers. The maintained service has one synchronous HTTP task, up to six browser connections,
state-changing request serialization, and fixed-size snapshots and streaming buffers.
See [Web API](../WEB_API.md) and [architecture](../ARCHITECTURE.md).

## Baseline bottlenecks

| Surface | Baseline contract | Consequence |
|---|---|---|
| Status | One independent current-model poll at up to 1 Hz with a validator. Health and weather have slower independent polls. History waits for a complete model and exports a bounded selected series. | The current model appears before optional data. Status and weather requests continue while the visible client is on Settings or Diagnostics. The screen does not need faster current-model polling. |
| Settings | Configuration, current time and time-zone catalogue have separate reads. Owner authorization comes from system health. Writes use distinct receipts, diagnostic observers and retry behavior. | Time may appear before configuration. Failed initial Settings reads have different recovery paths. The user must infer the distinction between an HTTP receipt, station admission, application, and any subsequent reconnect. |
| Diagnostics | Page entry runs eleven sequential reads, including weather and ten diagnostics routes. Most cards receive results after the last read. A manual refresh also refreshes system health. | Socket use is bounded per client, but latency accumulates across requests. A slow early response delays even independent cards with available data. A navigation change stops the sequence after the current read returns. |
| History and mutations | History streams bounded chunks. A password-protected write may include synchronous verification. The HTTP task owns shared request scratch storage. | Reducing browser request count alone cannot remove contention inside the single HTTP task. Server concurrency would require separate evidence and bounded scratch ownership. |

The live station model is coherent within one generation. Diagnostic and configuration routes own
their own clocks, revisions, availability, and locks. Combining them in JSON would give one delivery
boundary. Coherent capture across owners requires explicit sampling semantics. Command status is
caller-correlated in several flows, but observer scope and survival across restart differ. Inventory
reconciliation already uses the authoritative generation where the volatile observer disappears.

## Chromium baseline

Two concurrent local fixture clients used the production bundle at 1280 and 390 px. The fixture
returned small synthetic payloads and normally waited 80 ms per request. It preserved the client
request ordering and returned prompt errors on unpopulated routes. One client received an additional
1,000 ms platform delay. This measures client orchestration. It has no station socket, CPU, authentication,
radio, or real payload cost.

| Flow | Result |
|---|---|
| Status, navigation start to Live | 328 ms at 1280 px and 304 ms at 390 px. The initial paths were station, weather, system health and history. The fixture had no selected history series. |
| Diagnostics, click to enabled maintenance view | 1,457 ms with the default delay and 2,404 ms with the delayed platform reply. Eleven page reads delivered 750 synthetic JSON body bytes in each run, excluding background reads and HTTP framing. |
| Settings | The initial reads were configuration, current time and time-zone catalogue. A browser civil-clock jump of one hour preserved the station projection while a subsequent time command carried the changed browser UTC. |
| Two clients | The fixture observed a peak of six overlapping intercepted API requests, including background polls. This concurrency is a browser observation. Measure actual occupied sockets on the station. |

## Initial station baseline

The previously installed ordinary firmware served Chromium over LAN by direct IPv4. Six sensors
were operational. Storage and configuration were healthy, UTC valid, MQTT connected without
publication failures, and weather fresh. Captive access was inactive. The platform reported
105,439 free and 40,472 historical minimum internal heap bytes before the browser run.

| Clients | Width | Navigation to Live | Diagnostics click to maintenance controls |
|---|---:|---:|---:|
| One | 1280 px | 797 ms | 1,359 ms |
| One | 390 px | 1,964 ms | 851 ms |
| Two, opening together | 1280 px | 2,436 ms | 3,357 ms |
| Two, opening together | 390 px | 1,904 ms | 1,326 ms |

These are four observations from a single host. Diagnostics itself transferred approximately 29.2 kB
of encoded body over eleven HTTP 200 reads each time, excluding unrelated background polls.
Event history alone accounted for 10.8 kB. In the slow paired run the driver-input response took
1,622 ms for 1.7 kB, so body size alone does not explain the delay. No browser exception was observed.
These controls were observed without submitting commands.

After the application-only upgrade the same LAN observations were repeated on the 1,805,424-byte
ordinary reliability image. Navigation to Live took 840–1,902 ms with one client and 2,173–2,737 ms
with two. Diagnostics click to maintenance controls took 893–1,840 ms with one and 1,889–2,001 ms
with two. The eleven page reads still transferred approximately 29.2 kB. All four runs reached the
controls with no browser exception. The sample size and different boot and network conditions
support a workload baseline for future paired measurements. The samples cannot isolate a speed
change from the reliability patch.

On the captive bench image, a phone displayed Diagnostics over the AP while Chromium on LAN
reached Live in 1,261 ms and the maintenance controls in 1,375 ms. The LAN diagnostics pass
transferred 29,161 body bytes in eleven reads. The phone's display was confirmed by the operator.
Its exact timing and the number of occupied sockets were unavailable.

## Options and migration

1. **Improve delivery on the current routes.** Publish each completed card immediately, cancel
   page-scoped requests on exit, and pause or reuse background reads according to the visible surface.
   Keep at most one diagnostics request in flight per client until contention is measured. This reduces
   waits after a response and prevents stale reads after navigation. It leaves the eleven-request
   dependency chain and the different mutation contracts.
2. **Revise the private contract in small slices.** Make one compact diagnostics overview the first read.
   Give each subsection an availability and capture marker. Reuse its bounded snapshot projections.
   Keep detailed platform, events, inventory and streamed history on demand. Prototype one shared
   command receipt and observer lifecycle on a representative operation. Define admission, applied,
   failure, and unknown-after-restart semantics before expanding it. Preserve per-transaction owner
   confirmation, write-only secrets, bounded observers and the inventory/network reconciliation rules.
3. **Change the HTTP runtime only if target profiling warrants it.** ESP-IDF asynchronous handlers or a
   different transport would change request lifetime, memory ownership and client backpressure. Profile
   long history reads and password-confirmed writes alongside a second client before deciding.

Start with option 1 and measure it against the current bundle on the same station. Prototype option 2
if the initial diagnostics round trips or the operation lifecycle still dominate. Migrate one route
group and its bundled consumer together. Compare time to first useful data and full diagnostics,
request and response bytes, time from command to visible acknowledgement, disconnect recovery,
internal heap and stack reserves, and station loop timing. Use the same credentials/policy, data set,
and measurements per scenario. Cover LAN, captive access, simultaneous clients, MQTT/weather activity
and degraded reads. The existing `NET-008`, `WEB-006`, `SEC-006` and `NFR-009` bounds remain acceptance
criteria. The station observations are above.

## Progressive diagnostics

The first slice uses the existing routes. Diagnostics applies each response when it arrives,
reading assessment, maintenance, network and MQTT before detailed resource and event data.
It cancels a page-owned read on exit and shares the existing weather poll. Explicit Refresh still
requests fresh weather and health. The sequential diagnostics pass has ten reads.

Chromium fixtures at 390 and 1280 px showed enabled maintenance controls while the final event
request was held. Leaving Diagnostics aborted that request. Re-entry and explicit refresh worked,
and entering the page made no additional weather request. The deterministic Web bundle passed
with 92,975 embedded bytes.

`./tools/check.sh full --metrics` passed all 14 stages. The 1,805,296-byte ordinary image
was flashed application-only and verified against the running ELF digest. Configuration and
inventory stayed at generations 24 and 2. Wi-Fi, UTC, MQTT and weather were ready before the
LAN repeat. Four Chromium observations used the same widths and navigation sequence as before.
After the configured SCD30 warm-up, all six sensors were operational with zero acquisition errors.

| Clients | Width | Maintenance controls before | Maintenance controls after | All diagnostics after |
|---|---:|---:|---:|---:|
| One | 1280 px | 893 ms | 162 ms | 948 ms |
| One | 390 px | 1,840 ms | 238 ms | 1,025 ms |
| Two, opening together | 1280 px | 2,001 ms | 320 ms | 1,099 ms |
| Two, opening together | 390 px | 1,889 ms | 330 ms | 2,120 ms |

All ten page reads returned HTTP 200 on each pass. The page pass transferred about 23.3 kB,
excluding the independent weather and health polls. Retained event payloads can vary across
boots, so the byte difference does not measure a stable API compression ratio. No browser
exception occurred. A compact overview remains the next contract slice for reducing total
round trips and allocating the heavier reads to detail views.

## Compact overview

The overview reuses ESP-IDF 6.0.3 HTTPD chunking and the six existing encoders. The assessed
Espressif Registry cJSON 1.7.19~2 owns an allocated tree and would duplicate these projections.
The Web handler keeps the existing request copies and releases all locks ahead of streaming.

Host tests verified partial availability, startup, bounded chunks and a failing sink. Chromium
at 390 and 1280 px verified a partial overview, no detail requests on entry, cancellation when
details close, re-entry and refresh. The full 14-stage gate passed. The 1,806,784-byte ordinary
application was installed and the running digest matched, with generations 24/2 preserved.

On the station each of four Chromium passes requested one overview of 6,376–6,377 bytes before
opening details. The maintenance panel appeared in 240–469 ms with one client and 177–217 ms with
two. Opening details fetched four existing routes in 333–867 ms. All overview and detail reads succeeded,
fit the viewport and had no browser exception. Previously the initial diagnostics pass made ten
requests and transferred about 23.3 kB. The distinction is the default view's request and byte count.
The earlier maintenance-first timings remain the baseline for perceived latency.

The Web task retained 2,336 of 6,144 stack bytes at its minimum after the browser passes.
At steady-state sampling the station loop reported a 9.936 ms maximum wall-time pass and
12 ms maximum lateness in the latest 30-second window. Historical minimum internal heap was
41,896 bytes. This short run does not replace the target resource and soak sign-off.

## Shared command observation

The browser uses one receipt and observation implementation for manual UTC and sensor
maintenance. Submission times out after three seconds. Observation then correlates the
client identifier and the station identifier when known. A matching active operation remains
observable, while a missing result becomes explicit after the bounded wait. The client sends
each command once and stops observation on leaving the view. Domain commands, owner password
confirmation, firmware handlers and the observer schemas retain their existing ownership.

Chromium fixtures at 390 and 1280 px covered a lost receipt with a valid terminal observer,
HTTP authorization rejection, an unregistered maintenance command, matching active maintenance
beyond its registration timeout and observer cancellation on navigation.

The shared-command build passed all 14 stages of `./tools/check.sh full --metrics`. The
1,807,072-byte ordinary image was installed application-only and verified against the running
ELF. Configuration and inventory stayed at generations 24 and 2. Wi-Fi, UTC, MQTT and weather
are ready. The owner submitted one authenticated SPS30 fan cleaning in Diagnostics. The browser
reported execution and then a fresh particle sample. The station observer reported request 1,
`succeeded`, result `ok`, and 10.010 seconds from start to completion. The sensor became serviceable
again. All six sensors were operational with zero acquisition errors. Configuration and inventory
remained at 24/2, MQTT stayed connected without publication failures, and weather stayed fresh.

The owner reported an initial incorrect password followed by successful manual synchronization.
The station observed one admitted request, from `queued` to `succeeded/applied`. UTC became valid
with source `manual`. Configuration and inventory stayed at 24/2, MQTT stayed connected with zero
publication failures, all six sensors were operational, and weather stayed fresh.

## Settings reads

The initial Settings view reads configuration and the wall clock. It fetches the complete IANA
catalogue when the user requests it and reuses the result for the life of the app. A failed
configuration or wall-clock read offers a retry without leaving Settings. Leaving the view aborts
its pending reads. The firmware schema and validation remain the same.

Chromium fixtures at 390 and 1280 px verified recovery from HTTP 503 for configuration, time
and catalogue, cancellation on navigation, cache reuse, and preservation of the accepted zone.
Before the change both widths read three Settings routes and received 17,794 response bytes upon
entry, including the 10,337-byte catalogue.

The full 14-stage gate passed. The 1,807,328-byte ordinary image was installed application-only
and verified against the running digest. On both viewports Settings loaded two initial responses
totalling 7,450 bytes. Load time zones fetched the 10,337-byte catalogue once. Re-entering Settings
reused the loaded list, and neither viewport had layout overflow or browser exceptions.
After warm-up all six sensors were operational with zero acquisition errors. MQTT was connected
without publication failures, weather was fresh with HTTP 200, and generations remained 24/2.

## Settings receipts and target contention

Configuration, network and inventory share receipt validation with manual UTC and maintenance
(`WEB-002`, `WEB-007`, `NET-010`).
Ordinary configuration uses a monotonic 12-second observation window. Network persists the receipt
across navigation and radio changes. Inventory still verifies authoritative state after a station reset.
Chromium fixtures at 390 and 1280 px passed malformed receipt recovery, a browser clock step in either
direction, observation after a Wi-Fi page reload, and inventory recovery after observer reset.
The command was submitted once per trial. Host-side receipt checks covered invalid identifiers,
typed rejections, timeout and cancellation.

On ESP32-S3, a temporary test build enabled captive and LAN access concurrently and seeded 288 volatile
five-minute CO₂ buckets. The LAN client performed 12 single reads and 12 paired reads. Each paired
station request began after the first history headers and before history completed. The 43,457-byte
history read took 909 ms median (582–1,293 ms). Station reads took 217 ms median (149–471 ms) alone
and 949 ms median (621–1,371 ms) alongside history. Internal heap stayed above its existing boot
low-water mark of 41,316 bytes. The Web task had 2,316 bytes of its 6,144-byte stack unused at low water.

The owner used the captive portal with the configured device password while a LAN client read current
station data at 1 Hz. The device applied Bright → Normal and then restored Bright, recording revisions
24 → 25 → 26. The inventory stayed at generation 2. LAN status requests took 620 and 680 ms around the
two observed commits and returned `ready`. These samples cover coexistence of the write and LAN polling;
the credential-verification phase was not separately timed.

## Bounded history send batching

ESP-IDF v6.0.3 `httpd_resp_send_chunk` sends the length, payload and delimiter separately. The target
adapter now groups encoded fragments using one fixed 1 KiB PSRAM buffer owned by the synchronous HTTP
task. A second run used the same 12-pair procedure, station, firmware profile and 288 synthetic buckets,
with UTC, MQTT and weather ready and no captive client associated during either history run.

| Total response time | Original median (min–max), ms | Batched median (min–max), ms |
|---|---:|---:|
| Station alone | 217 (149–471) | 176 (124–319) |
| History, 43,457 bytes | 909 (582–1,293) | 462 (308–529) |
| Station alongside history | 949 (621–1,371) | 351 (315–554) |

All 12 pairs overlapped in both runs. The decoded series SHA-256 matched. The target returned `304`
for the matching validator and stayed responsive after the client disconnected mid-history. The batched
run ended with 95,095 bytes free in internal heap (37.3%). Its boot low-water mark stayed at 41,368 bytes.
The Web stack retained 2,212 of 6,144 bytes (36.0%). This supports retaining the ESP-IDF HTTP service for
the measured workload. Serialized handlers can still delay another request. The controlled comparison
covers two clients and one full history series. Final assembly and long-duration verification remain separate.

The final ordinary build passed all 14 stages of `./tools/check.sh full --metrics`.
The 1,807,376-byte application was restored and identified by the matching running ELF digest.
Chromium at 390 and 1280 px loaded the live Diagnostics overview and displayed Bright in Settings
without horizontal overflow or page exceptions.
The final smoke read confirmed all six sensors operational with zero acquisition errors, SNTP valid,
MQTT connected, fresh weather, and the captive AP disabled. The history ring was reading actual samples
again. The last saved preferences and inventory generations were 26 and 2, respectively.

## Shared Status and overview send buffer

`WEB-RESPONSE-BATCH-01` reuses history's 1 KiB PSRAM send buffer for station and diagnostics
overview. The pinned ESP-IDF synchronous server handles one request at a time; it sends a frame
length, payload and delimiter for each nonempty chunk. The copy and ETag checks still precede
body streaming and a matching validator still returns 304 without a body.

An ASan/UBSan host harness ran the target adapter's buffering code against a recording sink.
The same 6,400-byte body went from 25 to 7 data chunks. An 11,083-byte body went from 44 to 11.
The received bytes matched; a failed write propagated and the next request reused the buffer
without retained bytes. All eight quick-gate stages passed. These are send counts, not measured
target latency. LAN and USB were unavailable.

### LAN measurement after ordinary app deployment

Both runs used the same station and LAN path shortly after boot. Each row has three samples. The
history read in the paired workload contained one bucket in both runs.

| Workload | Body chunks before → after | Median elapsed before → after |
|---|---:|---:|
| Station, approximately 9.0 kB | 36 → 9 | 203 → 80 ms |
| Diagnostics overview, approximately 6.4 kB | 35 → 7 | 324 → 70 ms |
| Station with an adjacent history read | 36 → 9 | 243 → 65 ms |

These observations verify the expected reduction in chunked sends. The brief runs do not establish
sustained latency or performance with a full history ring. Live Chromium at 390 px requested the
full series only after disclosure and issued zero `/api/station` reads during 3.3 seconds on Settings.
The deployed station tag included its boot ID. Eight immediate conditional pairs returned changed
generations with 200; history returned 304 for an unchanged validator.

## Live Diagnostics overview

`WEB-DIAGNOSTICS-LIVE-01` removes the page-wide Refresh action. While visible, Diagnostics reads one
overview every ten seconds and shows the browser receipt time. Transport failures preserve the last
snapshot and retry with up to 30 seconds between attempts. Platform uptime is shown with its on-demand
snapshot. Detailed diagnostics reads its four routes on disclosure or Reload details (`WEB-001`, `WEB-004`,
`WEB-006`). Target API payloads and acquisition cadence are unchanged.

Chromium at 390 and 1280 px exercised captive/LAN fixtures, an MQTT transition without a click, a failed
read retaining the previous values and timestamp, suspension while hidden, resumption without an overlapping
overview read, and isolated detail reload. All 14 repository checks passed. The ordinary 1,807,616-byte
app was flashed and matched the live ELF digest. Compressed JavaScript increased by 251 bytes.

In two independent Chromium clients on the station, successive overview requests began 10.17–10.28
seconds apart. Four 6.4 kB overview responses took 211 ms median and 276 ms maximum. The companion
Status client delivered all reads: 226 ms median in the seven-read baseline and 239 ms median across
26 reads with Diagnostics open (302 and 752 ms maximum). The run ended with one disclosure and one
manual reload, four sequential detail reads each. The timing is a short LAN smoke with normal services
running. Browser failure and captive states were exercised with fixtures.
