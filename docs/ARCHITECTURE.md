# Sensor station architecture

Last updated: 2026-12-20

The diagrams show how the C++ components exchange readings, compensation inputs and diagnostics.
The [SRS](SRS.md) takes precedence if the implementation differs.

Find the affected implementation via the [source map](#concrete-source-map). For private HTTP payloads
use [Web API](WEB_API.md). For Wi-Fi/captive transitions use [Network Runtime](NETWORK_RUNTIME.md).

## Architectural boundary

The ESP-IDF project is in `firmware/`. In `main/station/`, `sensor_station.cpp` connects the
components and holds their fixed-capacity coordination state. `station_profile.h` defines
endpoints and capabilities.

| Directory under `firmware/` | Responsibility |
|---|---|
| `main/platform/` | Private ESP-IDF adapters for I2C and NVS, plus required network and Web adapters under `<service>/` |
| `main/diagnostics/` | Device resource diagnostics |
| `core/enenra_core` | Hardware-independent contracts and processing |
| `shared/` | Infrastructure used by multiple components |
| `services/` | Required station services |
| `presentation/` | Presentation adapters |
| `drivers/<family>` | Optional drivers selected at build time |
| `drivers/common/` | Protocol helpers for drivers only. Core and services must stay independent of them. |

The components divide the work as follows.

- providers identify a supported physical device and create their statically owned driver only after a
  positive match;
- drivers acquire, validate, timestamp, and classify source-owned raw metrics;
- the aggregator selects one canonical source independently for each capability;
- evaluators consume canonical or previously derived metrics and append derived product results;
- a driver may receive a canonical or derived value for compensation only if the value meets
  its declared input contract;
- startup compares identified devices with the saved inventory, which survives changes to the
  set of compiled drivers;
- after a successful evaluator cycle, `StationModel` publishes the expected devices, canonical
  readings and room assessment together. Consumers use this single fixed-capacity snapshot. Each
  accepted device keeps its health slot even if the device or its driver is unavailable;
- diagnostics and presentation use shared interfaces. Neither reads drivers or sensor registers
  directly. Environmental views read `StationModel`. A separate bounded system status path keeps recovery
  diagnostics available during startup and when the station cannot build a model.

`DEC-191` removed the temporary Bosch raw-unavailable trace after the retained evidence proved its
trigger code was a valid enabled-channel conversion input. The Bosch driver now follows the ordinary
path: parse the complete raw code space, apply manufacturer compensation, then validate the resulting
physical domain. No driver-private trace is copied through `StationModel` or the Web adapter.

## Component and dependency direction

```mermaid
flowchart LR
    subgraph platform[ESP-IDF target]
        idf[ESP-IDF I2C, monotonic time, NVS, and RMT]
        nvs[ESP-IDF enenra_data NVS adapter]
        main[firmware/main/station<br/>StationRuntime composition root]
        diagnostics[platform diagnostics<br/>request-time capture]
    end

    subgraph core[enenra_core mandatory component]
        contracts[metric and driver contracts]
        registry[SensorProviderRegistry]
        inventory[InventoryRepository<br/>codec and reconciliation]
        input[DriverInputGraph]
        aggregator[Aggregator]
        pipeline[EvaluatorPipeline]
        model[StationModel]
    end

    subgraph optional[build-time optional sensor drivers]
        scd4x[firmware/drivers/scd4x]
        sht4x[firmware/drivers/sht4x]
        scd30[firmware/drivers/scd30]
        bosch[firmware/drivers/bme280_bmp280]
        bmp58x[firmware/drivers/bmp58x]
        sgp30[firmware/drivers/sgp30]
        sps30[firmware/drivers/sps30]
    end

    subgraph product[mandatory product services]
        rgb[rgb_status<br/>pure projection and RMT output]
        history[trend history]
        network[network runtime]
        web[Web/API]
    end

    subgraph shared[shared infrastructure]
        json[json_codec<br/>reader and writer]
        binary[binary_codec<br/>bounded byte cursors]
    end

    subgraph driver_common[driver-common protocol helpers]
        sensirion[sensirion_i2c<br/>CRC codec]
    end

    main --> idf
    main --> nvs
    nvs --> idf
    diagnostics --> idf
    diagnostics --> core
    main --> core
    main --> optional
    main --> product
    core --> binary
    network --> binary
    rgb --> idf
    rgb --> model
    history --> model
    web --> model
    web --> json
    network --> idf
    optional --> contracts
    scd4x --> sensirion
    scd30 --> sensirion
    sgp30 --> sensirion
    sps30 --> sensirion
```

Dependency arrows point toward a dependency. `enenra_core` does not depend on ESP-IDF or a concrete sensor.
Optional sensor drivers expose only registration functions and the project-owned interfaces to `main`.
Kconfig removes a disabled driver's implementation and registration from the configured target source
graph. RGB, history, network, Web, diagnostics, configuration, inventory, and the other current product
services are mandatory. Only sensor drivers retain functional inclusion settings.

### Physical I2C roles

The reference target assigns I2C0 to the GPIO5/GPIO6 environmental-sensor bus and I2C1 to a physically
separate local-system bus for ambient-light, touch-input, and comparable peripherals. The
controllers expose the same relevant ESP32-S3 master capabilities; the numeric assignment preserves the
already verified sensor wiring rather than expressing a hardware performance hierarchy.

The optional `Veml7700` on I2C1 is a system peripheral, not an `ISensorDriver`, accepted environmental
inventory member, canonical source, or evaluator input. Station composition owns its fixed lifecycle and
`EspI2cEndpoint`; the endpoint exposes the existing portable `II2cBus` transport with address checking.
The driver owns ID/configuration checks, one-second acquisition, conversion, saturation, and recovery.
Its fixed `AmbientLightSnapshot` is copied under the existing Web diagnostics lock and projected through
the diagnostics overview. HTTP never initiates I2C operations. The shared LCD and RGB brightness policy consumes
the same snapshot. There is no light history, MQTT metric or persistence.
The local-system driver role retains linear build exclusion without environmental capacity contributions.

Each physical bus owns an independent ESP-IDF handle and transaction/recovery domain. Endpoint handles,
not controller numbers, own clock rates: the active sensor profile uses 100 kHz by default and 50 kHz for
SCD30. The local-system profile uses SDA GPIO15/SCL GPIO7. Validate endpoint rates on the
populated bus. `EspI2cMasterBus`
owns one controller handle and creates fixed non-owning `EspI2cEndpoint` values with independent endpoint
speeds/timeouts. I2C1 is instantiated only when a build-selected local-system peripheral uses it.

### Wall-clock ownership

The wall-clock service starts each boot with UTC unavailable. A successful SNTP event or explicit
manual synchronization establishes a UTC anchor for that boot. The service advances it by monotonic
elapsed time. No clock state is persisted. Acquisition, freshness, timeouts and history ordering
use monotonic time throughout. MQTT waits for both usable IP and valid UTC (`DEC-203`).

### System time and weather sequence

The common wall-clock service owns validity, active source and synchronization result. One
registry-owned system time zone is applied only at local-civil-time boundaries such as formatting, the
meaning of “today”, and later schedules. Open-Meteo may suggest an IANA zone during location selection,
but only an explicit configuration transaction can adopt it; no provider response silently changes system
configuration.

ESP-IDF/newlib accepts POSIX `TZ` rules through the platform time facilities, while Open-Meteo Geocoding
returns IANA identifiers. The ordinary `system.time_zone` setting stores one exact name from the
build-pinned IANA catalogue, defaults to `Etc/UTC`, and stores the name as the source of civil-time policy. An
explicit networked dependency update downloads the official hashed IANA release archives and regenerates a
reviewable CSV snapshot. Every normal build deterministically compiles that snapshot into one deduplicated
const name/rule catalogue; it performs no network access, includes backward aliases, and uses binary lookup
only when configuration is applied. The target adapter copies the selected rule into bounded temporary
storage before calling `setenv("TZ", ...)` and `tzset()`. The POSIX footer represents recurring rules.
The shared local calendar applies the [2026f Cuba exception](audits/TZDATA_DEPENDENCY_PATCH_2026-11-10.md#havana-projection-limit)
to both names before projecting panel time, date and brightness schedules. The exception changes
neither UTC nor the process-wide rule. Web formats UTC with the selected
IANA name through the browser's `Intl.DateTimeFormat`, whose time-zone data is supplied by the client.

Configuration initialization applies the time zone before network startup. During active development, the
configuration codec accepts only the current schema. Any other version is reported as incompatible and
remains untouched until an explicit project-configuration erase/reinitialization; the firmware carries no
development-data migration, fallback read, or obsolete setting alias. A live zone/location update remains
part of one complete registry transaction. A confirmed application or persistence failure follows the
transaction's rollback path. An unresolved write reports `persistence_outcome_unknown` and blocks further
commits pending reload.

The existing ESP-IDF network adapter remains the SNTP mechanism. Its synchronized/failure diagnostics feed
the wall-clock service at the bounded network-service cadence; a later failure changes the last attempt
result but does not invalidate previously usable UTC. The Web adapter copies the shared snapshot under its
existing short diagnostics lock. `/api/diagnostics/time` exposes validity, source, zone, catalogue version,
UTC, last attempt/result, and monotonic ages. The history route copies the same snapshot as an optional UTC
anchor, so the browser may label monotonic buckets in accepted local civil time without rebucketing them.
The separate `/api/time-zones` route streams sorted exact names from that same const catalogue only when
Settings requests them. The browser renders a native selector; a failed catalogue read disables editing
instead of substituting an unrestricted text field.

Manual synchronization is a distinct volatile operation. Settings reads the same diagnostic snapshot, captures
the browser's UTC Unix time only when the owner invokes “Synchronize from this browser”, and submits it through the
ordinary Web authorization boundary. One fixed mailbox transfers the secret-free request to the station task; the
station calls the wall-clock service, which validates years 2000..2199 and uses the target platform's
`settimeofday()` seam. A separate operation observer reports progress, success or failure.
Station composition consumes each SNTP event once. Only a new SNTP success supersedes a manual source.

Weather has two separate external-data flows. The browser uses Open-Meteo Geocoding during location
setup. The firmware runs Forecast requests against the selected Open-Meteo, WeatherAPI.com, or Yandex
Weather Smart Home profile (`WTHR-001`, `DEC-195`).

```mermaid
flowchart LR
  Browser[Bundled Web client] -->|configuration-time search| Geocoding[Open-Meteo Geocoding API]
  Geocoding --> Draft[Editable shared location + optional zone suggestion]
  Manual[Manual location entry] --> Draft
  Draft -->|authorized configuration transaction| Registry[Configuration registry]
  Registry --> Weather[Weather service]
  Network[Shared network/IP state] --> Weather
  Clock[Shared valid UTC wall clock] --> Weather
  Weather -->|runtime Forecast request| Forecast[Selected Forecast API]
  Forecast --> Cache[One bounded volatile WeatherSnapshot]
  Cache --> Display[Local Services diagnostics]
  Cache --> Web[LAN/captive Web presentation]
```

The browser's Geocoding call is a setup aid only. It downloads no UI/executable asset, owns no Forecast
request, and creates no second runtime cache or retry loop. Manual coordinate entry supports captive
access without upstream Internet. The mandatory `system_location` component owns the optional
WGS84 coordinate pair independently of its consumers. The firmware weather service alone owns
Forecast pacing, transport, parsing, retry, freshness, and the volatile snapshot. Its current/hourly time
axis is UTC; presentation converts it through the system zone. The provider receives coordinates and the
refresh-start UTC observation. Its explicit hourly range starts strictly at the next whole UTC hour and
contains six points; it is not shifted by later Web polls. The provider receives no
system-zone policy because the compact contract has no daily aggregation. Sunrise/sunset is not weather
provider/cache state: a future presentation or night-mode need may use a separate local astronomical
derivation from the shared coordinates and UTC date even when weather is disabled or unavailable.

The bounded current record includes provider-supplied air, apparent, and dew-point temperatures, relative
humidity, precipitation, weather code, wind speed/direction/gusts, and visibility. Dew point follows the
same volatile freshness and presentation-only boundary as every other weather value; it does not enter
canonical aggregation, derived evaluation, or driver inputs.

Weather is compiled into the connected product but starts disabled. Disabled operation performs no
provider DNS/HTTP/retry work and clears volatile weather data while retaining shared system-location settings.
When enabled, it waits for shared station-network/IP and valid-wall-clock prerequisites. A provider DNS,
TLS, HTTP, rate-limit, or payload failure remains a weather result rather than redefining the shared
network state. Recovery of a prerequisite allows an immediate attempt when the scheduled deadline and
provider restrictions permit it. Ordinary failures retain the
accepted bounded retry and freshness policy. The resulting snapshot is presentation-only in this
iteration and never enters canonical aggregation or evaluation.

### Weather-provider transition (`DEC-195`)

The station uses `IWeatherProvider` for non-blocking start/poll/cancel. One static CPU0 worker
selects a firmware-reviewed `IForecastProtocol` by provider ID and owns DNS, TLS, HTTP, request
deadlines and one shared response buffer. A protocol declares its profile and exact HTTPS host,
forms the provider request, and maps the response to typed weather records. The worker checks the
origin before connecting and does not follow redirects. WeatherAPI.com declares its query-key
parameter separately from its request URL. Yandex Smart Home declares a header key and a small
JSON POST body. The worker sends credentials only after TLS verification. The three admitted
protocols share the same response and presentation contracts. The weather service keeps private
protocol implementations and their shared JSON helpers in its `providers/` source directory.
Callers use the common protocol lookup and do not include provider-specific headers.

One shared 48 KiB PSRAM buffer serves all three protocols and carries the Yandex request body
before the response arrives. The per-response limits are 4 KiB for Open-Meteo, 48 KiB for
WeatherAPI.com and 8 KiB for Yandex. WeatherAPI.com requests selected fields, and the buffer
also accommodates a full two-date reply of the observed size. Hourly providers retain at most
six native forecast records within the anchored UTC window.

`WeatherService` owns generation, pacing, one volatile snapshot, expiry and removal of elapsed
forecast periods. Switching provider or active configuration occurs after the settings commit.
The old acquisition is cancelled, the cache is cleared, and an old generation cannot publish a
late result. A failed write leaves the old generation and cache intact. Retry floors and server
delays stay scoped to their provider across switches and temporary loss of prerequisites. Yandex
uses a fixed hourly refresh in place of the saved preference and reserves one-hour spacing when
each attempt is submitted, including attempts that later
fail or are cancelled.

The normalized model carries independent value validity, Enenra condition categories, source/access-profile
identity, provider data time/origin, true precipitation periods and distinct any/rain/snow probabilities.
Potential capabilities are static descriptor data; actual response coverage can be smaller. Request/auth/schema
differences stay inside adapters. Current and forecast completeness are independent; sparse/coarse coverage
does not become fabricated hourly weather. A provider change atomically invalidates the prior generation/cache
and cannot reuse its credentials or accept its late result. Pacing and applicable retention policy remain
station-owned; limited fields are not transport failure. The exact normative behavior is `WTHR-001` through `019`.

Web consumes the common projection and descriptor attribution. A later display weather page uses the
same snapshot. Configured and effective cadence are distinct. The browser's existing Geocoding aid remains
independent from forecast-provider selection. Protocol admission, resource estimates, normalized fixtures and
the implementation order are routed through [the provider contract note](research/WEATHER_PROVIDER_CONTRACT.md)
and [PLAN.md](../PLAN.md). The implemented wire fields are documented in `WEB_API.md`.

## Startup and topology construction

Startup persistence/discovery is separate from recurring acquisition. The station first loads the
accepted inventory through a narrow storage adapter. Only a genuinely absent record enters automatic
first enrollment; a corrupt, incompatible, or failed record stops topology construction without silently
redefining the accepted hardware. Providers are registered statically, a probe is run only for declared
endpoints, and no runtime driver is admitted on address ACK alone. BMP58x and SHT4x can both probe
`0x46`; the transport opens one handle. Discovery claims a provider on driver creation and skips
already matched endpoints so later probes cannot overwrite an accepted driver in that batch.
One compile-time provider table feeds registration, accepted-family availability, and full discovery.
Its row order defines registration precedence at shared endpoints. Its discovery-order field preserves
the order in which the full scan visits families.

```mermaid
flowchart TD
    boot[run_sensor_station] --> storage[Initialize NVS inventory domain]
    storage --> load[InventoryRepository loads and validates A/B slots]
    load --> kind{Load result}
    kind -- corrupt / incompatible / I/O error --> recovery[Publish blocking startup/system fault<br/>Do not construct sensor topology]
    kind -- absent --> registerAll[Register every compiled provider]
    kind -- valid --> registerExpected[Register only compiled provider families required by inventory]
    registerAll --> bus[Initialize EspI2cBus]
    registerExpected --> bus
    bus --> endpoint[Begin required endpoint probe]
    endpoint --> candidates[SensorProviderRegistry filters providers by endpoint]
    candidates --> probe[ISensorDriverProvider begin_probe / step_probe]
    probe --> decision{Positive identity?}
    decision -- no --> absent[Try remaining matching providers, then report optional device absent]
    absent --> more
    decision -- yes --> create[Provider returns its statically owned ISensorDriver]
    create --> preference[Resolve each source-capability ID through ordered product preference]
    preference --> sources[Register descriptor plus compact rank in Aggregator]
    create --> inputs[Register driver and input descriptors in DriverInputGraph]
    sources --> more{More configured endpoints?}
    inputs --> more
    more -- yes --> endpoint
    more -- no --> enrollment{First enrollment?}
    enrollment -- yes --> commit[Atomically commit complete positively identified set]
    enrollment -- no --> reconcile[Reconcile found identities with accepted inventory]
    commit --> reconcile
    reconcile --> expected[Project every accepted identity and expected capability]
    expected --> buildInputs[Register only matched drivers and build bounded acyclic input order]
    buildInputs --> buildEvaluators[Register and build EvaluatorPipeline DAG]
    buildEvaluators --> start[Start drivers in dependency order]
    start --> loop[Enter common recurring scheduler loop]
```

The currently enabled providers are `Scd4xProvider`, `Scd30Provider`, `Sht4xProvider`,
`Bme280Bmp280Provider`, `Bmp58xProvider`, `Sgp30Provider`, `Sgp4xProvider`, `Sps30Provider`, and `Sfa4xProvider`.
Each provider owns exactly one concrete driver object; the current profile does not support multiple
instances of one family. SFA40 emits only canonical formaldehyde; its local RHT is device-internal
compensation evidence. `AttentionEvaluator` consumes that independent canonical HCHO source through a fixed
30-minute/30-bucket window and emits `formaldehyde_condition`; it does not route HCHO through the VOC domain.

The resulting topology is immutable during ordinary operation. `SystemControl` is the bounded
presentation-independent command state for inventory changes. It owns one
RAM-only complete rescan proposal and its reconciliation result; it does not own drivers, I2C, NVS, UI, or
restart policy. Only the serialized station task performs sensor shutdown, discovery,
persistence and restart. Only Web Diagnostics offers inventory commands and proposal review.
It submits through one bounded
mailbox and reads secret-free operation and inventory snapshots. The product excludes periodic
hot-plug scanning and automatic adoption relative to an existing inventory.

Initial enrollment is a distinct case. When the inventory domain contains no record, startup exposes all
compiled providers, positively discovers the complete bounded set, atomically stores that result as the
first accepted inventory, and may continue with it without a confirmation step. A present corrupt,
incompatible, or unreadable record is not absence and instead enters a visible recovery/setup state.
With a valid record, normal startup exposes only provider families required by its expected identities.
A Web Diagnostics rescan quiesces affected acquisition, temporarily exposes the full compiled
provider set, and presents the diff. New or replacement identities remain diagnostic-only until the
complete proposed record is accepted atomically; rejection retains the previous topology and record.

### Controlled rescan and physical reset flow

[DEC-242](DECISIONS.md#inventory-rescan-dec-242) replaces the wait with acquisition on the
accepted, matched subset and a five-minute proposal lifetime. The scan reuses the same
provider-owned instances. Preserve the proposal by value and restore the accepted profile
using its own endpoints and identity checks before rebuilding active driver bindings.
A full scan can stop at the first device in a family, skipping a still-present accepted
device at a later address. Keep proposal-only identities out of measurements and maintenance.

The station task owns all four rescan outcomes. Its explicit states
are not a second scheduler: they distinguish a request waiting for the station task, an I2C/NVS operation
owned by that task, a proposal waiting for a local decision, and a required restart. This prevents a
display callback from blocking on I2C/NVS and makes it impossible to use a newly found device before its
complete inventory generation is committed.

In ordinary operation `SystemControl` remains `idle`: it schedules no work, scans no bus, and performs no
persistent access. The Web adapter authorizes and correlates a typed request but returns `202` before exposing it
to the station task; the existing station loop remains the sole executor:

| User flow | What the station task does | Persistent effect |
|---|---|---|
| Rescan, no difference | Scan compiled providers and resume matched accepted drivers | None |
| Rescan, difference found | Resume matched accepted drivers and keep a RAM proposal for five minutes | None until acceptance |
| Accept proposal | Recheck the authoritative generation, atomically write and verify the proposal, restart | Replace complete accepted inventory |
| Reject or expire proposal | Discard the RAM proposal and continue acquisition | None |

A matching generation and complete candidate on readback confirm acceptance even after a late
write error. Only a definite rejection with the previous generation still valid permits another
decision. A flash timeout can hide a programmed index until NVS reinitializes. If the result is
uncertain, control clears the proposal, reports the fault and restarts for ordinary slot selection
without replaying the write. First enrollment still stops in setup if verification fails.

The station clears the driver input graph and source selections in place. It reuses the accepted
startup path to register matches, reset assessment windows and start drivers. The evaluator
registrations depend on the accepted profile and remain fixed. The station retries both the Web
acquisition withdrawal and the latest complete
inventory diagnostics until the Web adapter has copied them. Status, driver-input and maintenance copies are
withdrawn together under the same short lock. The complete proposal remains available for a decision even if
the first publication attempt finds that lock busy.

```mermaid
flowchart TD
    local[Local system/diagnostics adapter] --> request{Confirmed command}
    request -- rescan --> quiesce[Station task stops acquisition<br/>withdraws current model]
    quiesce --> scan[Probe all compiled providers]
    scan --> proposal[Keep complete proposal and diff in RAM only]
    proposal --> changed{Inventory changed?}
    changed -- no --> active[Resume matched accepted drivers]
    changed -- yes --> resume[Resume matched accepted drivers]
    resume --> decision{Decision within five minutes?}
    decision -- reject or expire --> keep[Drop proposal and continue acquisition]
    decision -- accept --> guard[Verify proposal ID and authoritative generation]
    guard --> commit[InventoryRepository atomically writes and verifies complete proposal]
    commit -- rejected and previous generation verified --> decision
    commit -- authority unavailable --> restartVerify[Restart and load authoritative storage]
    commit -- success --> restartNew[Restart and construct topology from new authority]
```

The decision deadline starts after full discovery. The station checks it after dequeuing a command.
A definite rejection keeps the original deadline. A fatal discovery
or reconstruction failure returns through startup. An unchanged scan, rejection or expiry writes nothing.

Factory reset is deliberately outside the application and runtime command mailbox. Before application startup,
the pinned ESP-IDF bootloader enables the internal pull-up on dedicated GPIO8 and requires one continuous
three-second active-low sample. A momentary switch to ground therefore supplies physical confirmation rather than
a Web/UI authorization token; early release continues ordinary boot without changing project data. A confirmed
hold erases only `enenra_data` and then continues directly into the selected application. It does not erase system
NVS, OTA metadata, applications, coredump reservation, or manufacturer-owned sensor NVM. The
application observes an absent inventory and configuration and follows the normal first-enrollment path. Web and
local diagnostics only explain this procedure.

The two complete inventory records are read sequentially through one scratch blob. Each record carries
its own schema, exact length, CRC, and monotonic generation, so the highest valid complete generation is
authoritative. There is no separately persisted active-slot key: a missing, stale, or corrupt key would
still require scanning both records and would add another commit point. For this at-most-834-byte,
boot-only domain, validating both records is bounded and preserves fallback after an interrupted update.

The maintained N16R8 partition table isolates this domain in 32 KiB `enenra_data`. ESP-IDF and future Wi-Fi
state retain a separate 32 KiB `nvs`; 8 KiB `otadata`, a reserved 128 KiB coredump area, and two 4 MiB app
slots are outside both state domains. No factory app is present, and unused flash remains deliberately
unallocated.

The private network adapter is the lifecycle owner of ESP-IDF's default system `nvs`: it initializes that
partition before netif/Wi-Fi, applies ESP-IDF's standard erase-and-reinitialize recovery only for
no-free-pages or incompatible-version errors, and deinitializes it with the network platform. This path
never opens, erases, migrates, or changes the protection mode of `enenra_data`. Project factory reset
therefore remains scoped to project state, while an incompatible system partition may independently lose
only ESP-IDF-owned state needed to rebuild the radio stack.

`ProjectNvsPartition` is the single target-side initialization and erase owner for `enenra_data`.
Configuration and inventory adapters receive it by non-owning reference and refuse to open a namespace
until that owner reports `ready`; neither adapter initializes or erases the partition independently. The
ordinary development profile opens the partition explicitly as plaintext and reports that mode. The
protected profile first verifies that its build-selected key block is populated, has `HMAC_UP` purpose,
and is read-protected. It then asks ESP-IDF's HMAC security provider to derive the transient XTS
configuration, opens only `enenra_data` through `nvs_flash_secure_init_partition`, zeroizes the derived
configuration, and deregisters the provider. Any preflight, derivation, provider, or partition failure is
typed, logged, and fail-closed before a project namespace can open.

The runtime path contains no key-generation or eFuse-write operation. Selecting and provisioning the
device-unique key is a separate owner-controlled release operation under `Q-SEC-003`; the current adapter
can only consume and verify a key that already exists. Entering protected mode does not reinterpret a
plaintext `enenra_data` record: the later provisioning procedure must erase/re-enroll project data before
accepting secrets. Factory reset still deinitializes and erases only the project partition and never
changes eFuse state.

## Recurring sensor and data flow

One scheduler loop may service zero or more due drivers. Sensor cadences remain independent; this is not
a synchronized measurement round and no common sample history is accumulated. A driver whose manufacturer
algorithm requires fixed cadence retains its previous planned monotonic slot as the next-period anchor rather
than scheduling from command/response completion. Whole expired slots are skipped, not replayed; the shared
scheduler therefore provides `xTaskDelayUntil()`-equivalent no-drift timing without a private recurring task.

```mermaid
flowchart LR
    clock[Monotonic scheduler deadline] --> service[ISensorDriver::service]
    service --> io[II2cBus bounded transaction]
    io --> sensor[Physical sensor]
    sensor --> io
    io --> service

    service --> result[DriverOperationResult]
    result --> events[Lifecycle and acquisition events]
    result --> raw[Validated raw Metric view]
    raw --> ingest[Aggregator::ingest once per new observation]
    health[Driver state] --> select
    ingest --> select[Aggregator::canonical per capability]
    preference[Composition-owned source preference rank] --> select
    select --> canonical[Canonical metrics with selected-source provenance]

    canonical --> eval[EvaluatorPipeline]
    eval --> humidity[absolute_humidity_magnus_v1]
    eval --> attention[indoor_attention_v1 results]
    profile[Active transactional evaluator profile] --> attention

    canonical --> inputSet[Driver-input candidate set]
    humidity --> inputSet
    inputSet --> inputGraph[DriverInputGraph validation, coalescing, pacing]
    inputGraph --> update[ISensorDriver::update_input]
    inputGraph --> inputDiagnostics[Profile-sized driver-input snapshot]
    update -. affects later device samples .-> service

    events --> diagnostics[Bounded structured diagnostics]
    raw --> diagnostics
    canonical --> diagnostics
    humidity --> diagnostics
    attention --> diagnostics
    inputGraph --> diagnostics

    canonical --> stationView[StationModel current view]
    attention --> stationView
    inventory[Accepted inventory] --> stationView
    stationView --> diagnostics
    stationView --> publication[Bounded complete-generation publication]
    inputDiagnostics --> web
    publication --> display[Waveshare LVGL display]
    publication --> rgb[On-board RGB LED subscriber]
    publication --> history[Fixed volatile trend history]
    publication --> web[Local Web current-status adapter]
    history --> web
    web --> http[Private HTTP routes and bundled client]
    publication --> mqtt[MQTT telemetry adapter]
    mqtt --> broker[Configured local MQTT broker]
```

One scheduler pass is not one measurement. A driver emits a metric only when its physical device has completed a new
observation; readiness polls and more frequent service calls do not re-emit or statistically duplicate the prior
sample. The validated value enters `Aggregator::ingest` unchanged. Holding the last accepted observation preserves
its original evidence time and lets freshness age normally.
For each capability, one scan of registered sources determines both the configured preference
and the best currently eligible source.

The current iteration intentionally has no common source-conditioning stage. Manufacturer-configured device filters
remain driver/profile behavior; the PM assessment window and category hysteresis remain evaluator state; the trend
service performs its own non-overlapping reduction; and presentation controls only request/repaint cadence and
formatting. None of those consumers feeds a hidden smoothed value back into aggregation or driver inputs. A future
source-specific conditioner requires a new demonstrated need and accepted contract rather than a dormant seam.

A new driver that supplies only already-modelled capabilities does not alter evaluator code. A new human-relevant
canonical capability is different: `EVAL-014`/`AQI-020` require its assessment disposition to be completed alongside
the capability contract. Inclusion extends the versioned profile/domain/factor catalog rather than adding a sensor
model branch. Observation-only bring-up is a named temporary product state with a rationale and blocking task, not
the implicit result of forgetting the evaluator after publication and presentation work succeeds. Auxiliary and
diagnostic quantities remain non-participating only through an explicit SRS statement.

`AttentionProfile` is one fixed 197-byte encoded domain value, not a rule engine or collection of independent settings.
The configuration registry persists and validates one complete generation; station composition decodes it and
applies it to `AttentionEvaluator`. A changed generation clears only the evaluator's 300-bucket PM windows,
30-bucket HCHO window, and hysteresis candidates before the next evaluation. It does not change canonical metrics, inventory-derived domain
enablement, source preference, or driver state. An unrelated configuration commit advances the diagnostic
configuration generation without clearing evaluator state. The immutable `indoor_attention_v1` value remains the
byte-exact default and restore source.
The evaluator records the factory profile marker when it resets profile state and reuses it on subsequent passes.
Under `DEC-176`, `none` in the existing factor-action table excludes assessment as well as advice; otherwise
the fixed factory-compatible action accompanies assessment. No duplicate participation storage or migration
is needed. This masks assessed factors, not topology or canonical data. Deliberately excluded PM/comfort
inputs do not count as missing coverage; high/low comfort sides remain independent. A domain with no
participating factors is omitted, and all-excluded overall is unavailable. VOC selection also respects
accepted Index/tVOC topology and factor participation. The snapshot includes an eleven-bit exclusion mask,
projected as typed factor IDs for diagnostics/configuration. Under `DEC-177`, Web Status omits profile
disclosure and hides the recommendation panel for an available assessment with action `none`; it retains
actual advice and independent loading, unavailable-assessment, and system-health feedback.
Factory version 3 extends the version 2 VOC/NOx profile with the HCHO bands, margin, factor, and action;
configuration schema 9 rejects the older persisted generation rather than migrating it during
development. VOC assessment uses current VOC Index, falling
back to current tVOC without double counting. Switching those capabilities clears its transition candidate
because index points and ppb are unrelated units. NOx is a separate topology-enabled domain. Learning/coverage
caveats propagate as quality, never as a worse environmental level or a fabricated device fault.
The shared profile identity/generation/default flag in `AttentionSnapshot` qualifies every attention-derived
member emitted by that evaluation. It is not overloaded into `MetricProvenance::source_instance_id`, which remains
reserved for physical-source identity.

The solid path is the forward measurement path. The dashed feedback edge is deliberately constrained:

- its source is a canonical or derived metric, never another driver's raw value;
- `DriverInputGraph` checks capability, quality, age, domain, driver state, coalescing, and minimum
  dispatch interval before calling `update_input`;
- the concrete driver encodes an eligible value into its wire representation and reports either a real
  `applied` command or an `unchanged` no-op; only reinitialization invalidates that device-state comparison;
- after a physical input command, the concrete driver advances its existing next-command deadline by the
  manufacturer-defined completion time; common dispatch pacing does not replace device command sequencing;
- input application does not change source preference and does not cause recursive re-aggregation in the
  same cycle;
- an applied pressure or absolute-humidity value affects the sensor's later physical measurements;
- a missing, rejected, stale, or failed optional input remains diagnostic and does not block acquisition.

The implemented feedback paths are:

| Producer | Common metric | Consumer | Purpose |
|---|---|---|---|
| Canonical pressure source (BMP58x, BMP280 or BME280) | `atmospheric_pressure` | SCD4x | Ephemeral pressure compensation |
| Canonical pressure source (BMP58x, BMP280 or BME280) | `atmospheric_pressure` | SCD30 | Ephemeral pressure compensation |
| `evaluation::AbsoluteHumidityEvaluator` from canonical temperature and RH | `absolute_humidity` | SGP30 | Ephemeral humidity compensation |
| Canonical temperature and RH sources | `temperature`, `relative_humidity` | SGP4x | Paired per-measurement compensation; both current or both defaults |

SCD4x and SCD30 share pressure eligibility and encoded-value comparison. Each driver's descriptor
defines its pressure bounds, and each driver owns its pressure command and completion deadline.
SPS30, SHT4x, BMP58x, and the BME280/BMP280 driver declare no runtime inputs in the current profile.

`AbsoluteHumidityEvaluator` is a concrete stateless leaf in `firmware/evaluators`, not a sensor driver and not a
special core stage. Its `absolute_humidity_magnus_v1` producer ID names the coefficient set; the generic pipeline owns
dependency order, and the SGP30 driver separately owns its fixed-point command encoding. The target source graph omits
the concrete evaluator when SGP30 is disabled because no other maintained consumer currently declares the metric.

Source freshness remains a producer-profile value, but it is reviewed with acquisition cadence, command completion,
tolerated misses, and recovery rather than copied from the nominal sample interval. If a profile intends to preserve a
current source through tolerated transient misses, its freshness strictly covers that complete attempt window and
scheduler slack. Common `DriverLifecycle` separately retains current/consecutive error state and saturating boot-lifetime
acquisition-error evidence; a successful sample clears only the former. Thus Diagnostics can explain a recovered 60-ms
source incident without persistence, an unbounded event stream, or family-specific presentation logic.

`DriverInputGraph` is also the only owner allowed to assemble the cross-driver diagnostic view. After one
dispatch it matches every driver-owned input descriptor to exactly one driver-owned diagnostic record and
copies the result into `DriverInputDiagnosticsSnapshot`, whose capacity is the configured
`kDriverInputCapacity`. A missing or duplicate diagnostic is a contract error rather than a silently omitted
row. The snapshot distinguishes the most recent `applied`/`unchanged` outcome while last-application time and
provenance continue to mean a successful physical device command. The station task then publishes the self-contained copy to Web under the existing bounded handoff; the
HTTP task never traverses live driver pointers. The view preserves last successful provenance across later
missing/stale/rejected/failed states, adds no sensor transaction, and is neither history nor persistent state.

Component names express the implemented hardware boundary. `scd4x` follows Sensirion's family taxonomy:
one `Scd4xProvider` positively identifies SCD40/SCD41/SCD42/SCD43 at the single fixed `0x62` endpoint and
creates one `Scd4xDriver` whose immutable variant profile supplies exact identity, provenance, and evidence
to the common periodic state machine. Product composition ranks those sources separately.
`sht4x` likewise owns the manufacturer's common SHT40/SHT41/SHT43/SHT45 wire protocol. Its CRC-protected
serial has no documented model encoding and the device exposes no product-ID command, so positive matching
proves only the SHT4x family and physical serial. One bounded driver reports `model=SHT4x` and exposes the
family-level temperature and humidity sources. Accuracy-class differences do not leak into identity, discovery,
aggregation, inputs, or presentation because every supported variant has the same capabilities, source domain,
and maintained product preference.
`sgp4x` positively distinguishes SGP40 and SGP41 by CRC-valid model-specific command responses after
serial verification. Both expose VOC Index; only SGP41 exposes NOx Index. SGP30 concentration sources
remain separate capabilities. Target registration, index projection, and Room-condition integration follow
`DEC-171`/`DEC-173`. Two estimators are private fixed driver state, not core services. Their one-second raw
sampling is anchored to an absolute monotonic phase; response completion cannot accumulate drift, and a
complete overrun advances to the first future phase-aligned slot without catch-up estimator calls.
`bme280_bmp280` is instead an explicit
combined-product component: positive chip identity selects the BME280 or BMP280 capability set, and the
name deliberately does not imply a broader Bosch environmental-sensor family.

### RGB current-state output

The mandatory `rgb_status` component presents station status. Its pure
`RgbStatusProjector` receives one complete `StationSnapshot` pointer only during `update()`, copies no
model, retains no model pointer, and reduces the current environmental/device/system state to a bounded
color, intensity, and next-transition deadline. Host tests cover the no-model startup cue, every
environmental base, recovery, device-status failure, missing/failed device state, and inventory/storage
fault precedence.

Station composition owns `RgbSystemFaults`. Its `ConnectionReminder` combines the existing
network, MQTT and weather snapshots into one flag alongside inventory and storage faults.
It samples after the first room fade, on network service passes and live configuration changes.
Three monotonic start times track independent waits. The weather service supplies acquisition
history, effective cadence and freshness even during retries. No service imports RGB and
no service types enter its contract. The projector consumes the flags on each tick and sees
a complete sensor generation only on publication. Connectivity cannot change the room assessment.

`RgbStatusOutput` owns one ESP-IDF RMT transmit channel, a simple encoder and a fixed GRB
payload. The station initializes it before discovery. Probe waits wake at the earlier of the
acquisition and RGB deadlines. The station samples monotonic time again at service and publication.
Transmission is asynchronous with queue depth one. An ISR clears the pending flag on completion.
A busy channel schedules a retry. There is no separate animation task, timer or project allocation.

The no-model cue uses a fixed 320-entry physical 8-bit blue-intensity table with one entry per 10 ms,
avoiding runtime floating point and guaranteeing two complete approximately 3.2-second startup cycles
even when the first model arrives sooner. Each cycle starts and ends at stable zero and peaks at channel
level 48 on bright. The first environmental fade takes 1.2 seconds. Startup and that fade are
exclusive. An already-known fault waits for both and then begins at phase zero. Later cyan recovery
uses one pulse per 30-second cycle, while a persistent device/inventory/storage fault uses two magenta
pulses per 60-second cycle. During the long base interval a new signal starts immediately.
The projector shows the live room color for 400 ms between the two fault pulses and 1,200 ms
after each complete signal. Including that final pause, recovery occupies 2.4 seconds and a
fault pair occupies 3.8 seconds. The projector retains only the latest requested state while
the current pattern finishes. A pending change schedules a wake at the end of the pause even
without another publication. Returning to the original state keeps the repeat clock.
A first model arriving during a visible no-model fault waits for that pair to finish.

The shared connection reminder has the lowest priority. The projector preserves one repeat
deadline across maintenance, brief recovery and changes of cause. A reminder takes three
seconds including the final pause. Its peak is physical zero. See `DEC-226` and `DEC-227`.

The RGB projector maps the shared position to calibrated palettes and startup curves.
Steady colors use whole LED codes. The minimum uses the Dim palette for all room states.
For later room changes, count the absolute differences across channels in quarter codes.
Allow 500 ms plus 5 ms per quarter step, rounded to the nearest 10 ms tick and capped at 1.2 s.
The projector eases this shared count and apportions it across channels. Elapsed monotonic time
selects the current frame even after a late wake. Retargeting continues from the current base.
Maintenance pulse edges and ordinary RGB brightness changes take 400 ms on independent
clocks. Longer ambient fades use 40 ms interpolation steps to bound the cubic easing
calculation to 100 steps. Signal timing and the RMT refresh cadence stay unchanged.
A brightness change interpolates the palette entries before the live room fade and pulse
are evaluated. It preserves the current phase, including full black and the pauses between
pulses. Startup blends whole codes at the current breath phase. See `DEC-225` and `DEC-237`.

For the single GPIO48 pixel, a fractional frame carries four GRB samples in 12 bytes. Each
sample lasts 480 µs including the latch interval. RMT repeats the four samples five times in
hardware (9.6 ms total). The last sample is the nearest integer, which stays latched if the
next tick is late. Whole levels need one transmission and identical steady frames are skipped.
The startup table still supplies whole codes and zero stays dark. The RGB component checks
the numeric count during CMake configuration (`DEC-228`). Three and five pixels broadcast
the nearest code with one latch per chain. The [spatial motion trial](ROADMAP.md#deferred-enclosure-lighting)
is deferred. See the [DIY limits](HARDWARE_POC.md#diy-status-indicator).

### Primary display runtime

The mandatory `firmware/presentation/display` component owns the platform-neutral LVGL object tree under
the concise `DisplayUi` name. The exact portrait 320 by 480 SDL workbench compiles that same source and generated
design-token header, so it is the ordinary fast render/input fixture rather than a second UI implementation.
`DisplayDiagnosticsUi` now shares live read-only System/Network/Devices and detail widgets with the
simulator; synthetic values live only in `ui_simulator/diagnostics_fixture.*`. The implemented carousel
uses native horizontal gesture events, nested Back and a 60-second native input-inactivity return to
Status. A held pointer, an open Wi-Fi confirmation, or a pending local operation refreshes inactivity
until the interaction ends (`UI-023`). Passive diagnostics reads do not refresh it.
A root swipe rebuilds the next page in the existing screen and suppresses input until
release. One widget tree uses the fixed LVGL pool. Devices uses four-row fixed pages and separates
Readings from Diagnostics (`UI-023`, `DEC-202`/`205`). Previous and Next page within a list or readings. The fault
summary opens the first affected device, and Back restores the list page. Unchanged diagnostic
labels, styles and visibility are not rewritten.

System, Network and their nested views also use fixed layouts. Network opens Wi-Fi setup only
while the separate `DisplayBootstrapView` carries the current captive activation. The station
adapter copies the network-owned local bootstrap snapshot through a dedicated depth-one static
mailbox and reads the portal address from the AP netif. AP withdrawal overwrites the producer and
mailbox copies with empty values. The GUI clears its copies and closes the dedicated page. Its
password label borrows the GUI-owned buffer. Diagnostic and Web snapshots remain secret-free
(`NET-007`, `UI-037`).

While waiting for its first model, Status requests the same low-rate diagnostics snapshot. A blocking
storage or inventory state links to the System recovery page and withholds readings. A local Retry
tap queues one non-destructive restart request, consumed only by the station's diagnostics-only
loop. The separate bootloader reset remains the sole physical erase path (`UI-029`, `REC-006`).

An independent profile-sized `DisplayDiagnosticsView` owns every displayed string. The GUI asks for
updates through one atomic visibility flag. The station task projects its existing complete subsystem
snapshots at most once per second while requested, including platform resources, and copies the value
through a depth-one static PSRAM mailbox. Only the GUI consumes its incoming storage; retained text
references point into that GUI-owned lifetime, never producer storage. No service is called from a
gesture or widget callback. Startup/system health remains available without a current StationModel;
device measurements remain unavailable in that state. Devices → Readings shows selected canonical
numeric readings with age and quality under the source device (`DEC-207`). It uses a flat,
owned array bounded by canonical metric capacity. Each device owns its range in the array. Main
and diagnostic views retain separate copy budgets.
`EnvironmentSummarySelector` first reduces one complete `StationSnapshot` to presentation alternatives without
changing canonical-source selection: measured CO2 precedes eCO2, VOC Index precedes tVOC, while PM2.5/PM10, NOx,
temperature, and humidity remain independent. `DisplayMainProjector` then creates one fixed, LVGL-independent view
containing overall condition, dominant factor, a status line, catalogue-derived cards, and at most 36
existing five-minute trend points per supported series. Gas and particle traces are local to each reading
cell. The GUI reuses the previous projection to update only changed labels and styles. It rewrites
chart series when they change or become visible. Status group cards are passive. The projection
creates no history, threshold, or product identity field.
The main object tree deliberately omits persistent station branding and redundant healthy-state labels.
At the existing 500 ms display service cadence the station projects local time, network state
and the shared weather snapshot into the status line. The main projection checks the same
fault predicate as Devices before the queue copy. Its flag is independent of the network icon
and temperature. This adds no station calls from LVGL and leaves the full
diagnostic projection demand-driven. Web owns the visible advice (`DEC-241`).

The concrete target adapter in `main/platform/display/` owns the selected module's ST7796S SPI panel,
FT6336U system-I2C touch controller, shared SPI bus, backlight GPIO, LVGL port, and verified
orientation mapping. It uses the official LVGL port task on CPU1 at priority 4 with a 7,680-byte internal
stack. LVGL draws into two 320 by 20 RGB565 buffers in DMA-capable PSRAM and uses one
65,536-byte allocator pool in external BSS. There is no full framebuffer. The LCD uses
the default ESP-IDF SPI path. It stages up to 12,800 bytes of pixels in internal DMA
memory per strip. When LVGL needs a pending strip, its wait callback drains
queued SPI transfers with an empty ESP-LCD command instead of spinning on
the completion flag. The next ST7796 address command also collects completed
transfers. See the [DMA comparison](WORK_HISTORY.md#panel-memory-and-spi-staging).
Before the first panel command, the adapter attempts SDSPI card initialization so an inserted card
can safely share the bus. It releases the temporary device and deselects the card. Only display
debugging reads a test sector. See [hardware checks](HARDWARE_POC.md).

The [one-shot startup task](WORK_HISTORY.md#isolated-panel-startup) owns setup
through the first frame. The station waits up to 1,200 ms before continuing
to network and sensor startup. It never cancels a late task or reuses its
storage. The adapter holds the recursive LVGL lock across display registration
and first render. It drains the final strip before releasing the backlight.
The station and touch ISR observe readiness with acquire semantics before
using the queues or input handle. Late completion enables normal publication
of current data. A failed initialization leaves the panel unavailable until
restart. On a port init timeout the startup task suspends so a late LVGL
notification still has a valid recipient. The port can then run without a
registered display until reboot. A failed SPI drain suspends its caller to
preserve DMA buffer ownership. Draining confirms completion of queued work
only. The port ignores the return value of the panel draw call.

The station task projects into external fixed storage after history ingestion at most twice per second to
coalesce successive sensor arrivals. It suppresses an unchanged result and overwrites one depth-one
static queue. The GUI task polls every 100 ms and applies the latest complete view in one callback.
Concurrent history access is read-only at that point, while the existing Web mutex continues to serialize the sole
station-owned mutation against HTTP reads.

The station initializes the LCD backlight at zero duty before loading preferences.
During normal operation, at most twice a second the station passes a position
and fade duration to both outputs ([DEC-237](DECISIONS.md#brightness-modes-dec-237)).
Only distinct light samples advance the confirmation interval. Each of the three intervals
between adjacent levels has 1,000 steps. The RGB projector updates on the station task.
The LCD adapter publishes the pair atomically on position changes. In Automatic mode
VEML7700 integration overlaps panel setup. After the bounded wait the station
uses the first settled sample or the midpoint fallback. The GUI starts the
LCD fade only after both first-frame completion and release by the station.
Scheduled mode selects the configured night level whenever local time is unavailable.

The private [LcdBacklight](../firmware/main/platform/display/lcd_backlight.h) adapter owns
GPIO18, the LEDC channel, the quadratic conversion from perceptual level to duty and the
hardware startup ramp. It has no LVGL or panel dependency. The display adapter signals the
first frame and starts the autonomous ramp from the GUI task once the station releases it.
New requests wait for the programmed gradient to end on the monotonic clock. For subsequent
transitions or a rejected ramp, the [LCD trial](../firmware/main/platform/display/lcd_transition.h)
samples a perceptual curve on the GUI timer. LEDC interpolates duty between samples.
A target change starts from the completed segment. The default duration is 800 ms.
Ambient adjustments supply their own duration. A rejected segment falls back to a direct
PWM sample. A PWM failure restores full-brightness GPIO output after the first frame.

Recurring touch reads stay in the LVGL task and occur only while the active-low touch interrupt is asserted.
The project-owned input callback converts transient I2C failures into bounded diagnostics instead of using
the upstream convenience callback's fatal recurring-read assertion. UI activation remains a presentation
event; later product actions must return bounded commands to their owning services rather than mutate them
from the render task.

### Task ownership and core placement

The maintained target follows [DEC-175](DECISIONS.md#dual-core-task-placement-dec-175) and
[DEC-179](DECISIONS.md#weather-transport-isolation-dec-179): the existing FreeRTOS main task owns the
station lifecycle on CPU1 at priority 6; HTTP/MQTT/TCP-IP execute on CPU0 with their accepted priorities.
Wi-Fi, default events, esp_timer, and mDNS retain CPU0.
The selected LVGL GUI is one separate instantiated CPU1/4 consumer. It receives a bounded latest-only display view
projected from complete `StationModel` generations; subsequent pages return commands to the existing owning services,
never performing display I/O or rendering inside station publication.
RGB, VEML7700, history, aggregation, and sensor service remain in the station task.

After platform bring-up and before loading the accepted inventory, the station
joins the [shared task watchdog](DECISIONS.md#station-progress-watchdog-dec-248).
The five-second timer restarts once all subscribers have checked in. The age
of the last snapshot at timeout can therefore vary.
The main task acknowledges progress only after a completed endpoint probe,
a complete diagnostics-only service pass or successful StationModel publication.
Pending probes, idle waits, HTTP responses and failed model builds cannot
acknowledge station progress. Even with no network or drivers due, the scheduler
wakes for the next model refresh. A task timeout uses the ESP-IDF panic report
and reboot path. Platform diagnostics expose the reset reason.

Network policy and the Weather pacing/freshness/retry state machine remain station-owned. The Weather provider's
DNS/socket/TLS/HTTP/parse path is one explicit exception: a static CPU0/priority-4 worker exclusively owns its
ESP-TLS handle and incremental SDK HTTP parser, exchanging a generation-tagged request through a locked single slot and the result through a fixed queue.
The weather and MQTT workers erase transferred credentials under the same lock as slot consumption. Station
`start`/`poll`/`cancel` calls never perform transport or parsing; cancellation invalidates the generation and stale
results are discarded. Connection establishment is one native step bounded by the complete remaining 15-second
request deadline because the pinned asynchronous connector cannot safely resume after a short `select()` timeout;
later send/receive progress remains non-blocking. `DEC-182` also isolates potentially blocking MQTT SDK calls in a separate static CPU0/4
owner with latest-only control, immutable pending payload and generation-filtered events. Both workers retain
6 KiB internal stacks and block while idle; neither owns acquisition or a second service policy. SPI/DMA completion and touch interrupts later notify the GUI without doing
rendering in interrupt context; local-system I2C still has one bus owner and serialized transactions.
Task placement does not remove shared-memory/bus contention or flash-operation stalls.

## One recurring cycle

The current target composition executes these stages in order. The cycle ID in DEBUG/INFO records groups
records produced by the same scheduler iteration; it does not mean that every sensor produced a new
sample in that iteration.

```mermaid
sequenceDiagram
    participant S as StationRuntime scheduler
    participant D as Due ISensorDriver instances
    participant A as Aggregator
    participant E as EvaluatorPipeline
    participant I as DriverInputGraph
    participant M as StationModel
    participant H as TrendHistoryService
    participant O as Diagnostics / current-state outputs

    S->>D: service(fresh dispatch time) for each due driver
    D-->>S: raw metrics, lifecycle state, events, next_action_ms
    S->>A: update driver state and ingest raw metrics
    S->>A: canonical(capability, now_ms) for every catalog output
    A-->>S: selected canonical metrics and source changes
    S->>E: evaluate(canonical inputs, now_ms)
    E-->>S: derived metrics and AttentionSnapshot state
    S->>I: dispatch(canonical pressure + derived absolute humidity)
    I->>D: update_input only for eligible bindings
    D-->>I: applied, unchanged, staged, pending, rejected, or failed result
    S->>M: begin + expected/live devices + available canonical metrics + attention + finish
    M-->>S: complete current StationSnapshot or no published generation
    S->>H: ingest complete generation
    S->>O: publish latest complete model to enabled output adapters
    S->>O: bounded raw/canonical/derived/input/lifecycle records
    opt accepted sample and periodic snapshot deadline
        S->>O: records read from current StationSnapshot
    end
```

`next_deadline()` takes the earliest driver or pending-input action. Periodic snapshot logging is
rate-limited opportunistically when a driver sample is accepted. Drivers expose bounded state-machine
steps instead of creating private recurring tasks or blocking the common loop until a sensor becomes
ready.

Each driver receives a fresh monotonic timestamp immediately before servicing; preceding I2C work
cannot leave its deadline checks using the beginning of the pass. Canonical evaluation then uses a
refreshed time so those observations are not future-dated. This is not a hard real-time deadline guarantee.
For SGP4x, the input graph acknowledges cached `staged` values without counting them as applied.
The driver checks both canonical T/RH observations again at measurement dispatch, sends either both
encoded values or both defaults, and records only successful canonical-pair commands as physical applications.

## System diagnostics boundary

MCU platform/resource observation is deliberately parallel to the environmental pipeline. Fixed-capacity
types in `enenra_core` carry platform, resource, enabled-feature, and station-loop evidence without an
ESP-IDF dependency. The target `platform_diagnostics` adapter maps official ESP-IDF build/reset/chip,
heap-capability, monotonic-time, and current-task stack-high-water APIs into those values. It does not
implement `ISensorDriver` or `IEvaluator`, enter discovery/inventory, or become a canonical source,
derived environmental metric, or driver input.

Firmware identity includes the exact `esp_app_desc_t` compiler date/time strings already embedded in the running
image. They remain non-time-zoned diagnostic labels: the adapter does not parse them, persist them, or feed them into
the wall-clock service. Driver-input presentation similarly combines the typed application outcome with retained
physical-application time; `unchanged` means an earlier value remains applied, not that application never occurred.

Heap, PSRAM, uptime, and the requesting task's stack are captured only while serving a diagnostics
request. There is no dedicated diagnostics task, timer, periodic resource sampler, runtime log registry,
or serial-only `system` module. The serialized station loop updates a small saturating accumulator at its
existing cycle boundary; every completed 30-second window publishes cycle count, total/maximum pass wall
time, maximum scheduler lateness, wall-time share, and the station task's lifetime stack high-water mark
through the same value contract. The accumulator does not query heap or PSRAM and disappears from a build
without the current Web diagnostics client.

Station-cycle wall elapsed time includes synchronous peripheral waits and diagnostic output as well as
executing code. It is useful latency/load evidence for the composition root, but it is not global or
per-core CPU utilization. Accurate dual-core utilization would require an explicitly selected and
measured run-time accounting profile; it is not inferred from these values.

Startup/persistent-subsystem health remains a separate event-driven `SystemHealthSnapshot` because it
must remain available when no `StationModel` can be published. The Web Diagnostics view joins that stable
health snapshot with request-time platform evidence as presentation only. Recovery/reinitialization and
rescan commands remain separately confirmed control operations; the physical boot-time factory reset remains a
storage-owned recovery path that diagnostics can only explain. Diagnostics cannot become an alternate acquisition,
evaluation, or mutation path. The primary panel consumes its own bounded projection for System/Network/Devices,
local recovery, and hardware guidance.

## Data contracts and ownership

Every environmental or derived value uses the same fixed-size `Metric` contract. Units belong to the
static capability catalog and are not repeated in each metric instance.

| Stage | Kind/contract | Owner and lifetime | Meaning |
|---|---|---|---|
| Driver output | `MetricKind::raw`, `DriverOperationResult::metrics` | Concrete driver owns a bounded metric buffer; returned `span` is valid until its next mutating operation | One validated source measurement with acquisition time, quality, and physical-instance provenance |
| Source selection | `CanonicalResult` / `MetricKind::canonical` | Product composition resolves ordered preferences once; `Aggregator` owns one bounded descriptor/rank slot per registered source/capability | Earliest-tier currently eligible source for one capability; no averaging or fusion |
| Evaluation | `MetricKind::derived`, `EvaluatorPipeline::derived_outputs()` | Pipeline owns bounded workspace until its next evaluation | Absolute humidity and typed attention outputs derived from canonical/earlier derived inputs |
| Driver feedback | `DriverInputUpdate` and `DriverInputDiagnostic` | `DriverInputGraph` owns bounded binding/pending state; driver owns its diagnostic state | Validated, paced manufacturer-supported context plus observable application state |
| Device health | `DriverDiagnosticSnapshot`, `OperationError`, and `DiagnosticEvent` | Concrete driver owns lifecycle and optional manufacturer-status state; operation returns at most two bounded events | Typed transport/protocol/validation/lifecycle evidence and safe device-reported faults, separate from environmental quality |
| Accepted hardware | `AcceptedInventory`, `InventoryReconciliation`, and `InventoryRepository` | Repository owns the selected complete generation; startup owns the current found set and reconciliation result | Versioned physical identity/capability authority and matched/missing/replaced/unsupported device state, independent from canonical metric availability |
| Inventory diagnostics | `InventoryDiagnosticsSnapshot` | Station task builds one self-contained profile-sized value from repository, complete observed set, reconciliation, and `SystemControlSnapshot`; presentation receives value copies | Read-only accepted/current-or-proposed identities and per-device match state without discovery, persistence, or mutation authority |
| Sensor maintenance | `MaintenanceOperation`, driver-owned `MaintenanceDiagnostic`, and compact `MaintenanceDiagnosticsSnapshot` | Concrete driver owns eligibility/progress/result; station task serializes one typed concrete-instance request and publishes capability copies/events | Explicit allowlisted operation control without persistence, raw measurement ownership, or family-specific upper-layer branches |
| Evaluator policy | `AttentionProfile` fixed 197-byte codec | Configuration owns the persisted generation; `AttentionEvaluator` owns one active value and transient PM/HCHO/hysteresis state | Immutable factory identity plus one coherently validated expert override; runtime domains remain inventory-derived |
| Human-oriented result | `AttentionSnapshot` plus derived attention metrics | `AttentionEvaluator` owns its last bounded snapshot | CO2, PM, formaldehyde, VOC, NOx, comfort, overall severity, dominant factor/action, and active-profile diagnostics |

`MetricProvenance` retains the producing algorithm/driver, primary physical source, additional bounded
source identities, and contributor capabilities. Canonical selection preserves physical provenance;
derivations merge it rather than replacing it with an untraceable value.

Value validation has three deliberately separate levels. The capability catalog defines only the common
semantic domain shared by every compatible source, such as finite temperature, 0 through 100 percent
relative humidity, or non-negative particle concentration. A concrete driver owns its sensor's technically
admissible output domain. Inside that domain it also classifies any narrower manufacturer-guaranteed
accuracy/performance interval: a value outside that interval remains the original accepted value with
`degraded/accuracy_not_guaranteed` quality. The aggregator neither reapplies device-specific ranges nor
improves producer quality; it checks the common type/semantic domain and selects among usable sources.

## Interface inheritance

Only stable substitution points use virtual dispatch. Concrete implementations are final and statically
owned; RTTI, heap-owned polymorphism, and concrete implementation inheritance are absent.

Each driver explicitly declares inputs and maintenance operations. An empty declaration always
means no corresponding I/O, no input diagnostics for absent inputs, and an unsupported response.
`ISensorDriver` supplies these stateless defaults. A driver advertising a capability implements
its handlers. Probe results carry identity and the next deadline. Providers own protocol phases.
See [sharing code](CODING_STANDARD.md#sharing-code).

```mermaid
classDiagram
    class II2cBus {
        <<interface>>
        +write(address, bytes) IoResult
        +read(address, bytes) IoResult
        +write_read(address, writeBytes, readBytes) IoResult
    }
    class EspI2cBus
    II2cBus <|.. EspI2cBus

    class IInventoryStorage {
        <<interface>>
        +read_slot(slot, output) InventoryStorageReadResult
        +write_slot(slot, bytes) InventoryStorageResult
        +erase_domain() InventoryStorageResult
    }
    class NvsInventoryStorage
    IInventoryStorage <|.. NvsInventoryStorage

    class ISensorDriverProvider {
        <<interface>>
        +endpoints() span
        +begin_probe(endpoint, now) ProbeResult
        +step_probe(bus, now) ProbeResult
        +create(bus) ISensorDriver*
        +reset()
    }
    class Scd4xProvider
    class Scd30Provider
    class Bme280Bmp280Provider
    class Bmp58xProvider
    class Sgp30Provider
    class Sps30Provider
    ISensorDriverProvider <|.. Scd4xProvider
    ISensorDriverProvider <|.. Scd30Provider
    ISensorDriverProvider <|.. Bme280Bmp280Provider
    ISensorDriverProvider <|.. Bmp58xProvider
    ISensorDriverProvider <|.. Sgp30Provider
    ISensorDriverProvider <|.. Sps30Provider

    class ISensorDriver {
        <<interface>>
        +identity() DriverIdentity
        +capabilities() span
        +input_descriptors() span
        +start(now) DriverOperationResult
        +service(now) DriverOperationResult
        +update_input(update, now) DriverInputResult
        +maintenance_operations() span
        +maintain(operation, now) OperationStatus
        +diagnostics() DriverDiagnosticSnapshot
        +shutdown(now) DriverOperationResult
    }
    class Scd4xDriver
    class Scd30Driver
    class Bme280Bmp280Driver
    class Bmp58xDriver
    class Sgp30Driver
    class Sps30Driver
    ISensorDriver <|.. Scd4xDriver
    ISensorDriver <|.. Scd30Driver
    ISensorDriver <|.. Bme280Bmp280Driver
    ISensorDriver <|.. Bmp58xDriver
    ISensorDriver <|.. Sgp30Driver
    ISensorDriver <|.. Sps30Driver

    class IEvaluator {
        <<interface>>
        +descriptor() EvaluatorDescriptor
        +evaluate(inputs, now, outputs) EvaluationStatus
        +reset()
    }
    class AbsoluteHumidityEvaluator
    class AttentionEvaluator
    class StationModel {
        owned_current_snapshot
        transactional_assembly
    }
    IEvaluator <|.. AbsoluteHumidityEvaluator
    IEvaluator <|.. AttentionEvaluator
```

Host-test fake buses, drivers, providers, and evaluators implement the same interfaces but are test-local
types rather than production subclasses shown above.

## Composition and ownership

Inheritance does not describe most of the design. The composition root and provider objects establish
the actual lifetimes; registries and pipelines retain bounded non-owning pointers to those objects.

```mermaid
classDiagram
    class StationRuntime {
        <<composition_root>>
    }
    class EspI2cBus
    class NvsInventoryStorage
    class InventoryRepository {
        owned_A_B_blobs
        owned_current_generation
    }
    class SensorProviderRegistry {
        non_owning_provider_slots
    }
    class DriverInputGraph {
        non_owning_driver_slots
        bounded_input_bindings
    }
    class Aggregator {
        bounded_source_slots
    }
    class EvaluatorPipeline {
        non_owning_evaluator_slots
    }
    class AbsoluteHumidityEvaluator
    class AttentionEvaluator
    class ISensorDriverProvider
    class ISensorDriver
    class IEvaluator
    class DriverLifecycle {
        <<value_helper>>
    }

    StationRuntime *-- EspI2cBus
    StationRuntime *-- NvsInventoryStorage
    StationRuntime *-- InventoryRepository
    StationRuntime *-- SensorProviderRegistry
    StationRuntime *-- DriverInputGraph
    StationRuntime *-- Aggregator
    StationRuntime *-- EvaluatorPipeline
    StationRuntime *-- AbsoluteHumidityEvaluator
    StationRuntime *-- AttentionEvaluator
    StationRuntime *-- StationModel

    InventoryRepository o-- NvsInventoryStorage : narrow storage interface

    SensorProviderRegistry o-- ISensorDriverProvider : non-owning registration
    DriverInputGraph o-- ISensorDriver : non-owning registration
    EvaluatorPipeline o-- IEvaluator : non-owning registration
    ISensorDriverProvider *-- ISensorDriver : concrete provider owns one
    ISensorDriver *-- DriverLifecycle : each concrete driver composes one
```

The final two relations describe the concrete implementations, not storage inside the abstract base
types. Every concrete provider contains one concrete driver value. Every concrete driver contains one
`DriverLifecycle` value for common error-counting, recovery-step selection, and failed-reprobe pacing.
Sensor protocol phases, command timing, conversion, and warm-up rules remain in the concrete driver;
`DriverLifecycle` is intentionally not a base-class state-machine hierarchy.

`IoResult` is the fixed-size bus-adapter result: a portable transport category, the attempted bounded I/O
operation (`probe`, `write`, `read`, or `write_read`), and opaque native numeric detail. Concrete drivers base
policy only on the category and map a runtime failure into `OperationError`, so upper layers remain independent
of ESP-IDF while diagnostics can distinguish a rejected command from a missing response.
`OperationError` is the allocation-free cross-driver failure value: a stable common status, an operation
context, the attempted I/O operation when applicable, and bounded numeric detail. Both common values remain at
most eight bytes. `DriverLifecycle` retains the triggering/recovery error, while the
optional device-status member of `DriverDiagnosticSnapshot` separately retains the last safe manufacturer
status read, raw register, known fault mask, and its own typed read error. Only SPS30 currently exposes such a
runtime-safe hardware status register. Its driver reads the non-clearing register before the first
poll at the end of each 30-second warm-up, every 60 seconds thereafter and when recovery starts.
A failed background read
does not replace a measurement result, increment acquisition counters, change lifecycle, alter metrics, or start
recovery. A failed read retains the last confirmed mask. A positive SPEED warning limits otherwise
valid PM to degraded. A FAN or LASER fault invalidates even the most recent fresh frame and
prevents its use in room assessment. Other drivers report the capability unsupported; their ordinary data/status paths already feed typed
acquisition diagnostics, while production or disruptive self-test commands are not part of startup, acquisition,
or automatic recovery.

SPS30 hard validation emits a bounded `measurement_rejected` event for non-finite, negative, or
internally inconsistent cumulative-bin data. Its numeric detail is the failed output index and the event
payload stores the exact IEEE-754 bits; the complete frame is rejected atomically without a second
diagnostic buffer. Finite non-negative internally consistent values outside the datasheet's guaranteed
mass/number accuracy interval are instead published unchanged as `degraded/accuracy_not_guaranteed`.
The first such episode, and a later change in its affected-channel mask, emits a bounded
`measurement_accuracy_not_guaranteed` warning; identical contiguous repeats are suppressed using only
volatile driver state and never enter lifecycle recovery.

Maintenance is a separate typed control path over the same driver boundary, not a special measurement or
presentation state. Each `ISensorDriver` advertises a fixed operation span and owns its current
`MaintenanceDiagnostic`; unsupported drivers advertise an empty span. The generic core router accepts one concrete
instance and operation, verifies that advertisement, and invokes only the matching driver. A depth-one Web mailbox
hands an authorized request to serialized station orchestration; the HTTP task never calls a driver. Station
orchestration records admission/progress/terminal transitions, publishes a compact capability snapshot, and appends
typed volatile significant events. The Web read joins those capabilities with identity and current health already
present in `StationSnapshot`, avoiding a second full device snapshot. Driver state remains the authority for whether
acquisition is excluded, when a result is terminal, and how ordinary recovery begins.

For SPS30 `fan_cleaning`, the driver issues command `0x5607` once in Measurement-Mode, waits ten seconds without
ordinary acquisition, and then resumes data-ready polling. Success requires a fresh validated frame; a 15-second
deadline enters ordinary SPS30 recovery, while an immediate command transport failure resumes acquisition without
blind retry. Existing canonical values only age and become stale. No maintenance progress or event is persisted,
and neither environmental attention nor RGB presentation interprets cleaning as a sensor fault.

Under `MAINT-012` the same route carries explicit bounded CO2 maintenance parameters. Each SCD driver
owns a fixed `ScdCalibration` sequencer with its manufacturer's command/delay/reference policy; it is
composed with, not inherited from, the existing acquisition driver. Common orchestration still sees
only operation capabilities, parameters and diagnostics, never model-name branches. FRC preparation
keeps acquisition active and freezes runtime compensation; an acquisition failure aborts preparation.
Only command phases exclude acquisition. SCD4x stops before idle-only commands and starts afterwards;
SCD30 performs FRC in continuous mode. Completion requires protocol evidence and a subsequent sample,
not a claim that the operator supplied a correct reference. Failed writes/reads do not replay mutations.

ASC is a read-only, best-effort setting diagnostic distinct from lifecycle errors and calibration
provenance. SCD30 reads at initialization/recovery; SCD4x uses its positive probe and recovery idle
window. There is no periodic stop just to read ASC. Explicit changes read before writing and skip NVM
when unchanged. SCD30 owns implicit setting persistence; SCD4x performs one persist/reinit/readback.
Full SCD4x reset clears settings and learned history, whereas SCD30 has no documented factory rollback.
No project baseline copy, calibration-history persistence, new task or dynamic allocation is added.

`Aggregator`, `SensorProviderRegistry`, `DriverInputGraph`, `EvaluatorPipeline`, and `StationRuntime` are
also not subclasses of a framework base. They are cohesive fixed-storage services composed directly
because the current product has no accepted runtime substitution need at those seams.

## Concrete source map

| Responsibility | Primary source |
|---|---|
| Common metric, identity, provenance, quality, and bounded containers | [`firmware/core/enenra_core/include/enenra/core/metric.h`](../firmware/core/enenra_core/include/enenra/core/metric.h) |
| I2C, provider, runtime-driver, input, lifecycle-operation contracts | [`firmware/core/enenra_core/include/enenra/core/sensor_driver.h`](../firmware/core/enenra_core/include/enenra/core/sensor_driver.h) |
| Positive-match provider registry | [`firmware/core/enenra_core/include/enenra/core/sensor_registry.h`](../firmware/core/enenra_core/include/enenra/core/sensor_registry.h) |
| Common lifecycle policy helper | [`firmware/core/enenra_core/include/enenra/core/driver_lifecycle.h`](../firmware/core/enenra_core/include/enenra/core/driver_lifecycle.h) |
| Typed maintenance capabilities, concrete-instance routing, and bounded diagnostics | [`firmware/core/enenra_core/include/enenra/core/maintenance.h`](../firmware/core/enenra_core/include/enenra/core/maintenance.h) |
| Canonical source selection | [`firmware/core/enenra_core/include/enenra/core/aggregator.h`](../firmware/core/enenra_core/include/enenra/core/aggregator.h) |
| Ordered product source preference and descriptor-to-rank resolution | [`firmware/main/station/source_preferences.h`](../firmware/main/station/source_preferences.h) |
| Driver-input graph and dispatch | [`firmware/core/enenra_core/include/enenra/core/driver_input.h`](../firmware/core/enenra_core/include/enenra/core/driver_input.h) |
| Evaluator interface and DAG | [`firmware/core/enenra_core/include/enenra/core/evaluator.h`](../firmware/core/enenra_core/include/enenra/core/evaluator.h) |
| Absolute-humidity derivation | [`firmware/evaluators/absolute_humidity/include/enenra/evaluation/absolute_humidity.h`](../firmware/evaluators/absolute_humidity/include/enenra/evaluation/absolute_humidity.h) |
| Indoor attention evaluation | [`firmware/core/enenra_core/include/enenra/core/attention.h`](../firmware/core/enenra_core/include/enenra/core/attention.h) |
| Accepted-inventory identity, codec, repository, and reconciliation | [`firmware/core/enenra_core/include/enenra/core/inventory.h`](../firmware/core/enenra_core/include/enenra/core/inventory.h) |
| Fixed-capacity setting descriptors, codec, validation, and live transaction service | [`firmware/core/enenra_core/include/enenra/core/configuration.h`](../firmware/core/enenra_core/include/enenra/core/configuration.h) |
| Bounded station credentials and encoded DHCP/static/SNTP configuration | [`firmware/services/network_service/include/enenra/network/network_configuration.h`](../firmware/services/network_service/include/enenra/network/network_configuration.h), [`network_profile.h`](../firmware/services/network_service/include/enenra/network/network_profile.h) |
| Controlled rescan/accept/reject command state | [`firmware/core/enenra_core/include/enenra/core/system_control.h`](../firmware/core/enenra_core/include/enenra/core/system_control.h) |
| Startup and persistent-subsystem health distinct from environmental/sensor state | [`firmware/core/enenra_core/include/enenra/core/system_health.h`](../firmware/core/enenra_core/include/enenra/core/system_health.h) |
| Current multi-device station view | [`firmware/core/enenra_core/include/enenra/core/station_model.h`](../firmware/core/enenra_core/include/enenra/core/station_model.h) |
| Mandatory bounded volatile trend ring and revision-bound range reads | [`firmware/services/trend_history/include/enenra/history/trend_history.h`](../firmware/services/trend_history/include/enenra/history/trend_history.h) |
| Shared UTC wall-clock, generated IANA time-zone catalogue, and time setting | [`firmware/services/system_time`](../firmware/services/system_time) |
| Shared WGS84 coordinate pair, validation, and setting descriptors | [`firmware/services/system_location`](../firmware/services/system_location) |
| Bounded provider-neutral weather state, pacing, freshness, Forecast codec, and consumer settings | [`firmware/services/weather_service`](../firmware/services/weather_service) |
| Shared bounded byte cursors | [`firmware/shared/binary_codec`](../firmware/shared/binary_codec) |
| Shared allocation-free JSON reader/writer | [`firmware/shared/json_codec`](../firmware/shared/json_codec) |
| Strict owner-password request policy and target-neutral Web runtime seam | [`firmware/presentation/web_status`](../firmware/presentation/web_status) |
| Sensirion-family I2C word/CRC protocol helper | [`firmware/drivers/common/sensirion_i2c`](../firmware/drivers/common/sensirion_i2c) |
| Pinned human-readable Preact/uPlot client and deterministic embed generator | [`firmware/web`](../firmware/web) |
| Private ESP-IDF HTTP server and route adapter | [`firmware/main/platform/web/web_status_http.cpp`](../firmware/main/platform/web/web_status_http.cpp) |
| Weather protocol interface and shared ESP-IDF HTTPS worker | [`forecast_protocol.h`](../firmware/services/weather_service/include/enenra/weather/forecast_protocol.h), [`esp_weather_provider.cpp`](../firmware/main/platform/esp_weather_provider.cpp) |
| Brightness preferences, schedule and ambient position for both outputs | [`firmware/presentation/brightness`](../firmware/presentation/brightness) |
| RGB projection, precomputed timing profile, and ESP-IDF RMT output | [`firmware/presentation/rgb_status`](../firmware/presentation/rgb_status) |
| Maintained target endpoint/capability composition and source preference | [`firmware/main/station/station_profile.h`](../firmware/main/station/station_profile.h), [`source_preferences.h`](../firmware/main/station/source_preferences.h) |
| ESP-IDF physical-bus adapter and controller/GPIO profile | [`firmware/main/platform/esp_i2c_bus.h`](../firmware/main/platform/esp_i2c_bus.h), [`esp_i2c_bus.cpp`](../firmware/main/platform/esp_i2c_bus.cpp), [`firmware/main/station/station_profile.h`](../firmware/main/station/station_profile.h) |
| ESP-IDF NVS inventory adapter and confirmed project-partition erase | [`firmware/main/platform/inventory_nvs.h`](../firmware/main/platform/inventory_nvs.h), [`inventory_nvs.cpp`](../firmware/main/platform/inventory_nvs.cpp) |
| ESP-IDF NVS user-configuration adapter | [`firmware/main/platform/configuration_nvs.h`](../firmware/main/platform/configuration_nvs.h), [`configuration_nvs.cpp`](../firmware/main/platform/configuration_nvs.cpp) |
| Shared plaintext/protected project-NVS initialization and erase owner | [`firmware/main/platform/project_nvs_partition.h`](../firmware/main/platform/project_nvs_partition.h), [`project_nvs_partition.cpp`](../firmware/main/platform/project_nvs_partition.cpp) |
| Maintained N16R8 flash ownership and OTA-slot reservation | [`firmware/partitions.csv`](../firmware/partitions.csv), [`firmware/sdkconfig.defaults`](../firmware/sdkconfig.defaults) |
| Static composition, discovery, scheduler, and station diagnostics | [`firmware/main/station/sensor_station.cpp`](../firmware/main/station/sensor_station.cpp) |
| Platform/resource diagnostics contract and ESP-IDF capture | [`firmware/core/enenra_core/include/enenra/core/platform_diagnostics.h`](../firmware/core/enenra_core/include/enenra/core/platform_diagnostics.h), [`firmware/main/platform/diagnostics/platform_diagnostics.cpp`](../firmware/main/platform/diagnostics/platform_diagnostics.cpp) |
| Concrete environmental sensor providers and system peripheral drivers | [`firmware/drivers/`](../firmware/drivers), fixed composition in [`sensor_station.cpp`](../firmware/main/station/sensor_station.cpp) |

## Current endpoint and deferred boundaries

After every successful evaluator cycle the station rebuilds a fixed-capacity `StationSnapshot`
containing every accepted-device identity/health
record, one canonical metric slot for every capability expected by that accepted inventory, and the
evaluator-owned `AttentionSnapshot`. A missing/replaced device or omitted driver remains an explicit
device fault; independently, an expected canonical metric can contain current fallback data or an
unavailable value when no eligible source exists. Capability units remain catalog metadata; metric
timestamp, quality, reason, and provenance are copied unchanged. The same current object supplies the
periodic structured snapshot log, current presentation adapters, and the mandatory trend-history input
boundary.

Normal environmental presentation does not independently join driver, raw, aggregator, or evaluator
state: it consumes the latest complete generation, and absence of one is itself the ordinary startup/
no-current-model condition. A blocking persistence/startup fault is supplied independently as bounded
system state solely so system/diagnostics can explain and recover from a failure that prevents any model
generation. This does not move acquisition, freshness, selection, evaluation, or sensor values outside
the model boundary.

Assembly is serialized in the station loop. `begin()` withdraws the old generation, rejected input or a
device/metric-count mismatch leaves no current generation, and `finish()` publishes only the complete
replacement. The model receives the accepted expected-capability mask and represents every accepted
identity, including missing/replaced/unsupported health, without owning enrollment or replacement.
Competing raw samples, formatting/layout policy, and inventory transactions remain diagnostics or other
owning contracts. The RGB subscriber projects each published model without taking ownership of it.
Station composition calls the mandatory fixed trend service at the same post-publication boundary. The
primary panel consumes a bounded view on the CPU1 LVGL task, Web copies bounded snapshots for the HTTP
task, and runtime-optional MQTT uses its CPU0 worker. Output-specific work stays with each adapter.
Display pages are projections owned inside one UI subscriber. A subscriber may coalesce superseded
generations when its contract requires only the latest state. The Web adapter copies continuous complete
station generations at least 100 ms apart. First publication, withdrawal and monotonic rewind remain
eligible immediately and use the same short reader lock.
The accepted presentation contract requires every enabled local presentation subscriber to observe a
complete generation within one second of publication; its synchronization mechanism must preserve this
ownership boundary.

Human-facing projection has two roles without creating two data models. The ordinary room viewer receives
the main summary: current condition, need for action, dominant reason, and a visible device/data-health cue
without sensor-specific knowledge. The technical owner/maintainer reaches per-domain measurement context
and system/diagnostics for identity, provenance, inventory, configuration, maintenance, and recovery.
Progressive disclosure is therefore a projection/layout responsibility over the same complete
`StationModel` plus the bounded startup/system fault state; it does not authorize another acquisition or
evaluation path. Shared presentation metadata preserves environmental level, device/data-health, urgency,
factor, and action meaning across display, RGB, and Web. Each adapter may omit
unsupported detail or choose a modality-specific rendering, but cannot reinterpret those semantics.

### Connected service and UI boundaries

The accepted connected iteration adds services and adapters around the same domain boundaries; none is a
second sensor pipeline or a new owner of station truth:

- a presentation-independent configuration registry owns descriptors, validation, transactional apply,
  persistence classification, secret classification, and active/pending/restart-required state. The evaluator
  profile is one expert/non-secret/live structured descriptor: its owner-aware codec rejects an incoherent object
  before the ordinary configuration transaction can apply or persist any part of it;
- one owner-authorization service owns the versioned verifier record, fixed password verification, and
  single volatile global throttle. Web handlers call it before an owning service may mutate state; it
  does not own configuration validation, operation confirmation, or product data;
- LAN and captive Web access the registry and the guarded inventory and maintenance transactions. The
  local display consumes diagnostic projections and submits the approved Wi-Fi and storage recovery actions;
- LAN and captive access serve one reproducibly built local Preact/TypeScript/Vite application through the
  same private unversioned routes, handlers, per-transaction authorization, confirmation rules, and build-time
  Tailwind/daisyUI styles. Captive portal behavior changes reachability and discovery only; it is not a reduced
  setup wizard or a duplicate configuration implementation. Firmware handlers and the bundled client are
  one release unit; no external API compatibility boundary is created;
- `firmware/presentation/design_tokens/tokens.json` owns the shared screen palette. Build-time generation
  supplies Web CSS and theme values and portable display RGB888 constants. Current Web radii and
  alpha overlays remain output-specific; the RGB light driver does not consume screen palette values.
  This is data translation, not another widget, domain-state or runtime-theme layer;
- `firmware/presentation/icons/catalog.json` owns semantic artwork names and pinned selected SVGs.
  The Web consumes a generated local sprite; the display and simulator consume generated const A8 masks.
  The build-only renderer and upstream source names remain outside domain/model contracts (`UI-039`);
- the Web Status summary consumes `EnvironmentSummarySelector` choices through the existing station
  route, including independent formaldehyde and paired temperature/humidity for Microclimate.
  `AttentionSnapshot` retains the already-computed PM and
  comfort component results before domain combination; the Web streams these per-reading results
  without accessing the evaluator or rebuilding thresholds. Browser-owned sequential 36-bucket reads
  feed stock uPlot sparklines while the selected 24-hour detail chart remains lazy (`WEB-012`);
- `environment_summary` owns the constexpr `metric_presentation.h` catalogue keyed by `CapabilityId`.
  Its broad group and `show_in_summary` flag are shared by Web and primary-display selection (`UI-040`).
  Eligibility precedes alternative/expected-state selection. One bounded catalogue-order collection
  feeds both renderers. Display group spans refer to flat
  owned arrays whose capacities derive from eligibility; queue copies contain no borrowed pointers.
  The local display uses fixed screens (`UI-023`, `UI-040`, `DEC-202`). Devices pages and nested Readings
  keep overflow readings reachable.
  The same derived group offsets partition GUI handles without reserving the largest group in every
  card. Display trends read each recent history bucket once for all selected series; temporary mapping
  pointers stay inside that projection call and never cross the queue. Web-only artwork may declare
  an empty display-size list, retaining its SVG/alias without generating an unused LVGL mask.
  Web serializes the metadata alongside canonical readings without altering the complete model,
  acquisition, assessment, diagnostics, history or MQTT. Missing/duplicate/reordered entries fail
  compilation; unknown IDs are ineligible auxiliary capabilities;
- a network service owns Wi-Fi station/access-point state, DHCP/static IPv4 application, reconnect policy,
  and IP diagnostics independently from acquisition and model publication;
- the wall-clock service tracks SNTP and manual updates and exposes shared time diagnostics.
  The network adapter uses the explicit SNTP list or the firmware default independently of DHCP;
- one common system-location value owns the optional WGS84 coordinate pair used by Weather and future
  local solar/schedule consumers. System time zone remains a separate explicit setting;
- an external-weather service owns runtime Forecast request pacing, transport, parsing, cache/freshness,
  and one bounded `WeatherSnapshot`. A browser-only configuration lookup may query the accepted Geocoding
  origin to prepare editable location settings, but does not enter this runtime path. Weather is neither
  accepted sensor inventory, a canonical local sensor source, nor an evaluator input in the current iteration;
- MQTT is one bounded output adapter over complete station generations and cannot own configuration,
  evaluation, inventory, or maintenance. Its current profile publishes one versioned complete-state JSON
  object to `enenra/<device-id>/state` at QoS 0 retained and separate QoS-1 retained `online`/`offline`
  availability with broker-managed Last Will. The publisher waits for both station IP and a valid
  shared UTC clock before starting the broker session. Local acquisition and presentation continue
  while it waits. It publishes the latest snapshot on connect and at a bounded
  cadence, coalesces superseded generations, and owns neither offline history nor per-metric topics. A retained
  snapshot is current context rather than proof of liveness; consumers combine it with availability and its
  generation/time/freshness projection. Commands and Home Assistant Discovery are outside this profile;
- the target composition implements that boundary as a project-owned allocation-free `MqttTelemetry`
  state machine plus a private `EspMqttPlatform` adapter over pinned official ESP-MQTT 1.2.0. The former
  owns validation, full-MAC identity, JSON projection, pacing, transition coalescing, reconnect policy, and
  bounded diagnostics; the latter owns the component client/task/outbox, MQTT 3.1.1 session, retained
  publish operations, Last Will, and conversion of target events/errors. Two statically owned 12 KiB
  buffers (station encoding scratch and one immutable worker handoff) live in external BSS; current control state, credentials,
  target event queue, and HTTP secret scratch remain internal. Disconnect destroys the component client and
  its outbox. The CPU0 owner worker sends retained QoS-0 state directly through ESP-MQTT and reports
  completion after the SDK send returns. It sends `online` before state on a new session. The SDK outbox
  holds QoS-1 availability, while the application holds at most one state payload in flight;
- a mandatory trend-history service consumes complete station generations after publication and owns
  one fixed 24-hour/five-minute ring for ten canonical metrics. Its compact column storage uses 160 bytes
  per bucket (46,080 bytes for the ring), keeps duplicate-observation and source-transition metadata in
  the same statically owned service, and remains below the 48 KiB construction guard (`DEC-172`). Web and the
  primary display consume revision-bound bounded ranges; the service does not enter core/evaluator state or
  persist measurements;
- a mandatory significant-event service owns one 32-record volatile ring. Station orchestration appends
  typed lifecycle/recovery, inventory, canonical source-selection, and accepted maintenance transitions at their
  existing ownership boundaries. Full capacity overwrites the oldest record and increments a
  saturating observable counter. The target Web adapter serializes append and short snapshot/item copies
  with one static mutex, releases it before socket I/O, and aborts a response whose captured revision is
  changed by a concurrent event;
- one depth-one maintenance mailbox carries a concrete instance, typed advertised operation, and correlation
  metadata from the guarded Web handler to the station task. The station task serializes admission against rescan,
  routes through the common driver contract, and mirrors driver-owned progress into secret-free diagnostics and
  volatile events. No generic command registry, maintenance task, persistent history, or model-specific HTTP branch
  exists;
- the station task also owns one profile-sized `InventoryDiagnosticsSnapshot`. It publishes only complete
  accepted and observed sets: a controlled rescan changes the copied control state while discovery is in
  progress, then replaces the observation with the complete proposal after discovery. The Web adapter takes a
  short value copy and streams it without re-running reconciliation or gaining inventory-control authority;
- one depth-one inventory-control mailbox carries command, authoritative base generation, proposal ID and correlation
  metadata from guarded Web handlers to the station task. A separate secret-free observer reports admission;
  `SystemControl` still owns the sole proposal and the station task still owns discovery, persistence, and restart.
  Because restart clears that observer, the bundled client reconciles an identified request only against the complete
  authoritative inventory snapshot instead of treating observer disappearance as operation failure;
- station maintenance owns request admission, progress, and the capability snapshot. It uses the running
  drivers for progress and the discovered set for capabilities. The station loop admits requests
  before servicing drivers, then publishes resulting progress;
- public Web reads are bounded secret-redacted projections. Each mutation carries one owner password when
  configured and calls the same owning service used by local controls; Web handlers do not reproduce
  validation or mutate storage directly.
- The diagnostics overview combines existing alloc-free projections from bounded station and runtime
  copies. Both groups carry copy timestamps, and a lock failure can leave one group unavailable.
  The maintenance observer keeps its own ownership. The browser requests larger detail reads on demand.
- The target Web adapter keeps server setup and the route table in `web_status_http.cpp`, read projections
  in `web_status_http_reads.cpp`, guarded submissions in `web_status_http_mutations.cpp`, and the station
  task's updates in `web_status_publication.cpp`. One private state contains the existing fixed storage
  and synchronization. A successful receipt send releases a reserved command; a send failure cancels it.

Captive access uses one small activation state rather than a general provisioning orchestrator. Missing
station configuration or explicit local recovery starts AP; ordinary station loss does not. When a
candidate trial originates there, AP remains available and the transition records that captive access was
the pre-trial state. Failure returns to that state; success begins the fixed 120-second handover before AP
shutdown. An activation otherwise has no lifetime timer and ends only through confirmed stop or successful
handover. AP+STA temporarily share the ESP32-S3 radio/channel and current passphrase.
Two AP associations, six shared HTTP connections, and one serialized mutation bound the reachable work.
The maintained SDK configuration provides twelve lwIP sockets for those six clients, the HTTP
listener and two control sockets, captive DNS, MQTT, and an outbound weather request.
The target HTTP adapter enables ESP-IDF's bounded least-recently-used session eviction: a browser's stale
HTTP/1.1 sockets from a disappeared STA address cannot consume all six slots and prevent a fresh request
after rollback, while the connection limit and single server task remain unchanged.

The station profile is a bounded value contract, not an ESP-IDF structure. Pure validation rejects an
invalid DHCP/static generation before any radio mutation. A syntactically valid candidate from captive or
LAN access then has a 30-second monotonic trial bound; explicit association, authentication, or IP rejection
completes earlier. The transition retains its pre-trial captive state. A LAN-origin trial does not start an
AP. A usable IP makes the fixed candidate available to the configuration owner; only its successful atomic
commit promotes it, and the separate 120-second handover starts only when captive access was already active.
Failure restores the former accepted station and any pre-existing captive path. The target adapter tracks
an outstanding/associated station connection separately from whether the STA interface is configured, so
rollback does not issue a second disconnect after an explicit candidate failure and abort the accepted
profile's new connection attempt. Ordinary reconnect uses
the fixed immediate/1/2/4/8/16/30-second schedule and remains independent of captive activation. SNTP
selects exactly one source tier—an explicit
list when present, otherwise the firmware default. An explicit local-only policy cannot silently become an
outbound public query, and DHCP does not replace that policy.

`NetworkConfigurationTransaction` implements that promotion boundary without becoming another settings or
provisioning owner. It accepts one candidate plus the client's expected configuration generation, delegates
the trial to `NetworkRuntime`, and only after usable IP builds the four network `SettingUpdate` values for
the shared `ConfigurationService`. It rechecks the generation before commit, reports fixed operation/state/
failure data without secrets, and directs the runtime to accept or restore its candidate from the atomic
configuration result. The station task is the sole owner. The implemented Web bridge uses one fixed
depth-one `NetworkConfigurationMailbox`: the HTTP task reserves a complete candidate, expected revision,
and client-generated secret-free correlation value
under a target-owned static mutex, sends the identifying `202` response, and only then releases the request
to the station task. A failed response cancels the reservation without radio mutation, preventing the STA
path from disappearing before the client learns which operation to observe. The station task consumes the
released request and exclusively advances the transaction, and either side may copy only the latest
secret-free observation. Busy work is rejected rather than queued; no FreeRTOS type enters the public
contract and no passphrase enters the observation.
Before POST, the bundled client retains only the fresh correlation value, mutation kind, and local start
time in browser session storage; a successfully received `202` adds the server request identifier. Because
the secret-free latest-operation projection echoes that correlation value, a client whose TCP response was
lost during STA reconfiguration can resume bounded polling and identify exactly its own operation after LAN
recovery. The receipt is neither authorization nor a server-side session and is cleared on success, failure,
rejection, mismatch, or bounded registration timeout.

### Memory placement

Placement follows access and ownership semantics rather than a single size threshold:

| Storage owner/data | Maintained placement | Reason |
|---|---|---|
| Sensor and bus state, aggregation/evaluation, current `StationModel`, configuration/inventory/storage transactions | Internal RAM | Correctness-critical, current, or involved in flash operations |
| RTOS control blocks and recurring stacks, ISR state, DMA descriptors and bounded transfer/bounce buffers | Internal RAM | Latency, cache-disable, and peripheral-access requirements |
| Short-lived credential and verifier scratch | Internal RAM with bounded lifetime and explicit clearing | Sensitive and small; never retained as a bulk cache |
| Significant-event ring | Internal RAM | Only 32 records at most 64 bytes each plus small metadata; diagnostic availability is worth more than the negligible PSRAM saving |
| Trend bucket backing store | External BSS in static PSRAM on the maintained target | Large, bounded, volatile, low-cadence state with no ISR/DMA ownership; normal BSS startup clearing applies |
| Weather Forecast/hourly cache and bounded transport response storage | Static bounded PSRAM on the maintained target | Bulk volatile provider data; request/control and the small latest snapshot remain internal |
| MQTT complete-state JSON payload buffer | External BSS in static PSRAM on the maintained target | One bounded 12 KiB replaceable transport projection; publisher control, credentials, event queue, and latest model remain internal |
| MQTT immutable worker handoff | External BSS in static PSRAM on the maintained target | One additional 12 KiB lease until the owner worker's direct QoS 0 send completes. Only availability uses the SDK's QoS 1 outbox |
| LCD partial draw buffers, LVGL pool, projection scratch and diagnostics mailbox | Profile-bounded PSRAM | Keep bulk data external. The active Status view, its mailbox, RTOS controls, SPI descriptors and transfer staging stay internal |
| Generated Web assets, IANA catalogue, fonts, icons, and other immutable resources | Const flash | No writable runtime copy is required |
| Configuration, accepted inventory, and explicitly owned durable records | Owned NVS partition/domain | Transactional persistence; never periodic history/log storage |
| Cold Web/API snapshot duplicates | External BSS in static PSRAM on the maintained target | The linker map records `WebSnapshotStorage`. It includes redacted public configuration and holds non-secret presentation data under a 27 KiB compile-time cap |
| Station inventory and driver-input diagnostic projections | External BSS in static PSRAM on the maintained target | The station builds and publishes the read-only projections. Inventory reconciliation, input dispatch, and their control state use internal RAM. |
| HTTP read send buffer | One fixed 1 KiB PSRAM buffer owned by the synchronous HTTP task | Groups encoded fragments for Status, overview, history, configuration and time zones |

PSRAM is not a transparent overflow heap for project objects. A profile declares each project-owned external fixed
store. The maintained profile also enables pinned ESP-IDF's external-BSS policy, so dependency objects that ESP-IDF
itself explicitly annotates as external-RAM-safe may share that region; this is accepted rather than copied back into
scarce internal RAM. Missing required external memory fails initialization rather than silently falling back. Public
core/history/weather/presentation contracts do not expose ESP-IDF allocation or address-space types. A future smaller
or no-PSRAM profile must select its placement explicitly and re-prove the same heap/stack/concurrency budgets; the
current N16R8 development target is not thereby a minimum product configuration.

The Web target keeps its shared plaintext mutation body in internal BSS and scrubs it around every use.
The adapter's 28 KiB internal static cap covers it and the control state together. The linker map
records the profile-specific size. The configuration reader captures public values and configured markers.
Network candidate assembly uses the authoritative settings under the configuration lock.

### Volatile trend-history flow

The Web adapter adds the selected metric's enabled current-profile boundaries to its history
response. It captures the projection under the configuration lock and releases the lock before
sending. The browser uses those boundaries to color means; the trend ring stores measurements and
data quality, and the station evaluator owns Room condition.

The implemented trend flow is deliberately shorter than the presentation flow. A successful
`StationModel::finish()` publishes one complete generation. The station extracts and validates the trend
readings before taking the Web reader's lock. A busy reader defers up to two compact publications without
blocking the station. The next writable pass ingests them in order before the current publication. Further
contention reports overflow. Publication monotonic time advances the ring and creates bounded empty
buckets, while each usable canonical metric is placed by its own acquisition timestamp. Only `valid` and
`degraded` observations contribute numerically. A profile-sized table remembers the last acquisition
per source and capability, including across canonical fallback. The service aggregates min/mean/max/count,
retains the worst accepted quality/reason, and marks a
canonical source transition even when it occurs exactly at a bucket boundary. Missing, stale, invalid, or
unavailable input therefore leaves a gap instead of copying an old value or inventing zero.

The ring stores consecutive monotonic bucket numbers rather than 288 repeated timestamps. Its 46,080-byte bucket
backing array is the first accepted static PSRAM placement and is zeroed by normal external-BSS initialization; small
synchronization/control metadata and caller-owned transfer copies remain internal. Host tests use ordinary static
backing storage through the same contract. A jump advances
at most one fixed ring, overwriting the oldest entries; a backward discontinuity, including theoretical
64-bit wrap, discards the volatile epoch and starts safely from the new monotonic value. Wall time is not
an ingest parameter, so clock corrections cannot rebucket existing data. `snapshot()` returns a
revision/range descriptor plus an immutable copy of the active bucket, and `read_bucket()` copies one
completed bucket into caller-owned storage. The Web adapter decodes only the requested metric in
up to eight buckets under the mutex. It collects other metrics' occupancy when a suffix needs it.
It releases the mutex before encoding/network I/O and retains no per-client history. A
bounded suffix request advances only the captured range descriptor and streams the newest requested
bucket count through the same reader. A late sample that changes a completed bucket invalidates earlier
captures. An invalidated, overwritten or reset capture closes the stream. The browser can request a new snapshot.

The implemented `NetworkRuntime` keeps station-link and captive-activation state as independent bounded
dimensions and depends on project-owned `INetworkPlatform` and `INetworkEntropy` seams. It owns no task,
timer, storage, Web handler, or ESP-IDF type. The private ESP-IDF adapter applies station/AP/AP+STA modes,
RAM-only Wi-Fi credentials, DHCP/static IPv4, and classified link/IP events through an eight-entry static
  ring; one service step consumes at most eight events and reports saturating overflow. The adapter is part
  of the mandatory product composition. During captive access it also advertises the AP as DNS and services a
bounded wildcard IPv4 responder from the same scheduler using one non-blocking socket and one fixed
528-byte packet buffer. The ordinary development profile composes the adapter before sensor discovery
and starts the HTTP adapter after successful network initialization. A narrow network-owned
local bootstrap snapshot feeds the panel during captive operation. The same
default profile ingests complete station generations into volatile trend history and serves them over the
private Web API while explicitly reporting plaintext project storage. HMAC provisioning remains an
independent maintained-release concern. Detailed network integration flow, system-NVS ownership,
resource evidence, and exclusions are documented in `NETWORK_RUNTIME.md`.

Ordinary and expert Web modes are progressive disclosure over one owner authority and one registry, not
login roles. A setting's disclosure level does not change its validation, persistence, or authorization.
Secret descriptors are write-only through every presentation contract: clients may observe only whether a
secret is configured, never its stored plaintext or a recoverable representation.

The Web client keeps bounded drafts and submits the largest coherent dirty setting set with the expected
configuration revision. One owner-password prompt, when authority is configured, authorizes each complete
request; the registry accepts and commits the validated generation or none of it. Network editing is split
at its secret boundary. The credential transaction carries a complete replacement SSID/passphrase/hidden
tuple and preserves the accepted IP/time profile. The profile transaction carries DHCP/static IPv4,
gateway/DNS, and explicit/default SNTP policy; firmware merges it with the authoritative credentials without
returning or accepting the station passphrase from the browser. Each operation publishes one secret-free
trial/commit result. Network-disrupting changes, owner-password replacement, firmware update,
maintenance/destructive actions, and locally confirmed controls remain separate transactions because their
execution or confirmation semantics differ. No login, account name,
cookie, bearer token, or server session exists. Before an owner password is set, mutation authority is
intentionally open on the reachable local interface and every page keeps a prominent warning visible.
State-changing routes still require bounded JSON, a project header, same-origin/host checks, and no
permissive CORS so a foreign browser origin cannot silently exercise that open authority.

The owner password is carried only in the bounded JSON body of the transaction that needs it. The
authorization service interprets 8–64 valid UTF-8 bytes exactly, without trimming or normalization, and
stores only the `SEC-005` versioned PBKDF2-HMAC-SHA-256 record. The maintained release stores that record
in HMAC-encrypted project NVS; an explicitly plaintext development build may store the same record without
an at-rest protection claim. Its fixed work factor is 3,200 iterations, measured at approximately 402 ms
on the 160 MHz reference ESP32-S3. The implemented record is one 64-byte little-endian blob: four-byte
`ENAU` magic, 16-bit format version, 16-bit algorithm ID, 32-bit work factor, 16-byte salt, 32-byte
verifier, and IEEE CRC32. The CRC detects damaged/incomplete representation; it is not a substitute for
the release-profile NVS encryption boundary. `owner_auth` owns the host-tested codec, lifecycle, and
volatile throttle; target adapters own the `enenra_auth`/`owner` NVS blob and pinned PSA/Mbed TLS calls.
One verification may run at a time in the HTTP execution context, outside the station task; no separate
recurring task is introduced. Busy/locked requests return `429 Retry-After` without KDF work. The global
failure sequence and timer are fixed and volatile, so an attacker cannot create per-IP memory growth or
flash wear. Password and derived buffers are fixed, request-scoped, and explicitly zeroized.

Password creation, authenticated replacement, and local recovery are different operations. An absent
verifier permits creation with only the new password; a present verifier requires the current password for
replacement. No ordinary remote route clears a verifier or deliberately restores open mutation authority.
A malformed record fails closed. Local diagnostics may clear only the
verifier after a continuous three-second local confirmation followed by a second explicit confirmation;
network, configuration, profile, and inventory state remain intact and the open-authority warning returns.
The panel entry is System → Services → Device password. The GUI hands off one confirmed
request. The station uses ESP-IDF's existing HTTP work queue to serialize the erase with
password transactions and advance the system-health entity tag on success. Without a running
HTTP server, the station owns the verifier directly. Factory reset also clears it. A
build without accepted local input relies on owner-controlled project-data erase/reflash. The captive
eight-digit WPA2 passphrase is unrelated volatile AP-association PoP and does not become Web mutation
authority after association.

The implemented Web slice has three boundaries. `web_status` contains host-tested, allocation-free
station/history/weather/configuration/system-health/platform/network-diagnostics encoders plus strict owner-password,
ordinary-configuration, network, and inventory-control request schemas, anti-forgery policy, service calls, and HTTP-result
mapping. One private
complementary `JsonReader`/`JsonWriter` pair owns bounded JSON lexical decoding/encoding and exact escape
handling; endpoint code retains explicit schema ownership rather than building a DOM or reflection layer.
Generic setting types are
projected from registry descriptors, while the network owner decodes its structured IP/SNTP value; opaque
persisted bytes are never a Web contract. The target-only `web` component owns ESP-IDF HTTP configuration,
the [registered routes](WEB_API.md), one 404-to-root captive fallback, fixed static mutexes/mailboxes, bounded latest/request
copies, and one shared request scratch buffer sized to the largest enabled mutation schema within a 32 KiB
compile-time adapter bound. It validates
bounded headers before body parsing, calls `owner_auth` synchronously outside the station task, and
zeroizes each complete secret-bearing scratch body through that service on every exit. Two routes create or
replace the verifier; one ordinary-configuration route submits eligible settings; two network routes submit
credential and IP/time-profile changes through one shared operation observer; three inventory routes submit
rescan/accept/reject through their own admission observer; no route performs remote recovery.
System-health reads project current secret-free authority directly from `owner_auth` and add a local
authorization revision so entity validation changes immediately after a successful transaction; no
verifier bytes enter the health model. The bundled Preact client under `firmware/web` consumes the private API.
The build embeds deterministic gzip assets in flash. Every page renders the open-authority prompt, while Settings owns
create/replace owner-password controls, one descriptor-driven device-preferences transaction, and separate
credential and IP/time forms in one vertical reading order. The current provisional layout groups shared
location search/manual editing and the explicit optional time-zone suggestion into Device preferences;
Weather edits only its enablement/cadence and shows the shared location it will consume. This placement is
not a final information-architecture contract. The client clears submitted secrets after each transaction.
Diagnostics owns inventory-control actions only when the complete snapshot exposes the corresponding idle
or proposal-decision state.

Status uses non-overlapping `fetch` polling at no more than 1 Hz with boot-scoped generation
validation. Leaving Status or hiding the browser tab suspends new station reads. An accepted read
can finish. Failures use capped exponential backoff. After a complete model exists, Status loads the
fixed history catalogue and bounded short trends. Opening a 24-hour accordion row requests one series.
The active series refreshes at five-minute intervals, cancels superseded or closed requests,
and resumes on visibility. The same route provides a bounded newest-suffix projection.
Visible pages revalidate system health at 1 Hz during startup and while a local password
recovery could reopen access. With open authority the interval returns to 30 seconds.
This poll keeps its own entity validation and backoff. The Diagnostics overview polls at a ten-second cadence
while visible, includes live sensor device rows, and retains the last read on transport failure.
Its larger detail reads start on disclosure
or local reload. Assessment diagnostics streams the six evaluator domains from the existing stable Web
station copy (`DIAG-021`).
Visible resource reads share `visiblePoll.ts` for scheduling, visibility, and cancellation. The
resources own their cadences and retained values. Command results use `observeOperation.ts` for
receipt correlation and bounded monotonic observation. A browser timeout leaves the station in charge
of an admitted command.
Network diagnostics
serializes a complete allocation-free copy from the existing runtime; the HTTP task does not poll the radio,
own reconnect policy, or expose passphrases, verifier material, BSSID, or native driver structures.
The history endpoint holds a 256-byte JSON chunk, one range descriptor and an eight-aggregate batch.
History, station, overview, configuration and time zones share the HTTP task's 1 KiB send buffer.
The configuration read iterates the immutable enabled registry from its validated public copy.
Secret descriptors produce only configured/unconfigured state. The system-health endpoint projects one fixed startup/persistent-subsystem snapshot;
the platform endpoint captures resources in the requesting HTTP task and joins the latest completed
station-loop window. Neither reinterprets `StationModel`, metric quality, or sensor lifecycle. Snapshot
locks cover fixed copies and are released before socket I/O. Command reservations retain their mailbox
lock through bounded receipt delivery. Preact tiles, the one uPlot chart,
the separate system-fault/open-authority banners, the ordinary/expert configuration projection and
eligible preferences editor, the owner-password controls, and the dedicated Diagnostics view render in
the browser; firmware retains
compressed assets and fixed adapter/service state. Exact payload schemas and resource evidence are in
`WEB_API.md`.

Stable API identifiers remain machine-facing. One frontend presentation catalogue supplies intentional metric,
unit, weather-state, freshness, and metric-quality-reason labels plus an acronym-aware fallback for extensible
diagnostic tokens. It also exhaustively maps System, Network, MQTT, and Weather service states onto the shared
human-facing tones `neutral`, `healthy`, `progress`, `warning`, and `failure`; equivalent disabled services therefore
cannot acquire different urgency merely because their cards have different owners. A metric card prefers its
specific caveat over the generic quality label, while raw metric quality continues to drive metric CSS/state
semantics. The catalogue does not alter wire values, conversions, evaluator meaning, or the explicit text that keeps
state distinguishable without color.

The connected release deliberately uses a narrow owner-controlled security boundary. In the implemented
protected build path, secret-setting NVS is initialized through the ESP32-S3 HMAC security provider with
one device-unique read-protected eFuse key;
no project key material or recoverable NVS encryption key is stored in external flash. This prevents a
passive raw-flash dump from yielding plaintext secrets but is not an execution boundary: replacement
firmware on the same owner-controlled MCU may use the hardware-backed NVS APIs or erase the data. General
Flash Encryption, hardware Secure Boot, and permanent debug/download restrictions are absent. Captive
discovery uses the public `Enenra-XXXXXX` MAC suffix only for identity, while a fresh eight-digit decimal
WPA2 passphrase held in RAM for one AP activation provides physical PoP and radio-link protection. LAN and
captive Web remain HTTP-only; a configured owner password protects ordinary mutation authority, not
hostile-LAN traffic confidentiality, server identity, credential capture, or replay. Future signed OTA
verification remains separable from hardware Secure Boot.

The protected path is compile-verified but has not provisioned or consumed a key on reference hardware.
Maintained-release credential acceptance and its at-rest protection claim remain blocked by the explicit
target procedure/evidence in `Q-SEC-003`. The default development image remains intentionally plaintext,
identifies itself as such, and may exercise persisted development credentials under `DEC-127`.

The implemented registry owns variable-length setting values in one fixed byte arena. Every setting owner
contributes both its descriptor count and worst-case value bytes through Kconfig; CMake sums the product
profile into compile-time capacities. An entry stores only its stable ID, type, offset, and length. RGB and
networking are mandatory product services. Disabling a driver removes its optional source graph. The
[current configuration schema](../firmware/core/enenra_core/include/enenra/core/configuration.h)
persists one complete generation with explicit record/value lengths and CRC. Incompatible records remain
untouched. The owner may explicitly reinitialize project configuration.

Each setting owner validates its complete input, including cross-field rules. Weather uses the shared
location and validates the selected provider and its credential. Network settings form one coherent
station profile. The [Web API contract](WEB_API.md#implemented-configuration-representation) owns the
exact exposed fields and redaction rules. Internal station code can decode secrets into fixed owned storage.

Startup loads and validates one complete generation before enabled output initialization, or applies the
validated product defaults. An absent record persists defaults as generation one; corrupt, incompatible,
or unreadable configuration remains a reported storage fault and is not silently overwritten. That
condition is retained in the independent `SystemHealthSnapshot` even though a usable safe-default
configuration is active, and is exposed to Web without adding storage state to `StationModel`. A live
update requires known storage state. The applier prepares a complete snapshot and applies the reversible
time zone before persistence. Its completion hook activates the selected brightness, evaluator and MQTT
configuration once, or discards staging on rollback. The transaction distinguishes
confirmed rollback, unresolved persistence and failed rollback. The ordinary development profile uses plaintext
project storage. The clean unconfigured/DHCP default enters captive access.

The guarded [configuration transaction](WEB_API.md#implemented-configuration-transaction) accepts eligible
live scalars, the owner-decoded evaluator profile and write-only MQTT password. The HTTP task releases the
complete typed request after sending its receipt. The station task applies the request and owns its observable
result.

The display subscriber derives its expected-domain layout when the accepted inventory is first enrolled
or atomically replaced. Ordinary reboot, driver initialization, recovery, and same-identity re-probe keep
that set stable. Compile-time driver flags bound what the firmware can support; they are not themselves
the visible product composition. A newly discovered but unaccepted identity therefore cannot reflow the
layout, while a missing accepted device remains represented through its model health slot.

The local display offers Wi-Fi and password recovery, a non-destructive storage retry and physical
factory-reset guidance. Web owns configuration editing, inventory decisions and maintenance transactions, including over
captive access. Web owns shared brightness preferences under `UI-024`, `UI-041` and `CFG-014`.
The RGB subscriber uses the startup sequence in
`UI-025` and does not indicate ordinary publication activity.

Measurements, the bounded 24-hour trend ring, driver-input diagnostics snapshot, text logs, and the bounded
diagnostic event ring remain volatile. The project does not periodically checkpoint them to non-volatile
memory; loss of the complete volatile set on reset or power failure is accepted. Persistent ownership is
limited to explicit configuration, accepted-inventory, reset, and concretely enabled component-state
transactions. A sensor component may own a reviewed fixed installation/integration parameter through that
configuration path; measurements, evaluator or presentation filter state, learned baselines, algorithm state, and maintenance
progress never become periodic persistence. The preferred device-setting flow stores the authoritative value in
project NVS and reapplies it at initialization rather than consuming sensor-NVM endurance.

The event ring is not a second text log or measurement history. Each record stores one enum event kind,
monotonic time and sequence, typed operation error, bounded device/source identities, optional capability,
and the small state or inventory summary required by that kind. Category, severity, and display text are
derived projections. The aggregator identifies the preferred configured source independently of current
eligibility, so `source.fallback`, `source.restored`, and `source.unavailable` remain distinct from the
underlying device lifecycle fault that caused them.

The generated live profile supplies provider-registry, board-endpoint, runtime-driver, source,
driver-input, external-producer, and enabled-setting extents. Component-owned Kconfig metadata is summed at
configuration time and checked against local descriptor tables, so enabling another conforming driver or
setting owner expands the required fixed storage without editing a common numeric maximum. A separate
unconditional supported-instance
contribution bounds accepted-inventory and station-device storage even when a formerly accepted driver is
disabled in the current build; this is what permits a stable unsupported-device placeholder. Initial
enrollment and controlled rescan expose all compiled providers. A normal startup with valid
accepted inventory registers only inventory-relevant compiled provider families.

The following accepted or deferred paths remain outside the currently implemented flow:

- restart-required generations if an enabled setting requires one;
- the final common populated-bus discovery/recovery service;
- full physical-panel acceptance of the implemented local user journeys;
- deferred Home Assistant, network OTA, whole-station backup power, cloud relay, and long-term/persistent
  measurement history.
