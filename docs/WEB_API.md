# Private Web API

Status: the read-only station/history/configuration slice is implemented; authorization, diagnostics,
inventory, maintenance, and every mutation route remain accepted contracts for later slices.

Normative requirements: `ARCH-021`, `ARCH-023`, `ARCH-025` through `ARCH-027`, `WEB-001` through
`WEB-010`, `HIST-001` through `HIST-008`, and `SEC-001` through `SEC-009` in [SRS.md](SRS.md).

## Boundary

This private HTTP API serves the Preact client bundled with the firmware. The routes and
client change together and are tested together. External integrations are unsupported. The API
has no public version or compatibility guarantee.

LAN and captive access use the same application, routes, validation, authorization, and owning services.
The API never exposes drivers, raw competing sensor values, evaluator internals, NVS records, or ESP-IDF
objects directly.

## Common HTTP rules

- Routes use the private `/api/` prefix without `/v1` or another compatibility version.
- Read responses use bounded JSON and redact every secret to configured/not-configured state.
- A response larger than the fixed HTTP work buffer is generated incrementally with bounded chunking; the
  firmware does not allocate a complete encoded response body.
- Request URI, headers, body, connections, and concurrent handlers have explicit implementation limits.
- One HTTP service is shared by LAN and captive access and accepts at most six open client connections;
  state-changing transactions are serialized and excess work receives a bounded retryable response.
- `GET`, `HEAD`, and `OPTIONS` never mutate product state.
- Mutation routes accept only `application/json` plus `X-Enenra-Request: 1`, reject simple
  form/text/multipart content, expose no permissive CORS policy, and validate `Origin`/`Host` when supplied.
- Secrets never appear in URLs, response bodies, page source, browser storage, or logs.

The implemented read-only routes return `200` with JSON, `304` for an exact entity-tag match, and `503`
plus `Retry-After: 1` when a bounded station/history/configuration copy cannot be obtained. Once a chunked history body
has started, an overwritten/reset snapshot or disconnected peer terminates that response; the client
retries from a new snapshot and the server retains no per-client backlog. Later mutation routes retain the
accepted `400`, `401`, `403`, `409`, `413`, and `429` outcomes described below and shall not expose secret
or verifier state.

## Read routes

| Route | State | Source and purpose |
|---|---|---|
| `GET /api/station` | Implemented | Public secret-free projection of the latest complete `StationModel`, or explicit startup/no-current-model state. Its entity tag is exactly `"station-<generation>"`. |
| `GET /api/history` | Implemented | Public bounded projection of the current volatile trend ring. Its entity tag is exactly `"history-<revision>"`; the body is streamed and represents gaps as JSON `null`. |
| `GET /api/config` | Implemented | Public descriptor/value view of the complete enabled configuration registry; secret values are replaced by configured/not-configured state. Its entity tag is exactly `"config-<revision>"`. |
| `/api/inventory/*` | Planned | Public bounded accepted/current/proposal identity and health views owned by inventory/control services. |
| `/api/diagnostics/*` | Planned | Public bounded secret-redacted system/component diagnostics. |
| `/api/maintenance/*` | Planned | Public supported-operation/state/result descriptions; reading capability does not authorize execution. |

The exact inventory, diagnostic, and maintenance subroutes are fixed with their implementation slices
because the owning service contracts, not the Web client, define their operations.

## Implemented current-station representation

`GET /api/station` has this exact top-level shape. Monotonic values are milliseconds; age is computed at
request time and becomes `null` when monotonic ordering cannot be established.

| Field | Type and meaning |
|---|---|
| `state` | `"starting"` when no complete model is published, otherwise `"ready"`. |
| `generation` | Complete `StationModel` publication generation; zero in startup state. |
| `created_ms`, `age_ms` | Model monotonic creation time and current age, or `null` in startup state. |
| `attention` | `null` during startup; otherwise overall availability/level/quality/reason plus stable `factor`, `action`, and presentation text. |
| `devices[]` | Accepted-device instance/family/manufacturer/model/bus/address, lifecycle state, last-success time/age, typed last error, and consecutive-error count. |
| `metrics[]` | Canonical capability ID, typed value or `null`, catalog unit, acquisition time/age, quality/reason, and selected physical-source identity. |

