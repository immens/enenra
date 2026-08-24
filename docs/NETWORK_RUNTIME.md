# Network runtime integration

The default development build includes the network coordinator.

Requirements: `NET-001` through `NET-005`, `NET-007` through `NET-012`, `NFR-001`, `TEST-005`

This note explains the allocation-free network coordinator, its private ESP-IDF adapter, and ordinary
station composition. Product behavior remains normative only in `SRS.md`; Web handlers, RTC propagation,
protected secret storage, and local bootstrap rendering remain separate owners. Bounded legacy captive
discovery reuses the same AP and Web service; it is not a second provisioning implementation.

## Ownership

`NetworkRuntime` holds network policy state and borrows two interfaces.

- `INetworkPlatform` translates station/AP, DHCP/static-IP, reconnect, and fixed event delivery;
- `INetworkEntropy` supplies cryptographic random words for one volatile captive passphrase.

The ESP-IDF implementation lives privately under `firmware/main/platform/network/`. It stores Wi-Fi
configuration in `WIFI_STORAGE_RAM`, never logs credentials, uses ESP-IDF's internally allocated default
event loop/netifs/Wi-Fi driver, and exposes their events through an eight-entry project-owned static ring.
Each `service()` call handles up to eight queued events. A saturating counter in the runtime
snapshot records overflow. The adapter never allocates a second queue or blocks sensor work.

While captive access is active, the private adapter also owns one non-blocking UDP socket and one
528-byte fixed packet buffer. Each network service pass processes a bounded number of DNS datagrams on
the existing station/main task. It creates no task, semaphore, timer, forwarding path, or project-owned
allocation.

The coordinator owns no task or timer. `StationRuntime` calls `service(monotonic_ms)` from the existing
station/main task at a bounded 100 ms maximum cadence and includes the next monotonic network deadline in
the common scheduler. ESP-IDF's internal event task only copies small typed events into the fixed ring.

## Independent state dimensions

Station link and captive access are intentionally not one enum. The station side can be disabled,
connecting, connected, waiting for reconnect, or faulted while captive access is independently inactive,
available, trying a candidate, waiting for that candidate to be committed, in successful handover, or
closed. This represents AP+STA coexistence without a general provisioning framework.

```text
accepted profile present                    no accepted profile
          |                                        |
          v                                        v
   start station                            create AP identity/code
          |                                        |
 disconnect -> immediate/1/2/4/.../30 s      captive available
 reconnect; never auto-start AP                    |
                                                   v
                         candidate validated before radio change
                                                   |
                         explicit reject/30 s timeout -> restore accepted
                                                   |
                                             usable station IP
                                                   |
                                      candidate ready to commit
                                                   |
                                +------------------+-----------------+
                                |                                    |
                         commit succeeds                       commit fails
                                |                                    |
                    120 s captive handover             restore accepted profile;
                                |                       captive remains available
                         stop captive AP
```

The handover is considered closed only after the platform confirms AP shutdown. A failed shutdown keeps
captive access reported as available, preserves the volatile access configuration, records the platform
error, and permits an explicit retry instead of claiming a radio state that was not reached.

Obtaining an IP does not itself make a candidate authoritative. `candidate_configuration()` exposes the
fixed candidate only while it is ready; the configuration owner persists the complete generation and
then calls `complete_candidate(true, now)`. A failed commit calls the same method with `false`, restores
the former accepted profile, and never starts the 120-second timer. This preserves the transactional
configuration boundary and prevents a working profile from being replaced by an uncommitted radio trial.

## Captive identity and bounds

Each activation derives `Enenra-XXXXXX` from the low 24 base-MAC bits and uses rejection sampling to
produce a uniformly distributed, zero-padded eight-digit WPA2 passphrase. Entropy work is bounded to eight
32-bit attempts; the activation fails explicitly on entropy failure rather than use a biased, repeated, or
persisted fallback. The configuration permits exactly two associated clients. The passphrase remains in
the runtime object's fixed RAM only until captive access closes.

## ESP-IDF translation

The target adapter:

- initializes ESP-IDF's default 32 KiB system `nvs` partition before Wi-Fi and owns its matching
  deinitialization independently from project-owned `enenra_data`; the standard ESP-IDF
  no-free-pages/new-version recovery erases and reinitializes only this system partition;
- creates station and AP netifs once and selects `STA`, `AP`, or `APSTA` mode as commanded;
- advertises the AP address as the DHCP DNS server and starts/stops the bounded wildcard IPv4 responder
  with captive access;
- sets one WPA2/WPA3-capable Personal station configuration without driver-owned retries;
- applies DHCP or the already validated static address, prefix, gateway, and two DNS slots;
- initializes the pinned official Espressif mDNS responder as `enenra-XXXXXX.local`;
- configures ESP-IDF SNTP from the complete explicit list, or from `pool.ntp.org` only when that list is
  empty; DHCP option 42 is disabled and never participates in time-source selection;
- owns the SNTP server-name storage for the lifetime required by lwIP and projects the selected tier,
  synchronizing/synchronized/failed state, last successful Unix time, and initialization error into the
  target-neutral runtime snapshot;
