# Network runtime integration

The default development build includes the network coordinator.

Requirements: `NET-001` through `NET-005`, `NET-007` through `NET-012`, `NFR-001`, `TEST-005`

The coordinator allocates no heap memory and uses a private ESP-IDF adapter. Legacy captive
portal discovery reuses the station's AP and Web service with bounded work. Other components
handle HTTP requests, protect stored credentials and draw the setup screen. See `SRS.md` for requirements.

## Ownership

`NetworkRuntime` holds network policy state and borrows two interfaces.

- `INetworkPlatform` translates station/AP, DHCP/static-IP, reconnect, and fixed event delivery;
- `INetworkEntropy` supplies cryptographic random words for one volatile captive passphrase.

The ESP-IDF adapter in `firmware/main/platform/network/` selects `WIFI_STORAGE_RAM`.
It uses ESP-IDF's default event loop, netifs and Wi-Fi driver and exposes their events
through an eight-entry project-owned static ring.
Each `service()` call handles up to eight queued events. A saturating counter in the runtime
snapshot records overflow. The adapter never allocates a second queue or blocks sensor work.

The fixed Wi-Fi RX pool has four internal DMA buffers, matching the four-frame AMPDU receive window.
The maintained SDK defaults still govern dynamic RX and TX buffering.

While captive access is active, the private adapter also owns one non-blocking UDP socket and one
528-byte fixed packet buffer. Each network service pass processes a bounded number of DNS datagrams on
the existing station/main task. It creates no task, semaphore, timer, forwarding path, or project-owned
allocation.

The coordinator owns no task or timer. The station task schedules the next network pass
for 100 ms later or the next runtime deadline, whichever comes first. Synchronous work
can delay dispatch. ESP-IDF's event task copies small typed events into the fixed ring.

## Independent state dimensions

Station link and captive access are intentionally not one enum. The station side can be disabled,
connecting, connected, waiting for reconnect, or faulted while captive access is independently inactive,
available, trying a candidate, waiting for that candidate to be committed, in successful handover, or
closed. This represents AP+STA coexistence without a general provisioning framework.

```text
Startup
  Station credentials present -> connect and retry on loss, keep AP off
  No station credentials      -> create AP identity and passphrase

Validated network change
  IP/time only, no credentials -> commit profile only, leave AP unchanged
  Candidate with credentials  -> try connection for up to 30 s
      Rejection or timeout     -> attempt to restore previous runtime state
      Usable IP                -> commit network settings
          Commit fails         -> attempt to restore previous runtime state
          Commit succeeds      -> finalize candidate
              Finalize fails   -> report failure with committed generation
              AP already on    -> 120 s handover, then request AP shutdown
              AP off           -> stay in station mode
```

The handover is considered closed only after the platform confirms AP shutdown. A failed shutdown keeps
captive access reported as available, preserves the volatile access configuration, records the platform
error, and permits an explicit retry instead of claiming a radio state that was not reached.

When the initial start of an accepted station profile fails, the network service retries that profile
on its reconnect schedule. A failed optional MQTT worker leaves Wi-Fi and Web startup available.

`NetworkConfigurationTransaction` checks the expected configuration generation at admission
and before committing. The station task advances one operation at a time.

- With station credentials, `trial` waits for usable IP. The runtime exposes the candidate
  through `candidate_configuration()` when ready. In `committing`, the coordinator submits
  SSID, passphrase, hidden flag and IP/time profile in one `ConfigurationService::update()`.
- Before credentials are configured, an IP/time-only change goes directly to `committing`.
  It updates only `network_station_profile` and leaves the radio and captive AP unchanged.

After a trial, a successful commit calls `complete_candidate(true, now)`. Only a trial
with captive access already active can start the 120-second handover. On commit failure
the coordinator calls `complete_candidate(false, now)` to restore the previous runtime state.
`runtime_restore_failed` reports a failed restoration. `runtime_finalize_failed` reports
a failure after persistence succeeded, so the resulting configuration generation can
advance even when the operation reports failure.

