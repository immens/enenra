# Connected audit corrections

Status: implemented, checked and flashed; the bounded heap correction and broker loss/reconnect target cycle pass.
This is evidence, not product authority.

## MQTT isolation (`MQTT-FAULT-ISOLATION-01`)

Official registry ESP-MQTT 1.1.0 and exact pinned sources were reviewed before implementation (`adapt`).
Its enqueue/stop/destroy calls take client locks; calling them from the station is not nonblocking.
Native static FreeRTOS ownership/mailboxes are used; SDK-lock removal or a replacement MQTT parser is rejected.

The station retains model selection, JSON encoding, cadence and retry policy. A static CPU0/priority-4 owner
with a 6,144-byte stack alone invokes the SDK. Latest control supersedes old generations; one extra 12 KiB
PSRAM transport buffer remains immutable during SDK handoff. There is no queued snapshot history. Events from
an old session are discarded; diagnostics advance only after transport enqueue completion, not worker acceptance.
QoS-0 enqueue completion still cannot prove subscriber delivery.

Graceful teardown waits up to five seconds for the matching offline QoS-1 PUBACK outside the station. If not
acknowledged, a native MQTT custom event closes the transport on its owning MQTT task before stop sends
DISCONNECT, preserving broker Will behavior. An SDK stall delays only the owner; teardown retains ownership
and retries instead of destroying a live transport from another task. Actual broker Will timing is broker-owned.

Focused host tests and target compilation pass. The final target cycle below covers ordinary broker loss/reconnect;
delayed CONNACK/PUBACK, full outbox and broker-observed Will fallback remain deterministic fixture work.

## Weather transport (`CONNECTED-FAULT-ISOLATION-01`)

ESP-IDF 6.0.3 `esp_http_client` was rejected specifically for this bounded loop: both perform and header-fetch
may loop while bytes arrive; event callback returns do not abort parsing and cancel_request reconnects. Native
`esp_tls` nonblocking steps and bundled `http_parser` are used instead, not a project HTTP/TLS parser. The same
worker/mailboxes/payload remain, with a 256-byte receive buffer and fixed parser/header state. Each step and
the success boundary check cancellation and the 15-second deadline. Headers are capped and body overflow aborts
without draining; synchronous DNS remains an explicitly documented worker-only limitation.

Host integration against the exact SDK parser passes fragmented/chunked/fixed/close-delimited responses,
overflow, incomplete framing and bounded Retry-After. Ordinary target compilation passes. HTTPS and transport
failure recovery remain target acceptance, not inferred from parser tests.

## HTTP and browser (`WEB-REQUEST-BOUNDS-01`, `WEB-HOST-BOUNDARY-01`, `WEB-POLL-RECOVERY-01`)

Native ESP-IDF 6.0.3 server open/close/recv/send hooks are adapted with six static session records and a
five-second header/body/response budget. Registry wrappers were considered; no official replacement supplied
this budget, and a filesystem/lifecycle wrapper cannot change per-read timing. No server/task/parser replacement.
All registered routes pass one dispatcher; rejected unread bodies return failure to close rather than drain.
Host checks use the actual receiving interface plus the configured device name, not request Origin as evidence
of ownership. Captive navigation redirects to the canonical receiving address. Pure authority checks and the
actual target transport adapter (native host sockets, deterministic clock, narrow SDK-hook shim) have regressions.

Every browser API read shares a ten-second abort deadline through JSON body consumption. Existing visibility,
non-overlap, retry, and sequential diagnostics flows remain; healthy reads are not cancelled on tab visibility.
Public read-function tests cover stalled headers/body, recovery, 304 and explicit cancellation. The maintained
Web check includes these tests and reproducible double-build assets; no dependency or styling framework change.

## Clock (`TIME-SYNC-OBSERVATION-01`)

Synchronization identity includes source, UTC and monotonic observation time. A later same-UTC synchronization
reanchors; an exact repeated observation remains idempotent. Manual and SNTP public behavior has focused tests.
Failure-status coalescing is unchanged; there is no persistent clock history or calibration.

## Target-discovered corrections

First target acceptance exposed the SDK's IPv4-mapped IPv6 socket representation. The private authority
adapter now normalizes mapped addresses while rejecting unrelated/native IPv6 authorities. A real dual-stack
loopback regression was added; sandboxed hosts need permission for that local bind, not a fixed port workaround.
Progressing incomplete headers close at about five seconds; an oversized body rejected after its first byte
closes without draining. Normal LAN and outgoing Weather HTTPS succeed on the corrected image.