Instance/source identities are fixed hexadecimal strings. This route exposes neither raw competing
measurements nor driver-private state. JSON string escaping is performed by the allocation-free encoder;
the target copies one stable bounded station snapshot before serialization.

## Implemented configuration representation

`GET /api/config` returns `{"state":"starting","revision":0,"settings":[]}` until an active
configuration is available. A ready response contains the active configuration generation as `revision`
and one `settings[]` entry for every descriptor in the enabled immutable registry:

| Field | Type and meaning |
|---|---|
| `id`, `key` | Numeric internal setting ID and stable textual key. |
| `type` | `"enumerated"`, `"boolean"`, `"utf8"`, or `"structured"`. |
| `mutability` | `"live"` or `"restart_required"`; the response omits any pending generation. |
| `sensitivity` | `"non_secret"` or `"secret"`. |
| `disclosure` | `"ordinary"` or `"expert"`; this controls UI visibility only, not authority. |
| `minimum_size`, `maximum_size`, `options[]` | Registry-owned validation metadata. `options[]` contains stable tokens for enumerated settings and is empty otherwise. |
| `active`, `default` | Typed non-secret values. A network IP/time profile is owner-decoded into assignment, static IPv4 address/prefix/gateway/DNS, and explicit SNTP servers rather than exposing persisted bytes. Both fields are always `null` for a secret. |
| `configured` | `true`/`false` only for a secret and `null` otherwise. It reveals no secret length, bytes, default, or recoverable representation. |

The serializer validates the complete snapshot before writing and uses the same 256-byte fixed JSON
chunk as the station/history projections. The target copies one fixed-capacity configuration snapshot
under a bounded mutex, releases the mutex, and only then performs HTTP output. The registry descriptor
storage is immutable and borrowed for the server lifetime. Generic scalar projection is type-driven;
every structured setting requires an explicit owner-aware projection, so adding one cannot silently leak
its internal persistence format.

The current Settings page is read-only. It displays ordinary descriptors by default and reveals expert
descriptors only through an explicit local disclosure toggle. It provides no editing, draft, password,
authorization, or mutation affordance.

## Current-state polling

The visible client polls `GET /api/station` no more often than once per second. It sends the previous
entity tag and accepts `304 Not Modified`; it never starts another poll while one is outstanding. A hidden
page suspends or substantially reduces polling. Network/server failure uses bounded backoff and returns to
the ordinary cadence after success. SSE, WebSocket, and long-polling are outside this release because
polling already matches the current-model publication contract and needs less server state.

## Configuration transaction

`PATCH /api/config` submits one bounded draft containing the expected configuration revision, all coherent
dirty setting replacements, and the owner password in a bounded JSON field when configured. The password is confirmed once for
the complete request. The configuration service validates cross-field dependencies and either activates/
persists the complete accepted generation or applies none of it.

The client shall not split one coherent settings page into one mutation per field. Network changes that
may remove the access path, owner-password replacement/removal, firmware update, maintenance/destructive
operations, and locally confirmed actions use separately explained requests because their side effects or
confirmation rules differ. Factory reset cannot be completed solely through this API.

There is no login name, login route, cookie, bearer token, server-side session, or browser-stored owner
credential. The submitted password is removed from client state after the request completes. When no owner
password exists, mutation requests are intentionally accepted without it and every application page keeps
a prominent prompt to configure one. Anti-forgery request rules still apply in that state.

The owner-password field accepts 8 through 64 bytes of valid UTF-8 and is interpreted exactly without
trimming or normalization. The authorization service stores only a versioned PBKDF2-HMAC-SHA-256 record:
a cryptographically random 16-byte salt, 3,200 iterations, and a 32-byte verifier. The result is compared
in constant time; fixed project buffers are zeroized after the request. The verifier remains unavailable
for release persistence until the HMAC-NVS provisioning/readout path is verified.