The coordinator owns no task, timer, queue,
transport, dynamic storage, or duplicate passphrase. The implemented concurrent Web adapter uses one
fixed depth-one mailbox guarded by a target-owned static mutex. It copies one complete candidate from the
HTTP task, rejects another request while queued/trial/committing, lets only the station task call the
transaction, and publishes one latest secret-free operation snapshot for HTTP polling. The public mailbox
and transaction contracts expose no FreeRTOS type.

## Captive identity and bounds

Each activation derives `Enenra-XXXXXX` from the low 24 base-MAC bits and uses rejection sampling to
produce a uniformly distributed, zero-padded eight-digit WPA2 passphrase. Entropy work is bounded to eight
32-bit attempts; the activation fails explicitly on entropy failure rather than use a biased, repeated, or
persisted fallback. The AP allows up to two associated clients. The active runtime, Wi-Fi
configuration and local setup screen hold the temporary passphrase. Confirmed AP closure
withdraws the local presentation copies. Ordinary logs omit it. Selecting `network` or
`all` for DEBUG can also expose it on the diagnostic console.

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
- initializes the pinned Espressif mDNS responder as `enenra-XXXXXX.local`, available on STA and on the
  active captive AP independently of the captive wildcard DNS responder;
- resolves numeric SNTP entries as four decimal octets and strips leading zeros before lwIP.
  MQTT uses the same decimal rule. Malformed numeric endpoints fail validation.
- configures ESP-IDF SNTP from the complete explicit list, or from `pool.ntp.org` only when that list is
  empty. DHCP option 42 is disabled. Shutdown clears the previous server names and addresses
  because lwIP retains those slots across stop. The station also invalidates the outstanding
  [SNTP lookup](../firmware/main/platform/network/sntp_dns.cpp). Only lwIP's SNTP source
  uses this resolver adapter. It discards late results, including failures, before they can
  send a request or select another server. lwIP can still share pending queries and
  cached results for the same name. During a failure callback, retrying that same name
  uses the SDK retry timer to avoid joining a query being removed. The station task
  starts the client once per profile after the runtime accepts a usable station IP.
  An ordinary reconnect before the
  first reply rearms the diagnostic window and leaves the SDK retry schedule intact;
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

The application overrides the weak ESP-IDF `sntp_sync_time` hook. The TCP/IP task hands off
one decoded reply and receipt time. The station clears pending replies on SNTP shutdown.
After profile transitions and before manual time requests, the station validates the decoded
seconds (946684800 through 4233462143) and microseconds, compensates for handoff latency and
checks `settimeofday`. Only successful writes update the synchronization anchor. Rejection
preserves the prior source and UTC. The lwIP wire polling schedule remains independent. With usable station IP, the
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
Unknown non-API GET requests without a body on the active AP address receive `302 Found` to the AP's absolute
HTTP root, a non-empty local HTML body and explicit `no-store`/`no-cache` headers. An unknown
non-API path on the STA address receives `404`. HTTPS is not intercepted. Direct AP-address access
remains the fallback when an OS declines to open its portal assistant. See the [Host policy](WEB_API.md#common-http-rules)
for the separate owner-managed forwarding case.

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
Closing the AP clears the runtime-owned captive configuration and withdraws the view.

The Waveshare panel shows the local setup credentials during commissioning. The network runtime
owns their availability and withdrawal. Layout belongs to the display adapter.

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
explicit authentication/association/IP rejection returns earlier. After a successful captive
trial and commit, the 120-second handover gives the page time to direct the owner to the
new mDNS address before AP shutdown. An IP/time-only commit without credentials skips both timers.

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
capacity. Include this mandatory cost in final connected-hardware heap and stack evidence.
The network, history and Web services are present for every driver selection.

On the current bench, a phone opened the portal automatically during
[clean commissioning](WORK_HISTORY.md#clean-commissioning). LAN mDNS worked after handover. A separate
[captive AP check](WORK_HISTORY.md#captive-ap-mdns) confirmed the AP address in a direct multicast reply.
The final profile still requires the resource and sustained-run evidence in `TEST-004` and `NFR-011`.
The [early bring-up measurement](archive/DOC_CONTEXT_REVIEW_2026-12-08.md#retained-bring-up-evidence)
remains a historical reference for resource comparisons.