The corrected image also exposed a 51,696-byte internal-heap minimum (19.6% reserve) during connected startup,
below `NFR-009`. Exact 6.0.3 Kconfig/native mbedTLS buffer support was assessed before enabling
`MBEDTLS_DYNAMIC_BUFFER`: SDK-owned consumed RX/TX record storage can be freed between records. Standard
record sizes, internal allocation and certificate verification remain unchanged. Theoretical simultaneous
record-storage reduction is bounded by roughly 20 KiB. Two observed boots with the SDK option retained minima
of 66,804 and 75,516 bytes (25.3% and 28.6% of 263,883 bytes respectively); timing/concurrency affect the peak.
The smallest measured margin above the acceptance threshold is narrow. Do not infer that a small firmware
image guarantees adequate runtime heap or extrapolate these boots to enabled MQTT concurrency.

## Completed batch checks

- Final `./tools/check.sh full`: clean normal/sanitized host gates (35 executables), formatting, static analysis
  (101 production files), embedded/context/tooling policy, protected storage, deterministic Web assets and fresh
  ordinary/no-sensors builds all pass. Context audit: no exact duplicate prose; budgets and local links pass.
  Semantic review updated the stale Weather component assessment; historical decisions remain historical.
- Final images: ordinary 1,398,272 bytes; protected storage 1,407,040; no sensors 1,296,464. Ordinary delta from
  the pre-batch 6.0.2 reference is +2,384 bytes. Embedded Web assets remain 73,112 bytes.
- Ordinary image was flashed without NVS erase and reports SDK 6.0.3 / ELF digest.
- Canonical LAN API succeeds; foreign Host API is rejected. A progressing incomplete header closes in 5.02 s.
  A declared oversized body with no first byte closes in 5.17 s (native parser still owns the request);
  with one byte it is rejected in 0.07 s without draining the declared remainder. Healthy API reads recover.
- Normal Open-Meteo HTTPS succeeds with HTTP 200, SNTP synchronizes, accepted inventory is preserved and sensor
  publication continues. Final-image Web/station/Weather/MQTT-owner stack minima after startup are respectively
  2,616/5,232/2,564/3,980 bytes; the MQTT owner is idle because MQTT is disabled.
  At 261 seconds uptime all seven sensor instances are operational with zero acquisition errors. The latest
  30-second station window records a 64.610 ms maximum pass and 40 ms maximum lateness. The first startup
  window recorded 1,148 ms lateness; it is not presented as a steady-state comparison or ignored as long-run proof.
- Real-browser checks: 1440x1000 desktop and 390x844 phone, Status/Weather, Diagnostics resources, ordinary and
  expert Settings. Phone document width equals viewport width; no horizontal page overflow observed. A read
  interrupted during flashing visibly times out, and reload restores data. No settings were submitted.
  One browser-control tab stopped responding; a fresh tab recovered without changing the station or host network.

## Subsequent connected evidence

The subsequent 48-hour run completed without restart, collection failure or current-free-memory trend, and
reduced steady-state station maxima to 70.616 ms pass time and 91 ms lateness. MQTT and Weather were both
exercised, but the internal-heap low-water mark reached 42,728/263,883 bytes (16.2% reserve), below `NFR-009`.
The MQTT post-run snapshot reports 23 connections, 22 disconnects and zero publication failures; the owner saw
no reconnect while the broker was continuously available. The collector did not retain MQTT snapshots, so
delayed CONNACK, offline PUBACK/Will fallback, reconnect chronology, outbox pressure and broker availability are
not independently proven. See the [48-hour evidence](../archive/CURRENT_HARDWARE_SOAK_48H_2026-09-07.md).

The first bounded correction moved exactly 21,000 bytes of non-secret cold Web snapshots from internal initialized
data to static PSRAM. Splitting the unchanged 14,060-byte plaintext mutation buffer into internal BSS removed its
redundant flash initializer without changing secret placement. The ordinary image fell from 1,398,272 to 1,363,152
bytes. Active Weather, one connected MQTT publication, and six simultaneous successful Web requests retained the
same 96,456/284,891-byte (33.9%) minimum internal heap and healthy recurring stacks. This closes the static heap
correction.

Two owner-controlled broker cycles then proved bounded fault isolation and restoration. On the final corrected
image, loss of the established session produced native ESP-IDF detail `0x8004`, `connections=1`, `disconnects=1`,
and no publication failure; Station, Weather, Web and all seven devices remained live. Restoration produced
`connections=2`, retained `disconnects=1`, cleared the error and published a fresh model generation. The broker
independently logged the returning client. Internal-heap low-water remained 88,840/284,891 bytes (31.2%) through
the final cycle; Web, Weather, MQTT and station task-stack minima remained healthy. A host regression ensures a
paired SDK `ERROR` and `DISCONNECTED` still counts the usable-session loss only once. Full checks pass and the
flashed image reported its ELF digest.

Native IPv4-mapped loopback and API redirect checks do not substitute for a physical captive phone reconnect.
Invalid upstream certificates, progressing TLS-body deadline/overflow/cancel transport fixtures, delayed MQTT
CONNACK/PUBACK, full outbox, broker-observed Will fallback and final-assembly acceptance remain separate unexercised
cases. Unit parser/deadline regressions are not represented as end-to-end tests.
Imported audit publication hygiene and release security/provisioning remain separate gates.