Only one verification may be in flight. Failures 1–2 add no post-failure lockout; failures 3 through 7
schedule 1, 2, 4, 8, and 16 seconds, and failure 8 onward schedules 30 seconds. A request during active
verification or lockout receives `429 Retry-After` without another KDF. Success or five minutes without a
failure resets this one volatile global state. Missing and wrong passwords share one outward failure; no
counter is persisted and no client/IP map exists.

Initial password creation requires only the new password. Replacement/removal requires the current
password and is a separate atomic route/transaction from ordinary configuration. A malformed verifier
fails closed. Local diagnostics may clear only the verifier after a continuous three-second local
confirmation and a second explicit confirmation; all other project state remains. Factory reset also
clears it. There is no remote recovery or old-password-disclosure route. The temporary captive WPA2
passphrase authorizes AP association only and is never accepted as an owner-password substitute.

## Trend-history representation

The initial history route covers exactly 288 five-minute monotonic buckets and the seven capabilities in
`HIST-003`. Each metric/bucket exposes mean, minimum, maximum, accepted-sample count, worst accepted
quality/reason, and explicit gap state. Repeated publication of one canonical observation is not another
sample. A trusted wall-clock anchor may label chart time, but monotonic order remains authoritative.

The implemented route has exact top-level fields `revision`, `bucket_duration_ms`, `oldest_start_ms`,
`bucket_count`, `wall_time`, `metrics`, and `buckets`. `wall_time` is currently `null` because no accepted
RTC/SNTP anchor is composed. `metrics` fixes array identity/order as `{id, unit}` descriptors. Every bucket
contains `start_ms`, `end_ms`, and one same-order `values` array. A gap is `null`; an aggregate contains
`mean`, `min`, `max`, `count`, `quality`, `reason`, and `source_changed`.

The column-oriented service exposes revision-bound one-bucket reads. The encoder holds one 256-byte
caller-owned JSON chunk and one bucket copy, releasing the history mutex before any HTTP send. Its captured
active bucket is immutable; completed reads remain valid until their bucket is overwritten or history
starts a new epoch. This is a fixed trend export, not a general query engine.

## Browser asset boundary

Preact 10.29.8 owns responsive page composition and data tiles. One narrow uPlot 1.6.32 component owns
time-series rendering and converts the history response into browser-side chart arrays. Assessment,
quality, gaps, aggregation, and units remain firmware contracts; chart code may format or omit data but
may not reinterpret them.

TypeScript, CSS, HTML, and build configuration remain human-readable checked-in sources under
`firmware/web/`. TypeScript 7.0.2 and Vite 8.2.2 target modern evergreen browsers with ES2022, Fetch,
AbortController, and ResizeObserver support. The exact npm graph is pinned by `package-lock.json`; runtime
licenses are retained and registered in `THIRD_PARTY_NOTICES.md`. The firmware build runs `npm ci`, type
checking, Vite minification, deterministic gzip compression, and C++ embedding. Generated `dist/`,
`node_modules/`, `build-web-assets/`, and byte arrays are ignored and never authoritative.

`./tools/check-web-assets.sh` installs from the lock file, type-checks, builds twice into separate temporary
directories, and requires byte-identical distribution and embedded output. It is part of the full
repository gate. The current generated payload is three gzip assets totaling 32,724 bytes. The enabled
target owns 10,000 bytes of fixed adapter state plus the separately bounded history service; ESP-IDF owns
the HTTP task/socket internals with a configured 6,144-byte stack, six sockets, and six handlers. The
all-optional image is 478,448 bytes and leaves 89% of either 4 MiB OTA slot free. Runtime HTTP heap and
concurrent browser behavior still require final connected-hardware evidence; these compile/build numbers
are not that claim.