- suppresses only disconnect events caused by its own deliberate profile replacement/stop;
- classifies ESP-IDF authentication, association, IP-loss, and generic disconnect events into project
  statuses while retaining the raw reason/error as diagnostic detail;
- preserves the captive AP and its passphrase while a station candidate changes the shared radio channel.

ESP-IDF's SNTP service updates MCU wall time directly after a successful response. Applying that accepted
time to the external RTC remains the wall-clock service's responsibility. A transport that has not yet
synchronized remains `synchronizing`; this adapter does not invent a competing retry timer around lwIP's
standard bounded polling. HTTP connection limits and configuration commit wiring remain with their own
service/adapters. DHCP option 114 is deliberately absent because the accepted HTTP-only root is not an
HTTPS RFC 8908 CAPPORT API.

## Legacy captive discovery

The DNS parser accepts one bounded, uncompressed Internet-class question. An IPv4 `A` query receives one
authoritative answer containing the captive AP address; another valid type receives a successful response
without an invented answer, and malformed, compressed, multi-question, or oversized input is discarded.
The responder never forwards traffic and closes its socket when captive access ends.

The shared HTTP server installs one ESP-IDF 404 error handler after its ordinary asset/API routes.
Otherwise unknown requests receive `302 Found`, `Location: /`, a non-empty local HTML body, and explicit
`no-store`/`no-cache` headers. The known root and API routes remain unchanged, HTTPS is not intercepted,
and direct AP-address access remains the deterministic fallback when an OS declines to open its portal
assistant.

## Local bootstrap presentation

`NetworkRuntime::bootstrap_presentation()` is the only secret-bearing presentation contract. It exposes
a non-owning view of the current captive configuration together with the captive state and one typed
failure category only while that activation remains applicable. It is separate from `NetworkRuntimeSnapshot`,
`StationModel`, configuration-client reads, ordinary logs, diagnostics, and future generic Web projections.
A deliberately selected `network` DEBUG build may copy the current volatile passphrase into one sensitive
UART record for local bring-up; INFO builds and every API remain secret-free. Closing the AP clears the
runtime-owned captive configuration and withdraws the view.

The temporary SSD1306 adapter copies this view only into one replaceable 25-column local frame. It shows
the exact SSID/eight digits during available, candidate trial, ready-to-commit, and 120-second handover
states, with bounded actionable text for authentication, association, IP, disconnect, timeout, commit,
and platform failures. Bootstrap content has display priority over the retained environmental summary;
withdrawal immediately schedules replacement by that summary. The projector owns wording and geometry,
not network policy, persistence, or state transitions.

## Composition and exclusion

`ENENRA_SERVICE_NETWORK` compiles the coordinator and target adapter. The ordinary development profile
enables it together with volatile history and the read-only Web service while explicitly keeping project
NVS plaintext. Captive versus station mode follows the validated stored profile; it is not another build
variant. Maintained release artifacts select HMAC-backed project storage independently and remain gated by
the provisioning/readout acceptance in `Q-SEC-003`. No development or network startup path changes an
eFuse.

Network initialization precedes sensor discovery so captive status is available during longer sensor
warm-up. Web starts only after network initialization succeeds. The same scheduler continues to service
network/bootstrap output during discovery waits, ordinary acquisition, and a sensor-pipeline startup
fault. A complete published `StationModel` is ingested into the same fixed trend service whether or not
the HTTP adapter is currently available.

The optional target graph pins `espressif/mdns` 1.11.3. Its managed runtime owns the standard responder
task and heap; project-owned network policy, URI/server strings, events, and snapshots remain fixed
capacity. This cost exists only when the optional network adapter is linked and initialized and must be
included in final connected-hardware heap/stack evidence.

ESP-IDF's legacy minimal-build discovery resolves component requirements before project Kconfig values
are available to component CMake code. A small project-level CMake helper therefore reads the authoritative
`sdkconfig` or ordered `SDKCONFIG_DEFAULTS` inputs before `project()`. It selects the optional component
graph from the same `ENENRA_SERVICE_NETWORK` setting; there is no second user-facing build flag. When the
setting is off, neither the project network sources nor the ESP Wi-Fi/IP dependency closure is discovered,
compiled, or linked. The paired default/no-sensors profile gate proves positive composition and negative
source/map exclusion without enumerating every optional-feature combination.

The reference target run on 2026-08-24 started captive AP `Enenra-XXXXXX`, DHCP, mDNS, the eight-route Web
server, OLED bootstrap projection, and all five accepted sensor paths without reset or stack overflow.
On-demand diagnostics after complete initialization reported 4,976 of 8,192 station/main-task stack bytes
free (39.26% peak use), 2,896 of 6,144 Web-task bytes free (52.86% peak use), and 166,515 of 303,771 internal
heap bytes free. These bounded observations satisfy the current 25% reserve requirement; the 72-hour run
and final connected-release profile remain separate acceptance evidence. That run predates the bounded
legacy DNS/redirect compatibility path, which requires a new owner captive-popup smoke test.
