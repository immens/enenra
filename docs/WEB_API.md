# Private Web API

Start with [HTTP rules](#common-http-rules), then the affected route or transaction. The matching
`WEB-*`, `NET-*`, `SEC-*`, `HIST-*`, `MQTT-*`, `WTHR-*`, and `TIME-*` requirements live in the [SRS](SRS.md).

## Boundary

This private HTTP API serves the Preact client bundled with the firmware. The routes and
client change together and are tested together. External integrations are unsupported. The API
has no public version or compatibility guarantee.

LAN and captive access use the same application, routes, validation, authorization, and owning services.
The API never exposes drivers, raw competing sensor values, evaluator internals, NVS records, or ESP-IDF
objects directly.

An unknown non-API HTTP path received on the captive AP address receives a non-cacheable `302` to the
AP's absolute HTTP root with a non-empty HTML fallback. Ordinary unknown non-API paths receive `404`.
HTTPS is not intercepted. Direct AP-address access remains the fallback if the client OS does not open
its portal UI.

## Common HTTP rules

- Routes use the private `/api/` prefix without `/v1` or another compatibility version.
- Read responses use bounded JSON and redact every secret to configured/not-configured state.
- A response larger than the fixed HTTP work buffer is generated incrementally with bounded chunking; the
  firmware does not allocate a complete encoded response body.
- Request URI, headers, body, connections, and concurrent handlers have explicit implementation limits.
- One five-second monotonic transport budget covers headers, body and response. Progress does not renew it;
  unread rejected bodies close rather than consume an additional discard budget.
- LAN and captive Host must match the receiving IPv4 address or device hostname with optional `.local`,
  at the listening port. DNS case, one final dot and explicit HTTP/80 are normalized. A request to the
  STA address from a non-local IPv4 peer outside the station subnet may retain a syntactically valid
  Host and external port for owner-managed forwarding. This decision uses the TCP peer. On registered
  routes, other foreign authorities receive `403`, except for captive AP navigation, which redirects
  to the AP root.
  The existing mutation password, Origin and custom-header checks apply to forwarded requests.
- One HTTP service is shared by LAN and captive access and accepts at most six open client connections;
  state-changing transactions are serialized and excess work receives a bounded retryable response.
- `GET`, `HEAD`, and `OPTIONS` never mutate product state.
- Mutation routes accept only `application/json` plus `X-Enenra-Request: 1`, reject simple
  form/text/multipart content, expose no permissive CORS policy, and validate `Origin`/`Host` when supplied.
- Secrets never appear in URLs, response bodies, page source, browser storage, or ordinary logs. The sole
  current exception is the volatile captive passphrase in an explicitly selected local `network` DEBUG
  build under `NET-007`; no Web route can request or return it.

The server allows six open HTTP sessions (NET-008). At capacity ESP-IDF can close the
least recently used session to admit another connection. A client may see a transport
failure before any handler runs. A busy operation or an unavailable snapshot has its
own HTTP response once a request reaches the handler. Connection saturation alone
does not guarantee a JSON error, `429` or `503`.

The implemented read routes return `200` with JSON, `304` for an exact entity-tag match, and `503`
plus `Retry-After: 1` when a bounded station/history/configuration/system-health/driver-input copy or platform capture cannot be obtained.
Once a chunked history body has started, an overwritten/reset snapshot or disconnected peer terminates
that response; the client retries from a new snapshot and the server retains no per-client backlog.
The single HTTP task groups encoded history fragments into a shared 1 KiB PSRAM send buffer before
calling ESP-IDF. The history, station, and diagnostics overview routes share this buffer. JSON content,
validators, and client retry behavior are unchanged.
Owner-password, ordinary-configuration, network, and inventory mutations use the bounded outcomes described below
and expose no secret or verifier state.

For ordinary configuration, network, inventory, manual time, and maintenance, the bundled client waits
up to three seconds for a receipt. It checks the echoed client identifier and a positive safe integer
station request identifier. A missing or invalid receipt is reconciled with the endpoint's observer by
client identifier and by station identifier when known. This path submits each command only once. The
ordinary configuration observer uses a 12-second monotonic window, so a change to the browser's system
clock cannot extend or shorten it. Network and inventory retain their reconnect and restart recovery.
The Web client shares observation and correlation across these routes. Route-specific recovery
determines what an observer that disappears after acceptance means.
Leaving a command's view cancels browser observation. An admitted command remains owned by the station.

## Read routes

| Route | State | Source and purpose |
|---|---|---|
| `GET /api/station` | Implemented | Public secret-free projection of the latest complete `StationModel`, or explicit startup/no-current-model state. Echo its opaque boot-scoped entity tag in `If-None-Match`. |
| `GET /api/history` | Implemented | Public bounded catalogue or one-series projection of the current volatile trend ring. No query returns only the metric catalogue. `?metric=<stable-id>` returns that metric's retained 24-hour series; optional `&buckets=N` (`1..288`) selects its newest suffix. Echo the opaque quoted entity tag in `If-None-Match`. It validates the boot, history revision, projection and clock anchor, including the zone. The body is streamed and represents gaps as JSON `null`. |
| `GET /api/weather` | Implemented | Public bounded projection of the current volatile weather snapshot with `Cache-Control: no-store`. Stale data remains explicit and expired numeric values are hidden. |
| `GET /api/config` | Implemented | Public descriptor/value view of the complete enabled configuration registry; secret values are replaced by configured/not-configured state. Its entity tag is exactly `"config-<revision>"`. |
| `GET /api/diagnostics/system` | Implemented | Public bounded startup/persistent-subsystem health distinct from `StationModel`. Its entity tag is exactly `"s-<16-hex-boot-id>-<hex-revision>"`; no persisted value or sensor-private state is returned. |
| `GET /api/diagnostics/overview` | Implemented | Public secret-free composite of assessment, sensor devices, maintenance, network, MQTT, light and time. Independently unavailable sections are JSON `null`. It uses `Cache-Control: no-store`. |
| `GET /api/diagnostics/platform` | Implemented | Public secret-free build/reset/enabled-feature and request-time MCU resource evidence plus the latest completed station-loop observation window. It uses `Cache-Control: no-store` and has no entity tag. |
| `GET /api/diagnostics/network` | Implemented | Public bounded station/captive state, accepted non-secret network name, usable IPv4 context, public device naming, reconnect/failure evidence, and dropped platform-event count. It uses `Cache-Control: no-store`, has no entity tag, and contains no passphrase, verifier, BSSID, or raw driver structure. |
| `GET /api/diagnostics/time` | Implemented | Public bounded shared wall-clock snapshot: validity/source, accepted IANA zone, pinned catalogue version, current UTC, and last synchronization result/source/ages/detail. It uses `Cache-Control: no-store`, has no entity tag, and never infers validity from formatted dates. |
| `GET /api/time-zones` | Implemented | Public sorted list of exact IANA names from the same build-pinned catalogue used by configuration validation. It is streamed without a response-sized MCU buffer, uses `Cache-Control: no-store`, and is loaded by the bundled client only while Settings needs the native selector. |
| `GET /api/time/synchronization-operation` | Implemented | Public secret-free latest manual-time correlation, requested UTC value, monotonic timing, terminal status, and bounded platform detail. It is volatile, non-cacheable, and grants no mutation authority. |
| `GET /api/diagnostics/driver-inputs` | Implemented | Public current profile-sized projection of every declared driver input, its state, last result, most recent `applied`/encoded-`unchanged`/`staged`/none outcome, monotonic observation/application times, and last successful physical-command provenance. Staging is not physical application. It uses `Cache-Control: no-store` and has no entity tag. |
| `GET /api/diagnostics/inventory` | Implemented | Public complete accepted-versus-observed hardware identity, reconciliation, repository, and rescan-control snapshot. It uses `Cache-Control: no-store`, has no entity tag, and grants no inventory mutation authority. |
| `GET /api/inventory/control-operation` | Implemented | Public secret-free latest inventory-control submission/correlation result. It observes Web-to-station admission only; complete rescan/proposal state remains in `/api/diagnostics/inventory`. |
| `GET /api/diagnostics/maintenance` | Implemented | Public secret-free operation capabilities, current per-device maintenance state, and latest correlated control result. It uses `Cache-Control: no-store`, has no entity tag, and grants no mutation authority. |
| `GET /api/diagnostics/events` | Implemented | Public oldest-to-newest projection of the 32-record volatile significant-event ring, its revision, retained count, capacity, and overwrite count. It uses `Cache-Control: no-store`; a concurrent append invalidates and terminates the captured stream rather than retaining per-client state. |
| Other `/api/diagnostics/*` | Planned | Public bounded secret-redacted component diagnostics not covered by the implemented routes. |
| `POST /api/maintenance/execute` | Implemented | Owner-authorized, explicitly confirmed, concrete-instance execution of advertised SPS30 cleaning or CO2 expert maintenance under `MAINT-012`. |
| `POST /api/time/synchronize` | Implemented | Owner-authorized, non-persistent synchronization of MCU UTC from the bundled browser through the station-owned wall-clock service. |

The exact inventory, diagnostic, and maintenance subroutes are fixed with their implementation slices
because the owning service contracts, not the Web client, define their operations.

### Diagnostics overview

Read `GET /api/diagnostics/overview` for current device rows and service diagnostics
(`DEC-219`). Check each section for `null` before use.

The overview embeds the existing read-only JSON shapes as `assessment`, `devices`, `maintenance`, `network`,
`mqtt`, `light`, and `time`. `station_copied_ms` and `runtime_copied_ms` identify when the two source
groups were copied on the current boot. A missing group stamp is `null`. Assessment, device rows and maintenance
share the station copy, and maintenance also reads its separate submission observer. Network, MQTT,
light and time share one runtime copy. The stamps describe the Web copy boundaries. The timestamps
inside each section still describe its own measurements and operations. Startup states are preserved.

Failure to capture one section leaves the other sections usable. A request returns retryable `503`
when neither group can be copied. Encoders stream their bounded fields after releasing the copy locks.
The same URI and authority checks apply on LAN and captive access.

### Significant-event representation

`GET /api/diagnostics/events` returns `revision`, fixed `capacity`, retained `count`, saturating
`overwritten`, and `events[]` in chronological order. Every event contains sequence and monotonic
`timestamp_ms`; stable `category`, `severity`, and `event` names; nullable current/previous/preferred device
identities; nullable capability and lifecycle transition; common symbolic operation status/context, attempted
I/O operation, and numeric detail; and a reconciliation count object only for inventory enrollment/reconciliation records.
Unused typed fields are JSON `null`, not ambiguous sentinel strings. Maintenance records additionally carry the
typed `operation`. The bundled Diagnostics view may
reverse the bounded array to show the newest event first and may join a device identity to the current
`StationModel`; firmware event ownership and meaning do not move into the client.

The current event vocabulary distinguishes lifecycle, recovery, inventory, source selection, and maintenance
outcomes. In particular, `source.fallback` and `source.restored` name canonical-selection
changes independently of `sensor.state_changed`, `sensor.failed`, or `inventory.device_unavailable`.
Measurement samples, repeated ordinary acquisition failures below a lifecycle transition, and raw
competing values do not enter this ring.

### Status assessment presentation

The Status client does not display profile modification/exclusion metadata. It omits the recommendation
panel when `attention.overall.available` is true and `attention.action` is `none`, without hiding loading,
unavailable assessment, or independent system-health warnings. API profile metadata and action values are
unchanged (`DEC-177`); visibility is decided from typed fields, not the English recommendation text.

### Driver-input diagnostics representation

`GET /api/diagnostics/driver-inputs` returns an explicit `starting` state with an empty array until the
station task publishes the first complete input view. A ready response contains monotonic `captured_ms`
and one `inputs[]` record for every descriptor declared by the configured live drivers. Each record contains:

- target instance/family/model/bus/address and the input capability;
- stable purpose, required/optional policy, accepted-quality policy, maximum age, and minimum application interval;
- current `missing`, `pending`, `active`, `stale`, `rejected`, or `apply_failed` state;
- the driver's last common symbolic operation status/context, attempted I/O operation, and bounded native detail;
- the most recent `last_application` outcome: `none`, physical `applied`, encoded-value `unchanged`, or
  `staged` (cached by the driver for a later measurement command, not yet sent);
- nullable last-observed and last-successfully-applied monotonic times;
- nullable last-successful producer and bounded physical-source identity list.

The bundled Diagnostics client combines `last_application` with `last_applied_ms`: it states explicitly that no value
has ever been applied, that a value was physically applied and when, or that the current value was already applied and
therefore required no new device command. `staged` explicitly means prepared but not yet carried by a
measurement command; historical successful application remains separately visible. It does not present
`unchanged` as absence of prior application. SGP4x sends both canonical T/RH inputs together or both
manufacturer defaults; sending defaults does not invent new canonical-input application evidence.

The station task is the sole reader of live driver views. It creates one self-contained value copy sized
from `kDriverInputCapacity`; the HTTP task copies that value under the existing short station mutex and
never calls a driver. A later missing, stale, rejected, or failed application does not erase the last known
successful provenance. The route exposes neither candidate values nor stored secrets, persists nothing,
and does not configure, calibrate, or invoke maintenance on a sensor.

### Inventory-diagnostics representation

`GET /api/diagnostics/inventory` returns `state: "starting"`, nullable metadata, and empty device arrays
until the station task publishes a coherent snapshot. A ready response contains:

- monotonic `captured_ms` plus repository load status, nullable accepted generation, and numeric storage detail;
- current system-control state/status, nullable authoritative base generation, proposal flag and device count.
  `proposal_id` is a fresh positive JSON-safe integer and `expires_ms` is the monotonic deadline.
  Both fields are zero without a proposal.
- an observation kind of `current_discovery` or `rescan_proposal`, nullable reconciliation status, and complete
  accepted/observed/matched/missing/replaced/additional counts;
- `accepted[]`, where every record contains the authoritative expected identity, nullable
  `matched`/`missing`/`replaced` classification, and the corresponding observed identity when present;
- `additional[]`, containing positively identified devices outside the accepted set.

Each device identity carries stable instance identity, driver family, manufacturer/model, nullable complete
manufacturer serial, nullable firmware version, bus/address, and declared capabilities. Numeric manufacturer
serials use the same lossless hexadecimal string representation as instance identities; text serials remain
escaped JSON strings. No credential, persisted record encoding, raw competing measurement, or sensor-private
state is included.

The station task constructs the value only from complete accepted and observed sets. Starting a controlled
rescan updates control state while retaining the previous coherent observation; no partial scan is published.
After discovery completes, a changed complete set is labelled `rescan_proposal` and remains non-authoritative
until the owning inventory service accepts it. The HTTP task copies the self-contained profile-sized value under
the existing short station mutex and neither re-runs reconciliation nor calls discovery, storage, or
`SystemControl`. This read route cannot start, accept, reject, or persist a rescan.
The station retries the latest inventory snapshot if the bounded copy misses its lock deadline, including
while acquisition continues during the owner's decision. A late bulk read cannot overwrite a more recent inventory
read published by the browser's rescan observer.

## Implemented current-station representation

The Web build embeds five gzip resources. `GET /` uses `Cache-Control: no-cache` and an
`ETag` derived from the compressed HTML. An exact `If-None-Match` returns HTTP 304.
Vite fingerprints the JavaScript, CSS, local SVG sprite (`UI-039`) and site icon under
`/assets/`. These four URLs use `Cache-Control: public, max-age=31536000, immutable`.
The HTML references the same `brand/favicon.svg` artwork for browser tabs and the
`Enenra` Home Screen shortcut. Older browsers without SVG icon support may show a default icon.

`GET /api/station` has this exact top-level shape. Monotonic values are milliseconds; age is computed at
request time and becomes `null` when monotonic ordering cannot be established.
Its entity tag is `"station-<16-hex-boot-id>-<generation>"`, including generation zero during startup.
The boot identifier prevents a repeated generation on a later boot from validating an older snapshot.
The Web adapter may coalesce complete intermediate generations published less than 100 ms apart.

| Field | Type and meaning |
|---|---|
| `state` | `"starting"` when no complete model is published, otherwise `"ready"`. |
| `generation` | Complete `StationModel` publication generation; zero in startup state. |
| `created_ms`, `age_ms` | Model monotonic creation time and current age, or `null` in startup state. |
| `attention` | `null` during startup; otherwise overall availability/level/quality/reason, stable `factor`, `action`, presentation text, and `profile` identity (`id`, `base_factory_version`, `configuration_generation`, `modified`, and `excluded_factors[]` in canonical factor-ID order). |
| `summary` | `null` during startup; otherwise a catalogue-ordered array of `{metric, group, proxy}` from the shared primary-summary selector. Only eligible observed/expected capabilities participate; expected but unavailable readings retain their ID/group. Alternatives appear at most once. |
| `faults[]` | `{model, state, hardware_fault}` for each failed, unavailable or degraded device, or one reporting a hardware fault. Empty during startup and when no device needs attention. |
| `metrics[]` | Canonical capability ID, typed value or `null`, catalog unit, static presentation `group`/`show_in_summary`, acquisition time/age, quality/reason, selected physical-source identity, and nullable `assessment`. |

Instance/source identities are fixed hexadecimal strings. This route does not stream raw competing
measurements or driver-private fault traces. JSON string escaping is performed by the allocation-free
encoder. The target copies one stable bounded station snapshot before streaming it.

`metrics[].group` is `gases`, `particles`, `microclimate` or `auxiliary`; it classifies the capability,
not the current tile layout. `show_in_summary` is static eligibility for both Web Status and the
primary physical display (`UI-040`). The shared selector checks this flag before its existing
CO2/eCO2 and VOC Index/tVOC alternatives. A true flag does not imply current presence or selection;
a false flag does not remove the reading from `metrics[]`, diagnostics, history, assessment or MQTT.
These fields come from the single presentation catalogue and are not persisted or copied into model
and history records. They are not runtime settings or a second source-preference policy.

`metrics[].assessment` is the existing contributing evaluator result as
`{available, level, quality, reason, factor}`. It is `null` for capabilities not participating in the active
assessment, including eCO2 and the unused VOC alternative. PM2.5/PM10 and temperature/humidity retain
their individual results before domain combination. Windows, dwell, exclusion and provisional quality
are unchanged: a band is an evaluator result, not a new comparison of the currently displayed number.
Source `quality/reason`, proxy identity and accepted-device faults remain separate.

The Status summary renders the catalogue groups (gases, particles, microclimate and auxiliary) and omits
empty groups. Web Microclimate uses the shared temperature and humidity selection.
Gases include CO2 and independent NOx/formaldehyde.
Unsupported/unaccepted capabilities do not gain a tile just because
a driver was compiled; accepted but unavailable readings retain an explicit empty state. The main
summary suppresses stale/invalid numeric values. Gases, Particles and Microclimate headings show one
catalogue icon each. Reading headers show applicable quality hints and evaluator results. Tapping outside
a reading hint dismisses it, including when opening a different hint. Larger
groups wrap responsively instead of dropping readings. Physical source identity is available through Diagnostics. The summary uses the icon catalogue
and stock daisyUI cards/badges. Sparklines, including temperature and humidity, request
only selected supported IDs with `buckets=36`, sequentially, at entry
and no more often than every five minutes while continuously visible. Leaving/hiding aborts the suffix
work. In-app navigation retains selected suffixes, validators and deadlines in memory.
Returning to the browser tab revalidates the rendered series immediately with their ETags.
An explicit retry after a failed read makes only that series due. An isolated sample keeps
the collecting message until two adjacent samples can form a line.
Gaps are null. Adjacent sampled intervals share one monotone curve, and limited-quality intervals use
a dashed stroke. Color uses the selected metric's current profile bands. Current readings and assessments continue independently if
history fails. Compact plots omit grid lines.
The separate 24-hour chart loads on disclosure. Loading, empty and retry feedback stays inside the
reserved plot frame so the open accordion row keeps its height.

An empty startup response is retried when the selected canonical metric first becomes current.
Per-series ETags and browser-monotonic refresh deadlines survive readiness transitions, so this
first-data read does not refetch already populated series or postpone their existing refresh deadline.

### Room-condition assessment diagnostics

The overview field `assessment` contains `state`, `evaluated_ms` and `domains`.
Before station publication, `state` is `starting` and the other fields are `null`.
When `ready`, `evaluated_ms` is the evaluator's monotonic timestamp and `domains` contains
exactly `co2`, `particulate`, `voc`, `nox`, `formaldehyde` and `comfort`. Each domain has
`available`, `level` (nullable), `quality`, `reason` and `factor` (`none` when no factor applies).
Availability means a level exists and can include a provisional result with reason `warming_window`.
The Web client reads this on entry to Diagnostics and on Refresh.

The Diagnostics overview returns `devices[]` with identity, lifecycle, last successful reading time,
acquisition errors and `device_status`. Both `last_success_ms` and `last_success_age_ms` are null
before the first accepted acquisition. A success at zero is valid. An age is null if its timestamp
is later than the observation. The status field is present for every driver:

| Field | Type and meaning |
|---|---|
| `supported` | `true` only when this driver exposes a manufacturer status/error read that is safe and non-disruptive in the maintained operating mode. |
| `available` | Whether the most recent attempted status read produced a valid register snapshot. |
| `checked_ms`, `age_ms` | Monotonic time and request-time age of the last attempt, or `null` before any attempt/when unsupported. |
| `last_error` | Typed `status`, `context`, `io_operation`, and native numeric `detail` for the status path itself. |
| `raw_status`, `fault_mask` | Complete decoded register and the driver-known hardware-fault subset; both retain the last successful values after a failed read and start at zero. |

At present SPS30 is the only supported runtime hardware-status source. `supported=false` is not a device fault and
ordinary acquisition and lifecycle evidence remains available for every driver.
A confirmed SPEED warning degrades otherwise valid PM. LASER or FAN invalidates PM immediately.
Only a new measurement after a clean status reading can restore valid quality.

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
| `active`, `default` | Typed non-secret values. Network and evaluator profiles are owner-decoded into their JSON contracts rather than exposing persisted bytes. Both fields are always `null` for a secret. |
| `configured` | `true`/`false` only for a secret and `null` otherwise. It reveals no secret length, bytes, default, or recoverable representation. |

The target validates the active snapshot and copies public values and configured markers under a
bounded mutex. It releases the mutex before streaming through the shared HTTP buffer. The registry descriptor
storage is immutable and borrowed for the server lifetime. Generic scalar projection is type-driven;
every structured setting requires an explicit owner-aware projection, so adding one cannot silently leak
its internal persistence format.

`evaluator.attention_profile` is one expert, non-secret, live structured value. Both `active` and
`default` have this complete shape; arrays preserve the displayed order and contain no optional fields:

```json
{
  "carbon_dioxide": [800, 1000, 1500],
  "tvoc": [200, 600, 2000],
  "voc_index": [150, 250, 400],
  "nox_index": [20, 150, 300],
  "pm2_5": [15, 37.5, 50],
  "pm10": [45, 75, 100],
  "formaldehyde": [40, 80, 100],
  "temperature": [12, 16, 18, 24, 27, 30],
  "relative_humidity": [20, 25, 30, 50, 60, 70],
  "recovery_margin": [50, 2, 5, 10, 50, 0.5, 3, 0, 0],
  "particulate_window_seconds": 300,
  "worsening_dwell_seconds": 30,
  "recovery_dwell_seconds": 120,
  "factor_order": [
    "pm2_5", "pm10", "formaldehyde", "carbon_dioxide", "nox_index", "voc_index", "tvoc",
    "humidity_high", "humidity_low", "temperature_high", "temperature_low"
  ],
  "factor_actions": [
    "reduce_particle_sources", "reduce_particle_sources",
    "reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows",
    "improve_ventilation_if_outdoor_air_allows",
    "reduce_combustion_sources_and_ventilate_if_outdoor_air_allows",
    "reduce_voc_sources_and_ventilate_if_outdoor_air_allows",
    "reduce_voc_sources_and_ventilate_if_outdoor_air_allows",
    "reduce_humidity", "increase_humidity_cautiously", "cool_room", "warm_room"
  ]
}
```

The increasing arrays are `good/fair/poor` upper boundaries. Temperature and RH arrays are
`low_very_poor/low_poor/low_fair/good/high_fair/high_poor` boundaries. Recovery margins are ordered
CO2/PM2.5/PM10/formaldehyde/TVOC/temperature/RH/VOC Index/NOx Index. Index thresholds are whole points from 1 through 499,
leaving all four levels reachable inside the source domain 1-500. Index recovery margins must also keep
`good_upper - margin >= 1`. Both indices use the common dwell settings; their factory recovery margins are zero.
Formaldehyde thresholds are finite, strictly ordered values within 0–2000 ppb. They and the recovery margin are
configurable, while the 30-minute/30-bucket window is fixed product semantics and therefore has no API field.
`factor_actions` uses `none` to exclude a factor from both assessment and advice, or the factor's only
compatible factory action to enable both. It is not a recommendation-only mute. The table uses the fixed canonical factor order shown by the factory
`factor_order` above, independently of the active priority permutation. The parser requires every field exactly
once and validates the complete object under `AQI-019`; persisted codec bytes are not a Web contract.

The Settings page displays ordinary descriptors by default and reveals expert descriptors only through
an explicit local disclosure toggle. Within one revision, toggling Expert preserves preference
drafts, coordinates, MQTT and weather intervals and the IP/time draft. It clears the device
password confirmation in these forms. Hidden edits stay out of the submission.
A new revision refreshes fields whose accepted values changed and preserves
edits to other non-secret fields. Passwords and write-only key drafts are cleared. Network and MQTT use separate forms over the same active
revision and do not turn the generic descriptor list into a second settings owner. MQTT settings are one
atomic draft for enabled, broker host/port, optional username, write-only password, and expert cadence.
An empty password draft preserves the stored secret; an explicit clear operation writes an empty secret.
Neither the client nor any read response can retrieve the former value. The provisional Device
preferences form includes `system.location.latitude` and `system.location.longitude` as one block.
Both must be set on initial configuration. Reads return `null` for unset coordinates and decimal
numbers once configured. The same mutation may include an explicitly adopted `system.time_zone`
suggestion. Weather's form groups `weather.enabled`,
`weather.provider`, `weather.refresh_interval` and the selected provider's optional credential update.
For a fixed-interval profile, the expert form shows the profile interval and omits the shared
preference from its mutation.
The initial keys are `weather.weatherapi.api_key` and `weather.yandex.api_key`. Both are write-only and
accept up to 256 printable ASCII bytes. Read responses expose only the configured flag. Omit a key to
keep it, or write an empty value to clear it when that provider is inactive. A profile whose protocol
is unavailable may be staged with Weather disabled. Enabling requires an available profile, configured coordinates,
and a non-empty key if that profile requires one. This grouping
is temporary UI composition rather than a stable private-API hierarchy. The
[responsive layout](DECISIONS.md#web-navigation-and-disclosures-dec-250) uses the same forms
at every width. The Wi-Fi setup and unset-password actions open the
corresponding Settings row and focus its summary.

Expert disclosure also reveals one evaluator-profile editor. Threshold groups, PM window/dwell, recovery
margins, factor priority, and factor participation remain one browser draft and one authorized
mutation. Restore factory values selects the exact `default` object and uses the same transaction; it is not a
second reset endpoint.

## Implemented startup/system-health representation

`GET /api/diagnostics/system` exposes one fixed `SystemHealthSnapshot`. Its top-level `revision` changes
only when the published startup/system state changes; `uptime_ms` is sampled from target monotonic time at
request serialization. `status` is `starting`, `healthy`, `degraded`, or `failed`; `issue` is the stable
worst actionable reason, currently one of `none`, `project_storage_unavailable`,
`configuration_unavailable`, `configuration_safe_defaults`, `authentication_unavailable`, `inventory_unavailable`,
`inventory_mismatch`, or `station_unavailable`.

`subsystems` has these fixed members:

| Member | Fields and meaning |
|---|---|
| `project_storage` | Symbolic status plus bounded adapter-native `detail`; no partition contents or key material. |
| `configuration` | Status, exact initialization outcome or `null`, repository load result, active generation, and bounded storage detail. A usable in-RAM default generation does not hide a rejected stored record: `ready_safe_defaults` remains degraded with `configuration_safe_defaults`. |
| `authentication` | Secret-free status, `starting`/`open`/`configured`/`failed_closed` authority, and bounded storage/crypto details. The target projects current authorization-service state at request time so a successful password transaction immediately changes this representation. |
| `inventory` | Status, load/reconciliation result, accepted generation, storage detail, and accepted/found/matched/missing/replaced/additional counts. It carries no encoded inventory record. |
| `station` | Startup status only. The Diagnostics overview carries device lifecycle and errors. |

The initial snapshot can represent authentication as `starting`. The target initializes
the credential service before HTTP startup. A live read projects an absent verifier as
`open`, a valid one as `configured`, and an uninitialized or failed service as `failed_closed`.
Other subsystems may still make the overall status `starting`.

Failed project storage outranks dependent configuration, authentication, inventory and station failures. A blocking subsystem
failure outranks a degraded but usable configuration or inventory; otherwise configuration fallback
outranks an inventory mismatch. The Web Status page renders every non-healthy summary as a prominent
system alert above the independent environmental recommendation. It explains the exact configuration
load category (`invalid`, `corrupt`, `incompatible`, or `storage_error`) without exposing stored data.
This read-only interface cannot start recovery or reinitialization.

## Implemented platform/resource representation

`GET /api/diagnostics/platform` captures one fixed `PlatformDiagnosticsSnapshot` in the HTTP task only
when requested. It has no entity tag because heap and task-stack evidence can change without a published
domain revision. `Cache-Control: no-store` prevents a browser or intermediary from substituting stale
resource data. The route performs no persisted read, sensor operation, allocation, recurring sampling,
or mutation and exposes no credential, verifier, key material, network profile, or raw memory contents.

The top-level members are:

| Member | Fields and meaning |
|---|---|
| `uptime_ms` | Request-time monotonic uptime. |
| `build` | Project/version, dependency-aware UTC image `compiled_date` (`YYYY-MM-DD`) and `compiled_time` (`HH:MM:SSZ`), exact ESP-IDF version, application ELF SHA-256, and selected board-profile name. The timestamp identifies the image and never establishes operational wall-clock validity. A true no-op incremental build retains the existing timestamp and image. |
| `platform` | Fixed ESP32-S3 target, core count, silicon revision, configured CPU clock, and symbolic plus native numeric reset reason. |
| `resources.internal_heap`, `resources.psram` | `present`, current/total/minimum-free/largest-block bytes, current and lifetime-peak used percentages. An absent PSRAM pool reports `present: false`. Core correctness remains independent of PSRAM. |
| `resources.web_task_stack` | Configured HTTP-task stack, lifetime minimum free bytes and peak used percentage. ESP-IDF reports this high-water value in bytes. |
| `resources.web_task_execution` | Request-time HTTP task `affinity_core` (`0`/`1`, or `-1` for unbound), `observed_core`, and effective `priority`. These are scheduler facts, not CPU utilization. |
| `resources.weather_worker` | `available`; when available, configured stack bytes, lifetime minimum-free bytes, peak-used percentage and `task_execution` (`affinity_core`, last `observed_core`, effective `priority`) for the static Weather transport worker. It is resource/placement evidence, not request state or CPU utilization. |
| `resources.mqtt_worker` | Same stack/placement contract for the static MQTT owner worker; distinct from the SDK MQTT protocol task. |
| `resources.gui_task` | Same stack/placement contract for the selected LVGL task, sampled by the station once per completed observation window after the GUI starts. |
| `resources.station_loop` | `available:false` until the first completed 30-second window; otherwise window duration, cycle count, total/maximum serialized pass wall time, maximum scheduler lateness, wall-time share, and the station task's lifetime stack high-water evidence captured when the window closed. It is explicitly not CPU utilization. |
| `resources.station_loop.task_execution` | Same execution fields for the station task, captured only when the completed window closed; omitted before the first window. Effective priority can transiently include kernel priority inheritance, so it is not a declaration of configured base priority. The accepted base layout is `DEC-175`. |
| `features` | Exact compiled sensor-driver capacity and booleans for station, network, trend history, Web, MQTT telemetry, RGB, and protected project storage. |

For each heap pool, ESP-IDF sums the lifetime minima of eligible regions. The regions can reach
their minima at different times, so the sum and the derived peak-used percentage are conservative.
Use workload-timed free-byte samples with this low-water evidence when evaluating the reserve.

The browser reads this route while Technical details is open and the page is visible. System health keeps
its independent revision polling so stable storage/configuration/inventory faults remain visible on both
Status and Diagnostics without forcing mutable resource data into the cacheable system-health response.

## Implemented ambient-light diagnostics representation

The overview field `light` is a public, no-store, bounded local-system observation (`LIGHT-004`/`005`).
It returns `model`, `state` (`disabled|initializing|operational|unavailable`), `identified`, numeric
`device_id`, and `current`. Nullable `sample` contains fractional `lux`, 16-bit `raw`, `saturated`, and
monotonic `age_ms`. Saturation is a lower-bound caveat, not failed acquisition. A retained sample is not
current after a failure or after three seconds. Zero lux is darkness, not missing data.
`last_error` and nullable `last_failure.error` contain the existing `status`, `context`, `operation`, and
numeric `detail` vocabulary; `last_failure.age_ms` and saturating `error_count` survive recovery until
reboot. The disabled build returns disabled/no sample, not a missing-inventory alarm. Reading this route
does not trigger I2C. The live Diagnostics overview includes this snapshot. No credentials,
history, control, or persistence is exposed.

## Implemented MQTT diagnostics representation

The overview field `mqtt` contains the runtime-enabled flag, publisher `state`, `session_usable`, typed
`last_error`, nullable last-publication generation/time/age, and lifetime connection, disconnection, and
publication-failure counters. A disconnection is counted once when an established usable session becomes
unusable, whether ESP-IDF reports `ERROR`, `DISCONNECTED`, or both for the same loss. Publisher state is
`disabled`, `waiting_for_network`, `waiting_for_time` (station IP available, shared UTC invalid), `connecting`,
`connected`, or `fault`; target-native details are bounded numeric evidence rather than broker text.
An asynchronous retry handoff does not clear an observed failure. An unexpected disconnection is
`fault` with `unavailable` unless a more specific error was already recorded. Error evidence remains
through the retry delay and connection attempt, and clears on a confirmed connected session or successful
local send. On the target, `last_publication` advances after the worker's direct QoS-0 send succeeds.
QoS 0 has no broker acknowledgment. The Web page identifies an unusable failed session as a broker-connection outage
with automatic retry; zero publication failures does not mean that the broker is connected.

The response deliberately omits broker host/port, username, password, device identity, and topics. It is
an operational observation only: it cannot enable MQTT, retry a session, acknowledge an error, or alter
publication pacing. The live Diagnostics overview includes this snapshot.

## Implemented network diagnostics representation

`GET /api/diagnostics/network` returns one coherent copy of the existing network runtime rather than polling
or mutating the radio in the HTTP task. `station` contains configured state, the accepted public SSID,
`dhcp`/`static_ipv4` assignment, nullable usable IPv4 address, and public hostname/mDNS name. Station state is
`disabled`, `connecting`, `connected`, `reconnect_wait`, or `fault`.

`captive` contains AP availability, the bounded captive state, connected-client count, and candidate-trial state.
`recovery` contains the latest symbolic failure plus native numeric detail, reconnect-attempt count, nullable
absolute/remaining monotonic next-action times, and dropped platform-event count. The current captive vocabulary is
`inactive`, `captive_available`, `candidate_connecting`, `candidate_usable_ip`, `successful_handover`, and `closed`.
The accepted SSID is intentionally shown as public network identity; saved/candidate passphrases, the captive
passphrase, owner secret/verifier, BSSID, and platform-native structures cannot enter this snapshot or response.

The endpoint is observational only and duplicates neither trial outcome ownership nor mutation authority from
`/api/network/configuration-operation`. The live Diagnostics overview includes the network snapshot.

## Implemented system-time representation

`GET /api/diagnostics/time` returns `validity`, current accepted `source`, `time_zone`,
`catalog_version`, request-copy `captured_ms`, nullable `utc_unix_seconds`, and
`last_synchronization`. The nested object contains the last result and attempted source, nullable last
successful UTC/age, nullable attempt age, and platform detail. A failed later attempt is visible without
discarding previously valid UTC. Each boot starts with source `none` and validity `unavailable`.
Successful synchronization sets the source to `sntp` or `manual`. Unavailable UTC and ages use JSON `null`.

The browser formats current UTC and chart anchors with the supplied accepted IANA zone. Formatting failure
in a browser's own timezone implementation is a presentation failure and falls back to unavailable or a
relative chart axis; it neither changes the device setting nor reinterprets wall-clock validity.

`GET /api/time-zones` returns `catalog_version`, `count`, and the complete sorted `zones` array. The
Settings client loads it on demand and renders `system.time_zone` as a native selector, so an ordinary
configuration transaction cannot originate a misspelled or otherwise unknown name. Settings shows the
current zone and fetches the catalogue when the user selects Load time zones. It reuses the loaded list
for the lifetime of the app. A failed read leaves the current zone visible and offers another load.
Settings also offers an explicit retry for configuration and wall-clock read failures. Leaving Settings
aborts an in-flight page read, including the catalogue.

If SNTP has no initial synchronization after 60 seconds with usable station IP, the network and
time projections report a timeout. The SDK keeps retrying, and a later synchronization clears the
failure. The shared clock retains any already-valid UTC source.

### Manual wall-clock synchronization

`POST /api/time/synchronize` uses the common mutation guard and owner authorization with a 256-byte body. Its exact
request object is:

```json
{
  "utc_unix_seconds": 1800000000,
  "client_request_id": 601,
  "owner_password": "<current system password>"
}
```

`owner_password` is omitted while owner authority is open. UTC and correlation values are required exact integers;
UTC is bounded inclusively to `946684800..7258118399` (calendar years 2000..2199), and the correlation value is
non-zero and JSON-safe. Unknown, duplicate, missing, malformed, trailing, and over-capacity values are rejected
before authorization. After authorization the HTTP task reserves one fixed depth-one mailbox and returns
`202 {"status":"accepted","request_id":<n>,"client_request_id":<n>}` before releasing the secret-free request.
A failed response cancels the reservation. Only the station task may call the wall-clock service; the HTTP task
cannot set platform time, modify configuration, or persist state.

`GET /api/time/synchronization-operation` returns the latest volatile observer:

```json
{
  "state": "succeeded",
  "status": "applied",
  "request_id": 1,
  "client_request_id": 601,
  "requested_utc_unix_seconds": 1800000000,
  "started_ms": 1200,
  "completed_ms": 1201,
  "detail": 0
}
```

State is `idle`, `queued`, `running`, `succeeded`, or `failed`. Status is `none`, `applied`,
`invalid_time`, or `platform_error`. The observer and request are never persisted.
Only a new SNTP success changes the shared source from `manual` to `sntp`.

Settings displays the shared time in the configured IANA zone and offers only “Synchronize from this browser”. It
captures browser UTC at activation, contains no free-form calendar editor, clears the password draft after
submission, and uses the same receipt and observer lifecycle as maintenance. It waits up to three
seconds for the receipt while observing the result at 2 Hz. It correlates the client identifier and the
station identifier when known. A terminal observation ends polling. After 15 seconds of monotonic
observation, including repeated active results, the browser reports an unknown outcome and refreshes
the time view. Invalid input returns `400 invalid_request`; failed/missing authorization returns
`401 authentication_failed`; throttling returns `429 too_many_requests`; an active operation returns
`409 operation_in_progress`; bounded service failures return `503 temporarily_unavailable`; oversized input returns
`413 request_rejected`. Common `403`/`405`/`415` mutation-guard mapping is unchanged.

## Current-state polling

The shared visible polling scheduler owns timers, visibility wakeups and read cancellation. Each resource
sets its own cadence and retry delay. A 304 preserves the last accepted snapshot and its scheduling state.

The browser polls `GET /api/station` on visible Status no more often than once per second.
Leaving Status suspends this poll and lets an accepted read finish. It sends the previous
entity tag and accepts `304 Not Modified`; it never starts another poll while one is outstanding. A hidden
page suspends scheduling new polls but lets an already accepted short read finish instead of resetting its
TCP socket. Network/server failure uses bounded backoff and returns to the ordinary cadence after success.
Each API read has a ten-second total deadline through body consumption; a stalled read is aborted and the
ordinary retry/refresh flow becomes usable again. Visibility changes do not cancel healthy in-flight reads.
The browser displays connection and model readiness independently. On returning to Status the previous
snapshot is marked as such until a successful read or 304. When a status read fails, it labels
the retained condition, measurements, and advice as belonging to the last received snapshot. Its receipt
time comes from the browser and stays unchanged on a `304`, which confirms connectivity.
SSE, WebSocket, and long-polling are outside this release because
polling already matches the current-model publication contract and needs less server state.

System health is fetched independently so a temporarily unavailable diagnostic route cannot suppress a
fresh station generation. It polls once per second only while startup is incomplete, then every 30
seconds, uses its own entity tag, never overlaps itself, suspends while hidden, and applies the same capped
retry backoff. This state is small and changes rarely; it is not folded into the 1 Hz station payload.

Diagnostics reads the overview on entry and ten seconds after each completed read while visible. A failed
read retains the last overview and its browser receipt time, shows that retry is automatic, and backs off
to at most 30 seconds. Only one overview read can be in flight. Leaving Diagnostics aborts it; hiding the
tab suspends scheduling. The Technical details disclosure loads platform, inventory, driver inputs
and events in order after the first overview attempt. The next cycle starts ten seconds after completion.
If any read fails, its panel retains the last response and retries with the group after 20 seconds,
then 30 seconds on repeated failures. A successful cycle restores the usual interval.
Closing the disclosure, leaving Diagnostics or hiding the tab cancels the cycle. Returning to a visible
open disclosure triggers an immediate read. Inventory shares publication order with operation reads. Sequential detail
reads match ESP-IDF's synchronous HTTP task. Weather and system health retain their independent polls.
Accepted user-initiated inventory and manual-time operations poll only
their own observers at 2 Hz until station-task admission or a terminal result. An inventory rescan temporarily
refreshes only the inventory snapshot at 750 ms until a complete proposal, restart-required state or a newer
idle snapshot with status `unchanged` is observed. The UI reports a timeout after 30 seconds.
Its non-secret session correlation survives station-task admission so a missed transient restart state or browser
reload can still reconcile the authoritative result. Manual time uses its separate 15-second observation bound.
Inventory observation also has a 15-second monotonic bound, including failed reads and restart reconciliation.

## Implemented inventory-control transactions

`POST /api/inventory/rescan`, `POST /api/inventory/accept`, and `POST /api/inventory/reject` use the common
mutation guard and accept at most 512 bytes. A rescan takes this body.

```json
{
  "expected_generation": 7,
  "client_request_id": 301,
  "owner_password": "<current system password>"
}
```

`owner_password` is omitted while owner authority is open. The two non-secret integers are required, non-zero where
applicable, and within the lossless JSON integer range; unknown, duplicate, missing, malformed, trailing, and
over-capacity values are rejected before authorization. `expected_generation` is the complete authoritative
generation rendered by Diagnostics. Rescan compares it with the current repository generation. Accept and reject
require the additional field `proposal_id` from the displayed control snapshot. Rescan rejects that
field. The station compares both generation and proposal ID after checking the five-minute monotonic
expiry. A mismatched proposal on the same base returns `invalid_state`. No browser timer authorizes
a decision. The visible panel rechecks expiry with up to four reads, including transient failures.

After authorization the HTTP task reserves one fixed depth-one mailbox and responds with
`202 {"status":"accepted","request_id":<n>,"client_request_id":<n>}` before releasing the command. A failed
response cancels the reservation. Only the station task reads the mailbox and calls `SystemControl`; HTTP never
discovers devices, mutates the accepted inventory, changes topology, or restarts the device. The station task's
existing executor quiesces acquisition, performs complete discovery/reconciliation, commits an accepted proposal,
or discards a rejected proposal. New/replacement devices remain diagnostic-only until that complete commit.

`GET /api/inventory/control-operation` returns:

```json
{
  "command": "rescan",
  "state": "accepted",
  "status": "accepted",
  "request_id": 1,
  "client_request_id": 301,
  "expected_generation": 7
}
```

`state` is `idle`, `queued`, `accepted`, or `rejected`; rejected status is `generation_conflict`, `invalid_state`,
or `no_authoritative_inventory`. This projection confirms admission into the owning control state, not completion
of I2C discovery, persistence, or restart. The complete public inventory snapshot is the sole completion/proposal
view. Invalid input returns `400 invalid_request`; failed/missing authorization returns `401 authentication_failed`;
throttling returns `429 too_many_requests`; a queued submission returns `409 operation_in_progress`; bounded
service/lock failures return `503 temporarily_unavailable`; oversized input returns `413 request_rejected`.
Common `403`/`405`/`415` mutation-guard mapping is unchanged.

During diagnostics-only startup, an unavailable inventory executor returns `503 temporarily_unavailable`
with `Retry-After: 1` before admitting an inventory operation.

Diagnostics shows Rescan only for an authoritative idle generation and shows Accept/Keep-current only for a complete
proposal awaiting decision. It explains measurement pause and restart effects, clears the system-password draft after
every transmitted attempt, and keeps only non-secret correlation metadata in browser session storage so a reload can
resume observation. Matched accepted devices resume acquisition after discovery. A rejection or expiry
discards the proposal without a restart or storage write. After acceptance the device restarts for a verified replacement or an uncertain write.
Only a definite write rejection with the previous generation verified keeps the decision open.
The admission observer is volatile and resets on restart. If a request already has its `202` receipt and the observer disappears, the client
refreshes the authoritative inventory: an advanced generation confirms acceptance, the unchanged idle generation
confirms Keep-current, and a complete proposal confirms rescan. Ambiguous combinations remain explicit failures rather
than inferred success. The client observes acceptance through verification or restart. If a valid old generation
survives a failed write, Diagnostics reports the failure and leaves the proposal available. If verification
cannot establish authority, the station restarts without repeating the write. A completed restart is confirmed
through the authoritative inventory read. Accept replaces the complete record atomically; Keep-current discards only the RAM proposal and
preserves the former generation. Neither action is live hot-plug adoption.

## Implemented sensor-maintenance transaction

`GET /api/diagnostics/maintenance` joins one station-task-owned capability snapshot with the same current
`StationSnapshot` device identities and health used by presentation. Until both are available it returns
`{"state":"startup","captured_ms":0,"devices":[],...}`. A ready response contains one `devices[]` record per
live driver with identity, `operations[]`, and current `maintenance`: eligibility, operation, state, common typed
result including attempted I/O operation, and monotonic request/start/completion/deadline times. Drivers that advertise no operation remain explicit
and the bundled client filters them from action controls. The top-level `control` object is the latest volatile
correlated submission with `idle`, `queued`, `accepted`, `running`, `succeeded`, `failed`, `busy`, or `unavailable`
state. The response contains no owner password, persisted history, calibration data, or raw measurement.

`POST /api/maintenance/execute` uses the common mutation guard, system-password authorization, a 512-byte body
limit, and this exact request shape:

```json
{
  "instance": "0xA123B456C789DEF0",
  "operation": "fan_cleaning",
  "client_request_id": 401,
  "owner_password": "<current system password>"
}
```

`owner_password` is omitted while authority is open. `instance` is exactly `0x` plus 16 hexadecimal digits;
the client correlation value is non-zero and JSON-safe. Unknown, duplicate, missing, trailing, invalid-operation,
and over-capacity input is rejected. Authorization reserves one depth-one mailbox and returns
`202 {"status":"accepted","request_id":<n>,"client_request_id":<n>}` before releasing the typed request to
the station task. Failed response transmission cancels the reservation. Only station orchestration routes the
request to the matching live driver; the HTTP task cannot invoke a sensor or infer eligibility.

The allowlist contains SPS30 `fan_cleaning`, SCD30/SCD4x `set_automatic_self_calibration` and
`forced_recalibration`, and SCD4x-only `factory_reset`. Expert requests additionally require both
`value` (unsigned integer) and `confirmed: true`; cleaning rejects these extra fields. ASC accepts
0/1, FRC uses ppm within the advertised driver bounds, and reset requires zero. No reference default
is supplied. Missing confirmation/value, fractional/negative/overflow values and wrong-operation
parameters are rejected before admission. Capability, identity and operational eligibility are
rechecked by the station/driver, not inferred from a client-visible checkbox.

Each device includes `automatic_calibration`: `supported`, nullable boolean `enabled`, monotonic
`checked_ms`, `last_error`, `minimum_reference_ppm`, `maximum_reference_ppm`, `preparation_ms`, and
`reference_schedule` (`unavailable`, `daily_reference`, `weekly_reference`). Null means unknown, not
disabled. This record describes a last confirmed setting, never factory-calibration provenance.
SCD30 FRC references are 400–2000 ppm. SCD4x accepts 1–40000 ppm as a product limit.
The operator must choose a valid independently known reference in the intended application range.

FRC remains `accepted` during 120-second SCD30 / 180-second SCD4x preparation with live acquisition;
then `running` covers command execution and fresh-sample recovery. `deadline_ms` includes a bounded
20-second completion margin after preparation. `maintenance` and `control` include `outcome_uncertain`:
on a failed unconfirmed mutation, the sensor may have changed and automatic replay is forbidden.
ASC change and sensor reset are distinct from station configuration/factory reset. No new project NVS
record is created. These operations are tested exclusively with synthetic sensors.

The bundled Diagnostics client hides expert controls initially and requires an explicit
confirmation immediately before submission and clears its password draft after transmission. It bounds receipt
waiting to three seconds, checks the observer by client and station request IDs when both are available, and
reports an unknown outcome after 15 seconds without matching evidence or 215 seconds of total monotonic
observation, whichever expires first. The total bound includes repeated matching active results and permits
the longest documented station operation. The bundled client never replays maintenance on receipt
loss. Leaving the page stops the browser observer, and any admitted operation remains owned by the station.
Accepted cleaning pauses SPS30 acquisition for the manufacturer
ten-second interval and succeeds only after a fresh validated frame; ordinary metrics age naturally. The operation
and its significant events are volatile and never enter NVS. Invalid input returns `400 invalid_request`;
failed/missing authorization returns `401 authentication_failed`; throttling returns `429 too_many_requests`;
an active submission returns `409 operation_in_progress`; bounded service failures return
`503 temporarily_unavailable`; oversized input returns `413 request_rejected`. Common `403`/`405`/`415`
mutation-guard mapping is unchanged.

## Implemented owner-password transactions

Both routes use `POST`, `Content-Type: application/json`, and `X-Enenra-Request: 1`:

| Route | Exact request object | Allowed state/effect |
|---|---|---|
| `/api/owner-password/create` | `{"new_password":"..."}` | Succeeds only while authority is `open`; creates the first verifier atomically. |
| `/api/owner-password/replace` | `{"current_password":"...","new_password":"..."}` | Verifies the current password, then atomically replaces the verifier. |

The wire body is limited to 896 bytes, sufficient for both 64-byte passwords expressed entirely with
worst-case JSON escapes. The parser accepts exactly one JSON object, performs complete JSON-string and
UTF-16-surrogate decoding into the same fixed body buffer, rejects unknown/duplicate fields, non-string
values, trailing input, and decoded values over 64 bytes, and creates no dynamic storage. An absent
`current_password` is passed as the empty byte sequence through the ordinary verification path so it is
externally indistinguishable from an incorrect password. The bundled client still marks the field as
required for usability.

The target validates method, content type, project header, bounded `Host`, and same-origin `Origin` before
reading/parsing a body or invoking `owner_auth`. It accepts no form/text/multipart fallback and emits no
CORS permission. The synchronous ESP-IDF server serializes these transactions; `owner_auth` independently
enforces the one-verification bound. The complete static request body is zeroized through the target crypto
adapter on every success or failure, and handlers/logs never include it.

Responses contain only `{"status":"<token>"}` with `Cache-Control: no-store`:

| Outcome | HTTP/status token |
|---|---|
| Applied | `200 ok` |
| Invalid new password | `400 invalid_new_password` |
| Missing or incorrect current password | `401 authentication_failed` |
| Create/replace conflicts with current authority state | `409 state_conflict` |
| Verification already active or volatile lockout active | `429 too_many_requests` plus bounded `Retry-After` and no PBKDF2 work |
| Credential storage/crypto/not-initialized/failed-closed state | `503 temporarily_unavailable` plus `Retry-After: 1` |
| Oversized wire body | `413 request_rejected` |
| Missing/invalid anti-forgery metadata | `403 request_rejected`; invalid media type is `415`, and a non-POST method cannot reach mutation (`405` if dispatched directly) |

Every application page renders a persistent open-authority warning with a direct Settings action. Settings
shows create controls only while open, replace controls only while configured, and no remote removal or
recovery when failed closed. Every password input has an explicit local Show/Hide control for its current
browser-side draft. This control never retrieves a stored value. Owner-password management inputs are
uncontrolled form fields and are reset after every transmitted transaction; the network transaction's
confirmation field is volatile component state cleared at the same boundary. Neither path places a password
in a URL, browser storage, cookie, or token.
After success the client immediately refreshes the secret-free system-health authority.

## Implemented station-network transactions

The Settings page exposes two separate operations through both captive and LAN access. The Wi-Fi
credential operation replaces the complete SSID/passphrase/hidden tuple in either mode.
Only Expert shows the IP and time form, covering DHCP/static addressing, optional gateway,
up to two DNS servers and up to three SNTP server names. Hiding the form during a trial
keeps its progress, outcome and handover links visible.
It neither requests nor accepts a Wi-Fi passphrase. The device combines the submitted half with the
authoritative other half internally, so a write-only stored secret never has to be reconstructed by the
browser. An empty explicit SNTP list selects the firmware default. Each form carries an owner-password
confirmation only while owner authority is configured.

Both `POST /api/network/credentials` and `POST /api/network/profile` accept at most 6,400 bytes and use the
common mutation guards. Their exact fields are:

| Route | Required fields | Conditional field |
|---|---|---|
| `/api/network/credentials` | `expected_revision`, `client_request_id`, `ssid`, `passphrase`, `hidden` | `owner_password` while owner authority is configured |
| `/api/network/profile` | `expected_revision`, `client_request_id`, `assignment`, `address`, `prefix_length`, `gateway`, `dns_servers`, `sntp_servers` | `owner_password` while owner authority is configured |

Credential fields are forbidden from the profile request and profile fields are forbidden from the
credential request. For DHCP, the address and prefix fields carry the contract's inactive typed values and
gateway/DNS remain empty; no deployment-specific example is retained in this document. The parser accepts
exactly one JSON object, fully decodes JSON strings, and rejects unknown, duplicate, missing, trailing,
type-invalid, out-of-range, or over-capacity data before authorization or radio work. It then validates the
merged complete station configuration with the same contract used by persistence and target operation.
The private parser and serializer are complementary allocation-free lexical codecs: both own exact JSON
escaping/decoding and bounded failure propagation, while endpoint code still owns each explicit schema;
there is no DOM or generic reflection layer. The complete request buffer is scrubbed on every exit.

`client_request_id` is a fresh non-zero JSON-safe integer generated by the bundled client. It is a
secret-free correlation value, not authorization, identity, or a public idempotency promise. An accepted
request receives `202` and
`{"status":"accepted","request_id":<n>,"client_request_id":<n>}`. `GET
/api/network/configuration-operation` is public,
secret-free, non-cacheable, and returns:

```json
{
  "state": "trial",
  "request_id": 1,
  "client_request_id": 123456789,
  "start_status": "started",
  "operation_id": 1,
  "status": "ok",
  "runtime_status": "ok",
  "platform_failure": "none",
  "expected_revision": 1,
  "resulting_revision": 1,
  "detail": 0,
  "mdns_name": "<device mDNS name>",
  "station_ipv4": null
}
```

`state` is `idle`, `queued`, `rejected`, `trial`, `committing`, `succeeded`, or `failed`.
`station_ipv4` is the currently connected IPv4 on success when available, or `null`. The UI links
to that address and offers the device's stable mDNS name for LAN continuation where applicable.
Status reads network diagnostics once on startup to show the setup entry for an active AP without
a saved network. A successful credential save dismisses that entry using the operation result.
`start_status` is `null` until the station task has consumed the request; the remaining typed status,
runtime, platform-failure, and numeric detail fields explain rejection/rollback without credentials. One
fixed depth-one mailbox permits only one queued/trial/committing transaction across both network routes.
The HTTP task merges the request with an authoritative fixed snapshot and reserves the complete candidate
in the mailbox under a bounded static mutex. It releases that request to the station task only after the
identifying `202` response has been sent; response failure cancels the reservation and performs no radio
mutation. The station task alone starts, services, commits, or rolls back
`NetworkConfigurationTransaction` and publishes the secret-free observation. A profile-only change
may be persisted before the first credentials are configured; it performs no meaningless station trial.
When a station profile is configured, the same candidate trial may originate from captive or LAN access.
A LAN request does not start an AP: failure restores the former accepted station, while an already-active
captive path remains available and alone receives the post-success handover. A synchronous start rejection
retains both its typed `runtime_status` and `platform_failure` in the observation.

Invalid candidates return `400 invalid_request`; bad/missing authorization returns `401
authentication_failed`; owner throttling returns `429 too_many_requests`; an existing network operation
returns `409 operation_in_progress`; bounded service/lock/credential failures return `503
temporarily_unavailable`. Oversized input returns `413 request_rejected`; common mutation-guard failures
retain their documented `403`/`405`/`415` mapping. Stable shared HTTP status lines and repeated body tokens
are centralized in the target adapter; endpoint-specific typed domain status remains in its owning
contract rather than a string-only global registry.

The client stores the fresh correlation value and mutation kind before POST, then polls
once per second without overlapping calls. A returned `202` adds the server request identifier to that
receipt. If radio reconfiguration interrupts the POST response after the server has accepted it, the
operation projection still carries the correlation value, so the original or reloaded page attaches to
exactly its own trial and renders its terminal result. The active page bounds observation to 45 seconds
of monotonic time, including failed reads and active results. Reload starts a new bounded observation.
The receipt is non-secret browser session
storage, not authentication or a server session, and is cleared on success, failure, rejection, observer
mismatch, or observation timeout. Editing a new draft clears terminal feedback from the preceding attempt.
Password inputs share the explicit local reveal behavior defined above so the user can verify the current
draft before submission; revealing does not change write-only API/storage treatment. The client clears every
submitted secret when the operation ends and refreshes the active configuration on success. The bounded
ESP-IDF server may evict the least-recently-used one of its six HTTP sessions so stale browser sockets from a
station reconfiguration cannot block a fresh observer request.
The former accepted profile remains authoritative on validation, trial,
generation, application, persistence, or rollback failure. Success gives the stable mDNS URL while the
existing 120-second captive handover keeps the old page reachable; 30 seconds is only the inconclusive
station trial bound, never the post-success handover interval.

## Implemented configuration transaction

`PATCH /api/config` submits one bounded draft containing the expected configuration revision, a fresh
non-zero JSON-safe client correlation value, all coherent dirty setting replacements, and the owner
password when owner authority is configured. Its exact top-level shape is:

```json
{
  "expected_revision": 7,
  "client_request_id": 301,
  "owner_password": "<current device password>",
  "updates": {
    "brightness.mode": "automatic",
    "brightness.night_level": "night",
    "brightness.day_level": "high"
  }
}
```

`owner_password` is omitted while authority is open. `updates` must be non-empty and may contain each
setting key only once. The strict parser rejects unknown top-level fields, unknown/duplicate setting keys,
invalid types/tokens, trailing input, and values outside fixed descriptor bounds. The generic route accepts
enabled, live-applicable scalar descriptors that do not have a separately owned workflow, plus the explicitly
owner-decoded complete `evaluator.attention_profile`. Secret
settings are rejected except for the explicitly write-only `mqtt.password`; its submitted bytes use the
same scrubbed request buffer and never appear in a read projection or operation observer. Network,
other structured, and restart-required settings remain rejected. The enabled registry is the authority for
accepted tokens and bounds. Device Preferences sends only changed fields visible for the selected mode.
`brightness.mode` selects `fixed` (uses `brightness.level`), `scheduled` or `automatic` (only
with light driver support). Scheduled and automatic share `brightness.night_level` and
`brightness.day_level` as ordered endpoints. Levels are `night`, `low`, `medium`, `high` for both
outputs. Scheduled uses distinct local `HH:MM` strings in `brightness.night_start` and
`brightness.night_end`. The registry validates the merged settings before applying them.

Dedicated forms submit coherent MQTT/evaluator drafts. Evaluator profile validation is
whole-object and failure leaves both the active and persisted generation unchanged.

The HTTP task authorizes the complete request, reserves one fixed depth-one mailbox, returns
`202 {"status":"accepted","request_id":<n>,"client_request_id":<n>}`, and only then releases the
owned decoded values to the station task. If that response cannot be sent, the reservation is cancelled
and no configuration mutation occurs. Only the station task calls the configuration service. It checks
the expected revision, validates the complete candidate and applies reversible time-zone changes.
On persistence failure it restores the prior zone. MQTT, brightness and evaluator changes take
effect only after commit. When a Web publication mutex is busy, the station retains the executed
result and retries delivery. An applied receipt follows publication of the active configuration and health.

`GET /api/configuration-operation` is public, secret-free, non-cacheable, and returns the latest bounded
operation projection:

```json
{
  "state": "succeeded",
  "status": "applied",
  "request_id": 1,
  "client_request_id": 301,
  "expected_revision": 7,
  "resulting_revision": 8
}
```

Device, MQTT, weather and evaluator forms keep the result across their own configuration refresh.
Editing the form or loading an unrelated revision clears it. A revision conflict requests a fresh
configuration and retains the conflict message for the reported revision.

`state` is `idle`, `queued`, `succeeded`, or `failed`. Terminal `status` is `applied`,
`revision_conflict`, `invalid_update`, `apply_failed`, `persistence_failed_rolled_back`,
`persistence_outcome_unknown`, or
`rollback_failed`; `none` is used before execution. The observer never contains the owner password or any
setting value. Invalid input returns `400 invalid_request`; failed/missing authorization returns `401
authentication_failed`; throttling returns `429 too_many_requests`; a queued operation returns `409
operation_in_progress`; bounded service/lock failures return `503 temporarily_unavailable`; oversized
input returns `413 request_rejected`. Common anti-forgery failures retain their shared
`403`/`405`/`415` mapping.

The bundled client keeps the draft and password only in component state, submits all dirty eligible values
once, and displays submission, accepted, applied, or typed failure state. A three-second response bound
prevents a lost HTTP response from leaving the form indefinitely busy; the client then correlates the
public observer by both IDs for up to twelve seconds. It clears the owner-password field after completion
and refreshes the active configuration after success or a revision conflict.

An unconfirmed NVS write reports `persistence_outcome_unknown` for both ordinary and network
settings. Further configuration writes are refused until restart, when storage is reconciled and the
stored revision is loaded. A read error or invalid, corrupt or incompatible stored configuration
also leaves safe defaults read-only with revision zero. An ordinary update against that revision
reports `persistence_outcome_unknown`. A network trial is rejected before radio work with
`configuration_unavailable`. A conditional GET never returns 304 for revision zero.
Restart to retry a transient read. Incompatible schemas require explicit reinitialization under CFG-005.

The client shall not split one coherent settings page into one mutation per field. Network changes that
may remove the access path, owner-password replacement, firmware update, maintenance/destructive
operations, and locally confirmed actions use separately explained requests because their side effects or
confirmation rules differ. Factory reset has no Web mutation route: the client may only explain the dedicated
GPIO8 boot-time procedure defined by `CFG-006`/`HW-028`.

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

Initial password creation requires only the new password. Replacement requires the current password and is
a separate atomic transaction from ordinary configuration. A malformed verifier or an unconfirmed verifier
write fails closed. Restart reloads the verifier after an unconfirmed write. Local diagnostics may
clear only the verifier after a continuous three-second local
confirmation and a second explicit confirmation; all other project state remains. Factory reset also
clears it. There is no remote recovery or old-password-disclosure route. The temporary captive WPA2
passphrase authorizes AP association only and is never accepted as an owner-password substitute.

The fixed-capacity verifier codec, NVS adapter, SDK cryptography adapter, volatile throttle, two password
routes, and password-entry UI are implemented. `GET /api/diagnostics/system` exposes only the current
authority and numeric storage/crypto error details. The local System → Services → Device password
action changes the system-health entity tag and shows the warning on the panel on success.
Visible Web pages revalidate once per second while access is protected or failed closed.
The warning appears on the next successful health read. A storage error with uncertain erase
outcome leaves remote changes disabled pending recovery.

## Trend-history representation

The stored history covers exactly 288 five-minute monotonic buckets and the ten capabilities in
`HIST-003`. A query-free route call returns its compact catalogue from captured per-metric occupancy.
Exactly one known `metric=<stable-id>` selects that metric's complete retained series; an
optional `buckets=N`, where `N` is an integer from 1 through 288, may accompany it to return at most the
newest `N` buckets and adjust `oldest_start_ms`/`bucket_count`. A range without a metric, unknown/duplicate
keys, empty values, malformed integers, and out-of-range values return `400` `invalid_request`. Each
selected metric/bucket exposes mean, minimum, maximum, accepted-sample count, worst accepted
quality/reason, and explicit gap state. Repeated publication of one canonical observation is not another
sample. A trusted wall-clock anchor may label chart time, but monotonic order remains authoritative.
VOC and NOx indices retain `index_points`; tVOC remains `ppb`. The two index columns follow pressure,
preserving the existing column order. A firmware without an index source leaves those columns as gaps.
The client requests the catalogue after the current model exists and revalidates it as current readings
become available or disappear. It requests a full series only
while the owner has opened a metric in the 24-hour accordion and cancels that work when the row closes.

The implemented route has exact top-level fields `revision`, `bucket_duration_ms`, `oldest_start_ms`,
`bucket_count`, `wall_time`, `series`, and `metrics`. `wall_time` is `null` while shared UTC is unavailable;
otherwise it contains `captured_ms`, `utc_unix_seconds`, `time_zone`, and `source`. The two timestamps are
the monotonic and UTC times of the last successful synchronization. This stable anchor maps a bucket
timestamp to UTC. Bucket ownership and ordering follow monotonic time. `metrics` fixes array identity/order
as `{id, unit, has_samples}` descriptors, where availability covers the captured top-level range. Catalogue
responses set `series` to `null`. A selected response sets `series.metric` to `{id, unit}`,
`series.bands` to the current profile projection or `null`, and
`series.buckets` to same-order records containing `start_ms`, `end_ms`, and one `value`. A gap is `null`; an aggregate contains
`mean`, `min`, `max`, `count`, `quality`, `reason`, and `source_changed`.

The band projection contains `configuration_revision`, `lower`, and `upper`. Each enabled side has
three ascending bounds in the metric unit. Below the three lower bounds the band is very poor,
poor, or fair, respectively. At or below the three upper bounds the band is good, fair, or poor,
respectively. Above the last upper bound it is very poor. A disabled side is `null` and places no
constraint. If both sides are disabled, the capability is informational, or the profile is
unavailable, `bands` is `null`. The selected entity tag includes the revision of the projected
configuration. The unchanged catalogue has no profile projection.

The column-oriented service exposes revision-bound ranges. The encoder holds one 256-byte JSON chunk
and a batch of up to eight aggregates for the chosen metric, releasing the history mutex before any HTTP send. Its captured
active bucket is immutable; completed reads remain valid until their bucket is overwritten or history
starts a new epoch. This is a fixed trend export, not a general query engine.

The bundled Status page does not request history until `/api/station` has a complete current model. It
then loads the catalogue, retrying an unavailable read while visible with delays from five to sixty
seconds. It lists available metrics, including pressure, as initially collapsed 24-hour rows with a
metric name and native disclosure marker. Opening a row closes the previous
row, cancels superseded work and requests the newly opened metric's complete series. Page
exit or hiding aborts/suspends history work, and the active series refreshes no more often than every five
minutes. The chart menu is intentionally narrower than the route schema: it offers a capability
only when a usable current canonical value or at least one non-gap aggregate exists in the retained
catalogue range. A series with past points but no current reading remains selectable and, once the station model
is ready, is labelled as currently unavailable. A current-only series waits for its first aggregate.
Empty supported capabilities remain catalogue entries but are not visible accordion rows. The compact
and full charts reserve three and 24 hours respectively with the latest five-minute bucket on the right.
Missing history stays blank and the axis does not expand around sparse samples.

The graph places each mean at its bucket midpoint. Trusted wall time uses the configured zone;
unsynchronized history uses relative hours. The 24-hour tooltip shows the bucket interval, mean,
range, sample count, limited-quality reason and any recorded source change on hover or tap.
Arrow keys move between observed points. The 24-hour curve uses the same per-bucket strokes as
the compact chart. Its cursor and tooltip show the selected bucket's quality.
The 24-hour value axis fits the observed means with padding, including for a constant series.

## External-weather representation

`GET /api/weather` projects the bounded weather-service snapshot through one chunked response. It does
not perform provider work. Open-Meteo, WeatherAPI.com and Yandex Smart Home use the normalized
contract below. This API remains
private and unversioned. `revision` identifies weather state, not a schema version or a timestamp.

Only the exact query `GET /api/weather?startup=1` adds `startup_attempts`. This RAM list keeps
the first three completed provider results in order, even after recovery or data expiry. Boot
or a change of enabled state, provider, key or location clears it. Changing the refresh interval
preserves it. Reading the list never starts a request.

Each entry includes `status`, `http_status` (zero until observed), `received_bytes` passed from
TLS to the HTTP parser including headers and chunk framing, `body_bytes` accepted as payload,
nullable fixed `content_length` and `complete` for HTTP framing independently of decoding.
Times are milliseconds from the start of the transfer deadline before TLS initialization.
`sent_ms` marks the end of sending. `first_byte_ms` and `last_byte_ms` cover successful TLS reads
including headers. `headers_complete_ms` marks the read that completed the header block,
even for chunked responses. `first_body_ms` marks the first accepted payload byte.
Both can occur in the same read. `elapsed_ms` includes response processing. Missing timestamps
are null. A status code alone does not establish that the headers arrived in full.
`read_waits` counts would-block delays. Expiring the request deadline clears any transient
socket errno from these waits. `max_poll_gap_ms` measures the longest interval between
read checks, including the first read after sending and the last wait before timeout. Repeated
short waits can leave the body unchanged for much longer. `minimum_free_stack_bytes` is the
worker's lifetime minimum free stack sampled at completion, or null if unmeasured.

Socket counters start after the request is sent. `socket_bytes` counts ciphertext delivered
to the TLS library, excluding the handshake (null when observation is unavailable).
`socket_last_byte_ms` is the latest positive socket read. `socket_bytes_since_http` counts
socket bytes since the last fragment reached HTTP, or since sending if none arrived.
`socket_waits` counts socket reads returning WANT_READ. `socket_want_bytes` is the requested
length if the last socket read returned WANT_READ, otherwise zero. These counters cannot
locate packet loss or distinguish a silent peer from a path failure. No buffers are logged.
Within-request timestamps saturate at 65,534 ms. Total `elapsed_ms` stays full width.

| Top-level field | Shape and semantics |
|---|---|
| `provider_id` | Selected provider ID, including a staged selection with no admitted protocol. |
| `providers` | Fixed selection catalogue. Each entry has `id`, `name`, `available`, nullable `credential_key` containing the settings field name, and nullable `fixed_refresh_ms` for the provider's read-only interval. The catalogue has no credential values. |
| `provider` | `id`, `access_profile`, `name`, `attribution_url`, `current_fields[]` and `forecast_fields[]`, `forecast_resolution_seconds`, `forecast_horizon_hours`, `maximum_requests`, `requires_key`, `minimum_refresh_ms`, `current_retention_ms`, `forecast_retention_ms`. Null if no descriptor has been published. Field lists are potential capabilities, not a claim about this response. |
| `state` | `disabled`, `waiting_for_dependencies`, `fetching`, `ready`, `stale`, or `provider_failed`. A usable partial response can be `ready`. |
| `result.transport_error` | Three bounded native diagnostic integers: signed `tls_code` (SDK magnitudes normalized to the original negative library code), unsigned certificate-verification `certificate_flags`, and signed `socket_errno`. Zero means no captured evidence. Errno is operation context and can come from an earlier nonblocking retry; a captured TLS error takes precedence. Evidence remains while retrying and is replaced by the next result or cleared when configuration changes. No certificate, hostname, request, key, or response body is returned here. |
| `location` | Shared WGS84 `latitude` and `longitude` (both `null` when unset) and the system IANA `time_zone`. |
| `refresh_interval`, `effective_refresh_ms` | Shared configured preference (15/30 minutes, 1/3 hours) and effective minimum successful refresh spacing in milliseconds. A fixed profile uses its own interval regardless of the preference. Error backoff and server hints are separate. |
| `revision`, `captured_ms` | Opaque snapshot state revision and monotonic capture time. |
| `provider_issued_utc_seconds` | Provider issue time if documented and supplied, otherwise null. Open-Meteo's response-generation duration is not a forecast issue timestamp. |
| `acquisition` | Successful acquisition completion as nullable `utc_unix_seconds`, `monotonic_ms`, and `age_ms`. Retained metadata can remain after individual numeric sections expire. |
| `result` | Last `status`, `detail`, `http_status`, `retry_after_seconds`, `consecutive_failures`, and nullable monotonic `next_action_ms`. Zero HTTP status or retry seconds means absent. |
| `current`, `forecast` | Independent freshness, effective monotonic expiry and records below. |

`result.status` is `none`, `success`, `busy`, `dns_failed`, `connection_failed`, `tls_failed`,
`timeout`, `http_error`, `authentication_failed`, `rate_limited`, `quota_exhausted`, `unsupported_profile`,
`location_unavailable`, `response_too_large`, `payload_invalid`, `cancelled`,
`internal_error`, or `provider_error` (an explicit error envelope on a successful HTTP transport).
Interpret nonzero detail only with its status and build. Remaining retry time is
`max(0, result.next_action_ms - captured_ms)` when a next action exists.
Network or clock recovery preserves the pending refresh deadline. A time-zone edit
updates presentation and retains weather data, requests in progress, and the refresh deadline. A cadence
edit retains the data and in-flight request. It recomputes a successful refresh deadline from the last
acquisition and the provider restriction, while an active failure backoff keeps its deadline.
For `response_too_large`, `detail` reports the declared body size or a lower bound from the
received body bytes when the size is unknown. The value saturates at the unsigned 32-bit maximum.
For a complete WeatherAPI.com HTTP error, `detail` carries the documented numeric code.
Monthly quota exhaustion schedules a retry no earlier than the next UTC month, subject to the
ordinary retry floor and any longer `Retry-After` delay.
[WeatherAPI.com error codes](https://www.weatherapi.com/docs/error-codes/).
Yandex Smart Home refreshes hourly and spaces attempts by at least one hour, including failures and cancellations.
HTTP 429 is `rate_limited` and a longer numeric `Retry-After` is honored. A GraphQL error envelope with
usable data preserves the returned records, and an error envelope without usable data reports
`provider_error`. A plain null `weatherByPoint` reports `location_unavailable`.
[Yandex personal API terms](https://yandex.ru/legal/apib2c_weather_agreement/ru/).

The bundled client advances acquisition age using elapsed monotonic time since receipt. A failed or
unchanged read preserves that clock. Current values and elapsed forecast periods continue to expire
while refresh is unavailable.

### Weather records and field interpretation

`current` has `freshness`, `expiry_ms` and nullable `utc_unix_seconds`, `origin`, `resolution_seconds`,
`period`, `condition`, `air_temperature_c`, `apparent_temperature_c`, `relative_humidity_percent`,
`dew_point_c`, `precipitation_mm`, `wind_speed_kmh`, `wind_direction_degrees`, `wind_gusts_kmh`,
and `visibility_m`. A timestamped current record may have missing air temperature if the forecast
supplies usable air temperature. `forecast` has `freshness`, `expiry_ms`, nullable
`window_start_utc_seconds` and `window_end_utc_seconds`, and at most six `records[]`. Each forecast
record has UTC validity time, origin, resolution, period, condition, temperature and amount in
the same representation. Its three independently nullable probabilities are
`any_probability_percent`, `rain_probability_percent` and `snow_probability_percent`.

- Field validity is independent. Compare the descriptor's field lists against null record values to
  distinguish unsupported fields from supported fields that were missing or invalid. Zero remains valid.
- `condition` is Enenra-owned: `unknown`, `clear`, `partly_cloudy`, `cloudy`, `overcast`, `fog`,
  `drizzle`, `rain`, `showers`, `snow`, `snow_showers`, `sleet`, `freezing_rain`, `hail`,
  `thunderstorm`, `haze`, `dust`, `sandstorm`, `smoke`, or `smog`. An unmapped provider condition
  becomes `unknown`. Null means the condition is missing or unavailable. Source codes stay in the
  adapter. `origin` is `unknown`, `observation`, `model`, or `mixed`. Both Open-Meteo sections use
  `model`.
- The period object contains `start_utc_seconds` and `end_utc_seconds`. It applies to precipitation
  amount/probabilities and current peak gust, not to instantaneous temperature or wind direction.
  Open-Meteo current uses the returned interval and forecast precipitation uses the preceding hour
  ending at each forecast UTC time. Its probability describes any precipitation, so rain and snow
  probabilities stay null. Amount is millimetres of liquid-water equivalent.
  [Open-Meteo variables and response format](https://open-meteo.com/en/docs).
- WeatherAPI.com uses the current record's update epoch, retains the native hourly epochs across
  local midnight and maps each hourly accumulation to the hour beginning at that epoch. Rain and
  snow probabilities are independent. Any-precipitation probability is unavailable. Current
  precipitation is excluded because the Realtime API does not specify its period. The profile
  retention limits are one hour for current conditions and 24 hours for forecast.
  Visibility conditions preserve haze, dust, sandstorm, smoke and smog as distinct categories.
  [WeatherAPI.com forecast fields](https://www.weatherapi.com/docs/forecast-api/),
  [WeatherAPI.com condition codes](https://www.weatherapi.com/docs/weather-icons/),
  [WeatherAPI.com retention policy](https://www.weatherapi.com/terms).
- Yandex Smart Home supplies condition, temperature, apparent temperature and wind speed for
  current conditions. It uses the response's `serverTime` as the timestamp of the current
  snapshot and leaves forecast issue time unavailable. The forecast exposes condition and
  temperature at their native hourly times. Wind speed is converted from metres per second to
  kilometres per hour. Both sections have a one-hour volatile retention limit in the development
  profile.
  [Official Smart Home integration](https://github.com/yandex/pogoda-home-assistant).
- Forecast validity slots are anchored to the next whole UTC hour at refresh start. The window end is
  exclusive, six hours after the first slot. Gaps remain gaps in the UTC record list. The service
  removes elapsed records based on validity time and actual period end without sliding the window.
- `freshness` is `unavailable`, `fresh`, `stale` or `expired`. Current fresh/retention ceilings are
  3/6 hours, forecast 24/48 hours. Expiry is monotonic milliseconds and may be shorter by profile.
  Expired current values become null and forecast records are cleared. A retained forecast window with
  no future records can be `unavailable` before its retention ceiling.

The bundled Status page renders nullable values, independent section freshness, and actual periods.
Outdoors uses the existing snapshot for current details and hour selection.
The selection follows `utc_unix_seconds` across refreshes. The precipitation
period may end at the selected time or begin there, depending on the provider.
The development Web forms one source link from the provider's name and attribution URL.
It formats UTC times in the configured system zone. Diagnostics reads the same representation
and shows the effective cadence and last result without invoking provider work.
On timeout, a nonzero `http_status` means the station received that status.
It does not establish that the response body was complete or identify where
the delay occurred.
There is currently no local-display weather page.

The Device preferences block obtains location suggestions directly from
`https://geocoding-api.open-meteo.com` in the browser. The search accepts at most five results with
a numeric ID, a name, valid WGS84 coordinates and optional text fields. Users can cancel a search.
The ten-second deadline covers the response body. Manual coordinates remain available after errors
or cancellation. Selection only prefills the draft. A returned time-zone suggestion requires a separate
explicit action before it joins the same authorized atomic configuration mutation. The asset response CSP
permits outbound Fetch only to the device origin and that exact Geocoding origin; browser geolocation and
downloaded executable/UI assets are not used.

## Browser asset boundary

Preact owns responsive page composition and data tiles. One narrow uPlot component owns
time-series rendering and converts the history response into browser-side chart arrays. Assessment,
quality, gaps, aggregation, and units remain firmware contracts; chart code may format or omit data but
may not reinterpret them.

TypeScript, CSS, HTML, and build configuration remain human-readable checked-in sources under
`firmware/web/`. TypeScript and Vite target modern evergreen browsers with ES2022, Fetch,
AbortController, and ResizeObserver support. The exact npm graph is pinned by `package-lock.json`; runtime
licenses are retained and registered in `THIRD_PARTY_NOTICES.md`. The firmware build runs `npm ci`, type
checking, Vite minification, deterministic gzip compression, and C++ embedding. Generated `dist/`,
`node_modules/`, `build-web-assets/`, and byte arrays are ignored and never authoritative.

Wire-level status, reason, capability, and unit values remain stable machine identifiers. The bundled client
maps them through its frontend-owned presentation catalogue: closed attention factor/action, station/device,
system/time/network/service, inventory, driver-input, weather state/freshness, and maintenance vocabularies use
exhaustive TypeScript maps; metric names and canonical unit symbols have one shared source for tiles, diagnostics,
settings, and charts; known project-owned driver family/model identifiers have explicit human-facing labels whenever
their acronym, case, or punctuation cannot be recovered generically; metric cards prefer a specific non-`none`
quality reason over the generic quality label; and only extensible diagnostic identifiers use the readable
acronym-aware fallback. These labels never alter the stable family/model value carried by the API, logs, MQTT,
inventory, or driver contracts. System, Network, MQTT, and Weather
diagnostic states additionally share one exhaustive semantic-tone map: disabled is neutral, ordinary dependency or
connection work is progress, degraded/stale/unconfigured is warning, usable is healthy, and terminal failure is
failure. The wire state and visible label remain explicit, so tone is never the sole encoding. For example,
`degraded/accuracy_not_guaranteed` is presented as `Accuracy limited`, not as a device fault. This layer changes no
API value, measurement value, unit conversion, or assessment rule.

`./tools/check-web-assets.sh` installs from the lock file, type-checks, builds twice into separate temporary
directories, and requires byte-identical distribution and embedded output. It is part of the full
repository gate. The check reports the combined embedded size of HTML, CSS, JavaScript and icons.
The [engineering baseline](ENGINEERING_BASELINE.md) records server limits. Final hardware verification
still needs concurrent browser and runtime heap evidence.
