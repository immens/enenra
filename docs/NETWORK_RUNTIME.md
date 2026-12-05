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

When the initial start of an accepted station profile fails, the network service retries that profile
on its reconnect schedule. A failed optional MQTT worker leaves Wi-Fi and Web startup available.

Obtaining an IP does not itself make a candidate authoritative. `NetworkConfigurationTransaction` starts
one already validated candidate against an expected configuration generation and retains a secret-free
operation ID/status. Its station-task-only states are `idle`, `trial`, `committing`, `succeeded`, and
`failed`. `candidate_configuration()` exposes the runtime-owned fixed candidate only while it is ready;
the coordinator rechecks the generation, encodes all four network settings into fixed storage, and exposes
`committing` before the next service step submits exactly one `ConfigurationService::update()`.

Only a successful shared configuration commit is followed by `complete_candidate(true, now)`. Validation,
trial, stale-generation, application, persistence, and rollback failures are typed separately. A failed
commit calls `complete_candidate(false, now)`, restores the former accepted runtime profile, leaves captive
access available, and never starts the 120-second timer. The coordinator owns no task, timer, queue,
transport, dynamic storage, or duplicate passphrase. The implemented concurrent Web adapter uses one
fixed depth-one mailbox guarded by a target-owned static mutex. It copies one complete candidate from the
HTTP task, rejects another request while queued/trial/committing, lets only the station task call the
transaction, and publishes one latest secret-free operation snapshot for HTTP polling. The public mailbox
and transaction contracts expose no FreeRTOS type.

## Captive identity and bounds

Each activation derives `Enenra-XXXXXX` from the low 24 base-MAC bits and uses rejection sampling to
produce a uniformly distributed, zero-padded eight-digit WPA2 passphrase. Entropy work is bounded to eight
32-bit attempts; the activation fails explicitly on entropy failure rather than use a biased, repeated, or
persisted fallback. The configuration permits exactly two associated clients. The passphrase exists only
in the active runtime, Wi-Fi configuration and dedicated local presentation path. Confirmed AP closure
withdraws the local presentation copies.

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
- tags station events with the profile attempt and monotonic observation time. Before replacing an
  enabled station it stops STA, keeps an active AP running, and waits across service passes for
  the default event loop's STA_STOP callback. The new profile can supply usable IP only after its
  STA_CONNECTED callback. A delayed loss timer can invalidate only an address acquired on that link;
- classifies ESP-IDF authentication, association, IP-loss, and generic disconnect events into project
  statuses while retaining the raw reason/error as diagnostic detail;
- preserves the captive AP and its passphrase while a station candidate changes the shared radio channel.

ESP-IDF's SNTP service updates MCU wall time directly after a successful response. Applying that accepted
time to the external RTC remains the wall-clock service's responsibility. With usable station IP, the
adapter reports an initial synchronization timeout after 60 seconds without a first reply. lwIP continues
its own retries, and a later successful reply updates the shared time diagnostics. HTTP connection limits
and configuration commits remain the responsibility of their owning adapters and services. DHCP option 114
is deliberately absent because the accepted HTTP-only root is not an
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

On the primary display, **Network → Wi-Fi recovery → Start Wi-Fi setup** explicitly activates
captive access (`NET-002`, `NET-007`). The station stops its radio before configuring the protected
AP, then resumes the accepted profile with captive access retained. It attempts to resume the same
profile if AP startup fails. This may briefly interrupt LAN access. It changes no saved settings.
The display then opens **Wi-Fi setup**, which shows the temporary credentials and portal address.
**End Wi-Fi setup** requires a separate confirmation. The AP stays active while a new profile is
being tried (`NET-008`). On an accepted replacement, the existing handover timer still applies.

`NetworkRuntime::bootstrap_presentation()` is the only secret-bearing presentation contract. It exposes
a non-owning view of the current captive configuration together with the captive state and one typed
failure category only while that activation remains applicable. It is separate from `NetworkRuntimeSnapshot`,
`StationModel`, configuration-client reads, ordinary logs, diagnostics, and future generic Web projections.
A deliberately selected `network` DEBUG build may copy the current volatile passphrase into one sensitive
UART record for local bring-up; ordinary builds and every API remain secret-free. Closing the AP clears the
runtime-owned captive configuration and withdraws the view.

