# Private Web API

Status: accepted design contract; handlers and client are not implemented yet.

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

Expected common outcomes are `200`/`204` success, `304` unchanged entity, `400` validation error, `401`
failed owner-password confirmation, `403` rejected origin or missing local confirmation, `409` stale
revision or incompatible current state, `413` bounded request exceeded, `429` authentication throttling,
and `503` owning service temporarily unavailable. Exact bounded error payload fields belong to the first
implementation task and shall not expose secret or verifier state.

## Read routes

| Route | Source and purpose |
|---|---|
| `GET /api/station` | Public secret-free projection of the latest complete `StationModel`, or explicit startup/no-current-model state. Its entity tag derives from the publication generation. |
| `GET /api/history` | Public bounded projection of the current 288-bucket volatile trend ring. It is streamed/chunked and returns explicit gaps. |
| `GET /api/config` | Public descriptor/value view of the complete enabled configuration registry; secret values are replaced by configured/not-configured state. Its entity tag derives from the configuration revision. |
| `/api/inventory/*` | Public bounded accepted/current/proposal identity and health views owned by inventory/control services. |
| `/api/diagnostics/*` | Public bounded secret-redacted system/component diagnostics. |
| `/api/maintenance/*` | Public supported-operation/state/result descriptions; reading capability does not authorize execution. |

The exact inventory, diagnostic, and maintenance subroutes are fixed with their implementation slices
because the owning service contracts, not the Web client, define their operations.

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

The representation should be column-oriented rather than an object per displayed point so the client can
feed uPlot without expanding an unnecessarily repetitive JSON schema. The first implementation task fixes
the exact field names and proves that serialization streams from a bounded history snapshot without a
second complete response-sized RAM buffer. This route is a fixed trend export, not a general query engine.

## Browser asset boundary

Preact owns page composition and data tiles. One narrow uPlot component owns time-series rendering and
converts the history response into browser-side chart arrays. Assessment, quality, gaps, aggregation, and
units remain firmware contracts; chart code may format or omit data but may not reinterpret them.

TypeScript, CSS, images, and build configuration remain human-readable checked-in sources. Vite produces
the minified bundle, and the firmware build performs deterministic compression/embedding. Dependency
versions are pinned by the lock file and recorded with incorporated licenses when implementation begins.
