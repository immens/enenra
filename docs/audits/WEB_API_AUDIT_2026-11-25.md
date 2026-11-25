# Web API coherence and responsiveness audit

The private HTTP API and the bundled client ship together. LAN and captive access use the same
handlers. The maintained service has one synchronous HTTP task, up to six browser connections,
state-changing request serialization, and fixed-size snapshots and streaming buffers.
See [Web API](../WEB_API.md) and [architecture](../ARCHITECTURE.md).

## What causes the delay

| Surface | Current contract | Consequence |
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
criteria. Target measurements are pending.