The temporary SSD1306 adapter copies this view only into one replaceable 25-column local frame. It shows
the exact SSID/eight digits during available, candidate trial, ready-to-commit, and 120-second handover
states, with bounded actionable text for authentication, association, IP, disconnect, timeout, commit,
and platform failures. Bootstrap content has display priority over the retained environmental summary;
withdrawal immediately schedules replacement by that summary. The projector owns wording and geometry,
not network policy, persistence, or state transitions.

## Web transaction flow

The shared Settings page offers separate Wi-Fi credentials and IP/time transactions. The guarded HTTP
adapter accepts either documented request up to 6,400 bytes, merges it with the authoritative other half
inside the device, and hands one complete fixed candidate to the depth-one mailbox after receipt
delivery. The IP/time form never receives a stored passphrase. The adapter scrubs its request body.
Invalid, stale, unauthorized, or busy requests start no radio work. See the
[Web API contract](WEB_API.md#implemented-station-network-transactions).

The station task consumes the mailbox during its existing service pass and calls
`NetworkConfigurationTransaction::start()`. Subsequent station passes advance trial, atomic configuration
commit, restoration, and handover. They also publish a secret-free state (`queued`, `rejected`, `trial`,
`committing`, `succeeded`, or `failed`) with typed start/runtime/platform status and bounded detail. The
browser correlates the admission receipt with that latest snapshot at one-second intervals without
overlap, with a 45-second monotonic limit. A successful terminal result becomes visible after the Web
configuration and system-health generation reflect the commit. The browser refreshes active settings and
shows the stable mDNS address. A lost browser connection does not own or cancel the transaction.

An IP observed by the adapter before the 30-second deadline counts even if the next service pass
drains it later. At the deadline or later an inconclusive trial expires. Events from earlier profile
attempts have no effect on that decision, including when the SSID is unchanged. An
explicit authentication/association/IP rejection returns earlier. The prior accepted profile and captive
access remain intact after every failure. Only successful atomic commit starts the separate 120-second
captive handover; the page can therefore direct the owner to the new mDNS address before AP shutdown.

## Composition

The coordinator, target adapter, volatile history, and Web service are mandatory product components. The
ordinary development profile explicitly keeps project NVS plaintext. Captive versus station mode follows
the validated stored profile; it is not another build variant. Maintained release artifacts select
HMAC-backed project storage independently and remain gated by the provisioning/readout acceptance in
`Q-SEC-003`. No development or network startup path changes an eFuse.

Network initialization precedes sensor discovery so captive status is available during longer sensor
warm-up. Web starts only after network initialization succeeds. The same scheduler continues to service
network/bootstrap output during discovery waits, ordinary acquisition, and a sensor-pipeline startup
fault. A complete published `StationModel` is ingested into the same fixed trend service whether or not
the HTTP adapter is currently available.

The target graph pins [`espressif/mdns` through the component lock](../firmware/dependencies.lock). Its managed runtime owns the standard responder
task and heap; project-owned network policy, URI/server strings, events, and snapshots remain fixed
capacity. This mandatory cost must be included in final connected-hardware heap/stack evidence. The
default and no-sensors profiles compile the same network/history/Web dependency graph; no early Kconfig
bridge or service-selection profile exists.

The reference target run on 2026-08-24 started the device-specific `Enenra-XXXXXX` captive AP, DHCP,
mDNS, the eight-route Web
server, OLED bootstrap projection, and all five accepted sensor paths without reset or stack overflow.
On-demand diagnostics after complete initialization reported 4,976 of 8,192 station/main-task stack bytes
free (39.26% peak use), 2,896 of 6,144 Web-task bytes free (52.86% peak use), and 166,515 of 303,771 internal
heap bytes free. These bounded observations satisfy the current 25% reserve requirement; the 72-hour run
and final connected-release profile remain separate acceptance evidence. That run predates the bounded
legacy DNS/redirect compatibility path, which requires a new owner captive-popup smoke test.
