# SRS revision notes through 0.150

Dated changes removed from the live specification on 2026-12-08.
Use the [current SRS](../SRS.md) for all product requirements.

## Discovery enrollment

Revision note (2026-08-20): `ARCH-019`, `DISC-009`, and `DISC-010` were refined and `DISC-015`
through `DISC-019` were added to distinguish automatic first enrollment from later explicit hardware
replacement, corrupt storage, and inventory-filtered provider activation (`DEC-089`).

## Driver profiles and shared contracts

Revision note (2026-08-19): `DRV-005`, `DRV-011`, `DRV-015`, `DRV-020`, and `DRV-022` were revised and
`DRV-026` through `DRV-034` were added after manufacturer-supported cross-sensor compensation and the
declarative driver-input graph were accepted in `DEC-062`. Version 0.20 adds the concrete SCD41 pressure
input, the Bosch BME280/BMP280 profile, and the bounded shared-lifecycle boundary accepted in `DEC-063`
and `DEC-064`.

Version 0.22 adds the accepted SGP30 operating/input profile and the versioned Sensirion
absolute-humidity derivation from `DEC-070`. It reuses the existing `warming_up` quality reason and
common lifecycle/input/evaluator contracts rather than introducing sensor-specific state semantics.

Version 0.23 clarifies the existing `DEC-012` unit contract: measured and derived metrics resolve the
canonical unit from the same versioned capability catalog. Runtime metric storage does not duplicate the
unit, while any diagnostic or presentation consumer that renders a numeric value also renders or
otherwise supplies the resolved unit.

Version 0.24 adds the SPS30 operating profile, the driver-owned bounded metric-view lifetime needed for
its ten-value frame, and the explicit initial 115200-baud headless development default accepted in `DEC-071` and
`DEC-072`. It closes only the SPS30 portions of `Q-SENS-005` through `Q-SENS-008`; fan-cleaning control
was unresolved at that version and is later deferred beyond PoC by version 0.36/`DEC-088`.

Version 0.25 raised the fixed console-UART and serial-monitor diagnostic profile from 115200 to 576000
baud under revised `DEC-072`. At that revision the ordinary profile still used INFO; version 0.73 later
supersedes that threshold with WARN. The higher transport rate remains available for complete or focused
DEBUG builds and the optional UART0/CH343P path.

Version 0.26 adds the accepted SCD30 identity, endpoint transport, acquisition, quality, recovery, and
optional pressure-input profile under `DEC-073`. It also refines the common manufacturer-serial contract
under `DEC-074` so numeric and text serials are preserved losslessly in bounded self-contained storage.

Version 0.31 adds the common allocation-free sensor-error contract and safe device-status capability from
`DEC-080`. It distinguishes transport, protocol, validation, configuration, and device-reported faults;
automatic production or disruptive self-tests remain outside normal acquisition and recovery.

Version 0.32 completes the bounded transport/validation evidence from `DEC-082`. Runtime lifecycle
failures retain the native I2C-adapter result behind a portable category, ESP-IDF invalid-response and
not-found results map to NACK, and SPS30 frame rejection identifies the exact validation class, value
index, and raw IEEE-754 bits without retaining a second measurement frame.

Version 0.33 accepts an external retained RTC for the final local PoC while preserving monotonic time as
the only runtime-ordering source. It also excludes user-initiated field/forced calibration and offset
tuning that cannot be performed against controlled reference conditions; algorithm-state continuity and
non-calibration maintenance remain separate decisions.

Version 0.34 requires wear-aware, sensor-specific algorithm-state persistence rather than using frequent
flash writes as a substitute for the post-PoC whole-station backup battery. It also requires bounded
maintenance diagnostics on a system-information surface and permits automatic service only for safe
manufacturer-documented procedures that need no controlled reference.

Version 0.35 removes sensor algorithm-state/baseline persistence and its generic support framework from
PoC iteration 1. The current SGP30 uses its normal cold-start behavior; SGP41 is the intended future
replacement but is not promoted into the PoC sensor matrix. If a later release demonstrates a material
need for retained algorithm state, it may checkpoint eligible dirty state once during controlled
low-battery shutdown and shall still obey the manufacturer's maximum restore age. Version 0.87 supersedes
that deferred checkpoint option: automatically changing sensor state is no longer a planned persistence item.

Version 0.36 closes the PoC maintenance surface as read-only. Current drivers expose diagnostics and
maintenance availability but no user-invokable operation. SPS30 retains its manufacturer-default internal
automatic fan cleaning; manual cleaning, self-tests, sensor reset, persistent ASC/configuration writes,
and other service commands are deferred.

## Configuration and storage

Revision note (2026-08-20): `CFG-006` and `STORE-001` were refined and `CFG-009` through `CFG-011`
plus `STORE-008` and `STORE-009` were added to define complete application-data factory reset,
transactional configuration, owned persistent domains, and RTC-independent state (`DEC-089`).

## Acceptance and product revisions through 0.131

Revision note (2026-08-20): `MEAS-005`, `CFG-006`, `STORE-001`, `STORE-003`, `STORE-004`,
`LIFE-004`, `LIFE-005`, `DIAG-006`, `DIAG-010`, `NFR-005` through `NFR-007`, `TEST-004`, and
`TEST-008` were refined; `ARCH-020`, `UI-018`, `UI-019`, `STORE-010`, `NFR-008` through `NFR-014`,
`LIFE-008`, and `TEST-020` through `TEST-025` were added for the accepted PoC reliability and acceptance profile
(`DEC-090`).

Revision note (2026-08-21): `ARCH-021` and `UI-020` were added to define build-selected current-state
subscribers and fix the on-board RGB LED as one local `StationModel` output without selecting its physical
GPIO or exact visual projection (`DEC-091`).

Revision note (2026-08-21): `ARCH-018` was refined and `UI-021` through `UI-026` were added for the
accepted inventory-derived screen set, navigation, state separation, brightness/night boundary, and
partial RGB projection. A dedicated local settings screen, exact readability/artwork, and the RGB
startup indication remain open (`DEC-092`).

Revision note (2026-08-21): `UI-020`, `UI-021`, `UI-024`, and `UI-025` were refined to select steady dim
blue before the first complete model, exclude a dedicated general-purpose PoC settings screen, place
minimal local controls/recovery on system/diagnostics or a quick panel, and keep the configuration
registry presentation-independent (`DEC-093`).

Revision note (2026-08-21): `UI-009` and `UI-026` were refined and `UI-027`/`UI-028` were added for the
accepted hardware-independent readability, warm-up, recovery, stale, fallback, missing-device, and
pending-inventory presentation contract (`DEC-094`).

Revision note (2026-08-21): `UI-029`, `STORE-011`, and `REC-006` were added and `NFR-008` was refined to
select the maintained N16R8 partition profile and a presentation-accessible, non-destructive
diagnostics-only startup path for unrecoverable inventory-storage state (`DEC-095`).

Revision note (2026-08-21): version 0.44 resolves the AI-S3 on-board RGB discrepancy on GPIO48, replaces
the no-current-model steady blue state with a slow bounded dim-blue breathing cue, and keeps ordinary
complete-model publication from becoming an activity animation (`DEC-096`).

Revision note (2026-08-21): version 0.45 refines `UI-019`/`UI-025` and adds `UI-030` after physical
observation showed that a sub-second low-amplitude startup animation was not human-perceptible. The RGB
cue now guarantees one 3.2-second perceptually shaped cycle and uses a 0.6-second eased base-state
transition without turning ordinary same-state publications into animation (`DEC-097`).

Revision note (2026-08-21): version 0.46 refines `UI-025` after the guaranteed cycle became visible but
its 100 ms, low-range channel changes remained visibly stepped and began above zero. The maintained
physical curve now starts and ends at zero and bounds adjacent changes to two channel levels at 40 ms
intervals; startup presents two complete breaths over approximately 6.4 seconds, and the base-state
cross-fade uses 20 ms steps while retaining its 0.6-second duration (`DEC-097`).

Revision note (2026-08-21): version 0.47 refines `UI-025` and adds `UI-031` after further physical
observation. Startup animation is serviced during discovery waits, uses a more gradual 20 ms curve, and
retains two 3.2-second breaths. Environmental bases cross-fade directly over approximately 1.2 seconds at
10 ms intervals; recovery/fault edges cross-fade directly over 150 ms instead of switching as rectangular
pulses. The master-brightness mechanism remains, but the undiffused bench profile returns to 100 percent
because 35-percent post-scaling made 8-bit quantization visibly worse (`DEC-097`).

Revision note (2026-08-21): version 0.48 refines `UI-025` after physical device-removal observation showed
that rapid repeated cyan recovery and double-magenta fault overlays looked like an urgent alarm. Overlay
edges now use 400 ms direct fades, recovery repeats in an approximately eight-second cycle, and persistent
fault repeats its double pulse in an approximately ten-second cycle while retaining immediate first
indication and the environmental base for most of either cycle (`DEC-097`).

Revision note (2026-08-21): version 0.49 refines `UI-025` after the calmer candidate still repeated more
often than useful and a cold start with an accepted missing SGP30 exposed overlapping startup/fault
patterns. Recovery now repeats approximately every 30 seconds, persistent fault every 60 seconds, and
startup plus the first environmental-base transition form one exclusive sequence before any queued
overlay begins from phase zero (`DEC-097`).

Revision note (2026-08-21): version 0.50 refines `ARCH-017`, `UI-025`, and `TEST-008`. Resource work now
starts with a bounded theoretical estimate and escalates to target variants only for material uncertainty,
physical behavior, budgets, or acceptance. RGB animation uses directly indexed physical 8-bit tables at
100 Hz without temporal dithering, and ordinary full validation may reuse alternate-profile evidence only
under an unchanged machine-checked profile contract (`DEC-097`, `DEC-098`).

Revision note (2026-08-21): version 0.51 refines `UI-009` and adds `PROD-011`, `PROD-012`, `UI-032`,
`UI-033`, and `TEST-026` to distinguish the ordinary room viewer from the technical maintainer, define five
primary standalone journeys and progressive disclosure, preserve semantic meaning across human-facing outputs, and require
full-scale acceptance on the selected physical display rather than pixel-mockup evidence alone (`DEC-099`).

Revision note (2026-08-21): version 0.52 adds `HW-016` and `HW-017` to assign the ESP32-S3's two
equivalent general-purpose I2C controllers to separate sensor and local-system roles while preserving
per-endpoint clock selection and deferring unselected local-system wiring (`DEC-101`).

Revision note (2026-08-21): version 0.53 refines `HW-017`, `HW-040`, `HW-041`, `UI-024`, and `STORE-009`
and adds `HW-042`, `HW-043`, and `TEST-027` for the accepted DS3231/system-bus profile, operational
wall-clock validity, UTC synchronization, and pre-integration module acceptance contract (`DEC-102`).

Revision note (2026-08-21): version 0.54 adds `ARCH-022` to require a pinned official-manufacturer
reference audit when one exists and to distinguish a true supported device-family component from a
shared protocol helper or an explicit multi-product component (`DEC-103`). `DRV-012` and the maintained
BME280/BMP280 profile now use the explicit combined-product name; current SCD4x registration remains
SCD41-only.

Revision note (2026-08-21): version 0.55 adds SCD40, SCD42, and SCD43 to the manufacturer-defined SCD4x
component through the same bounded standard-periodic state machine (`SCD4X-001` through `SCD4X-003`,
`DEC-104`). It refines `DRV-010`, `DRV-032`, `DRV-033`, `AGG-009`, and `AGG-011` so exact variant identity,
source profiles, common pressure input, mutually exclusive endpoint alternatives, and the reduced but
still coarse CO2-priority gaps are explicit. SCD30 remains a separate sensor family and driver.

Revision note (2026-08-21): version 0.56 refines `HW-017`/`HW-020` and adds `HW-027`/`UI-034` for the
temporary build-selected SSD1306-compatible 128 by 64 development output on local-system I2C1. The
adapter consumes only complete `StationModel` generations and owns every resolution-specific
transformation without selecting or constraining the final display/input profile (`DEC-105`).

Revision note (2026-08-21): version 0.57 refines `UI-022`/`UI-034` and adds `UI-035`/`UI-036` for the
owner-accepted temporary-OLED diagnostic layout: exact fixed columns, evaluator-ranked metrics,
independent attention/data-quality cues, action-versus-hardware message priority, and two bounded local
text effects (`DEC-106`). This does not select or constrain the final display layout.

Revision note (2026-08-21): version 0.58 refines only the temporary-OLED tokens in `UI-035` after physical
review: `>` identifies environmental attention, while `!` is reserved for accepted-device fault. Metric
quality retains its independent final-column `+`/`.`/`^`/`-` vocabulary (`DEC-106`).

Revision note (2026-08-22): version 0.59 refines `DRV-003`, `DRV-024`, `DRV-036`, `SPS30-003` through
`SPS30-005`, `DATA-002`, `DATA-006`, `DATA-018`, and `DIAG-016` to separate a technically admissible
sensor output domain from a nested manufacturer-guaranteed accuracy/performance interval. SPS30 reports
at or above its selected mass/number boundaries remain usable degraded evidence and never become recovery
failures merely because the datasheet no longer guarantees stated precision (`DEC-107`).

Revision note (2026-08-22): version 0.60 corrects `UI-035`/`UI-036` from 21 to 25 fixed ASCII columns.
The pinned `5x7` font advances five pixels, not the previously assumed six, so the 128-pixel panel has a
25-character viewport with three unused edge pixels. The recovered width expands and right-aligns the
metric numeric field while preserving its label position (`DEC-108`).

Revision note (2026-08-23): version 0.61 promotes the connected standalone profile into the active
product boundary. It adds shared configuration, Wi-Fi/IP/SNTP, one full local Web UI available through
both LAN and captive access, MQTT telemetry, an external-weather provider boundary, and connected
security/diagnostic requirements while preserving complete offline sensor and local-presentation
operation (`DEC-109` through `DEC-111`). Captive access is explicitly not a reduced network-only setup
wizard. The immutable evaluator factory profile may be superseded by one validated persisted expert
generation without making hardware/source preference or safety bounds runtime settings (`DEC-110`).

Revision note (2026-08-23): version 0.62 renames the station-owned human-facing aggregate to Room
condition and the evaluator section to the indoor-environment attention model. Stable `AQI-*` requirement
IDs and technical `aqi` prefixes remain identifiers only and do not assert implementation of a formal AQI.
`REF-001` through `REF-005` separate future external reference projections from the canonical station
model and define GO IAQS plus pollutant-specific WHO AQG comparisons as auxiliary candidates that cannot
be labelled or partially approximated before exact versioned contracts are accepted (`DEC-112`,
`Q-REF-001`).

Revision note (2026-08-23): version 0.63 adopts **Enenra** with the brief **Indoor environment monitoring
station**. Current C++ namespaces/public includes, Kconfig/CMake/profile symbols, mandatory core/test
targets, firmware image name, and project-owned NVS partition label use the `enenra` identity. Stable
`AQI-*` requirement IDs and archived evidence remain unchanged and do not assert a formal AQI
(`DEC-113`).

Revision note (2026-08-23): version 0.64 accepts the first concrete runtime-setting descriptor,
`indicator.brightness_level`, and replaces post-projection RGB percentage scaling with four semantic,
profile-calibrated levels that quantize physical animation output once (`DEC-114`).

Revision note (2026-08-23): version 0.65 accepts the owner-controlled connected security boundary and
captured bootstrap identity. The release protects persisted secrets only against passive external-flash
readout through HMAC-based NVS encryption, leaves arbitrary owner reflashing/debug access intact, serves
the local Web UI over consciously limited HTTP, and uses `Enenra-XXXXXX` plus a volatile random
eight-digit WPA2 passphrase for captive proof of possession (`DEC-115`).

Revision note (2026-08-23): version 0.66 selects the reproducibly built local Preact/TypeScript/Vite
client, plain shared CSS tokens, optional pinned uPlot charts, and one documented private unversioned HTTP
API with bounded `fetch` polling. Owner authorization is per atomic state-changing transaction without a
login/session, while an unset owner password intentionally leaves mutations open behind a persistent
warning and anti-forgery checks. A fixed-capacity RAM-only service now retains 288 five-minute buckets of
seven canonical metrics for 24-hour trends without changing core/evaluator ownership or writing
environmental data to NVS (`DEC-116`, `DEC-117`).

Revision note (2026-08-23): version 0.67 fixes the owner-password verifier, target-measured work factor,
bounded volatile global throttling, exact password lifecycle, and local password-only recovery. Captive
WPA2 proof of possession remains a separate volatile association credential, and hostile-LAN HTTP limits
remain unchanged (`DEC-118`).

Revision note (2026-08-23): version 0.68 closes captive-AP lifetime and coexistence with one deliberately
small state model: AP starts only for missing configuration or explicit local recovery, never expires
while it is the required access path, remains available through a failed station trial, and turns off
after confirmed stop or a short successful handover (`DEC-119`).

Revision note (2026-08-23): version 0.69 fixes the bounded DHCP/static IPv4 profile, stable local hostname,
SNTP tier selection, ordinary reconnect schedule, and candidate-validation timing. Invalid settings fail
before radio work; the 120-second interval is only a successful handover grace period (`DEC-120`).

Revision note (2026-08-23): version 0.70 fixes one stored WPA2/WPA3-Personal station profile, bounded UTF-8
credential semantics, hidden-SSID configuration, unsupported security modes, and secret-redacted reads
(`DEC-121`).

Revision note (2026-08-24): version 0.71 adds `UI-037`, requiring the local system/diagnostics screen to
show the bounded secret-free network state and applicable non-secret identity/address/failure context while
keeping captive credentials confined to the dedicated bootstrap/recovery presentation (`DEC-122`).

Revision note (2026-08-24): version 0.72 removes DHCP option 42 from station time-source policy. Explicit
SNTP configuration remains authoritative when present; otherwise the ordinary firmware default is
`pool.ntp.org`. DHCP continues to own address and DNS acquisition only (`DEC-125`).

Revision note (2026-08-25): version 0.73 adds `DIAG-018`. The ordinary firmware now retains only WARN and
ERROR records; a separate build-time diagnostic profile raises the selected project-owned tags through
DEBUG without enabling unrelated ESP-IDF output. Periodic successful pipeline snapshots move to DEBUG
(`DEC-134`).

Revision note (2026-08-26): version 0.74 separates Wi-Fi credential replacement from station IP/time
profile mutation. Profile changes preserve the write-only station passphrase inside the device and never
require the browser to resubmit it. Ordinary Web access supports owner-password creation/replacement but
no remote removal; clearing the verifier remains locally confirmed recovery or project-data reset
(`DEC-135`).

Revision note (2026-08-26): version 0.75 clarifies that the shared station-candidate transaction works
from captive or ordinary LAN access. A LAN-origin trial does not activate an AP or captive handover;
failure restores the accepted station profile and only preserves captive access when it was already active
(`DEC-136`).

Revision note (2026-08-27): version 0.76 adds `TIME-001` through `TIME-003` and refines `WTHR-001`
through `WTHR-004` while adding `WTHR-005` through `WTHR-012`. It fixes UTC/system-time-zone ownership,
the default-disabled presentation-only Open-Meteo profile, browser-only location lookup, requested data,
cadence/retry/freshness, dependency/failure semantics, attribution, and the non-commercial hosted-service
boundary. Exact IANA-to-platform conversion and setting storage remain open under `Q-CFG-002`
(`DEC-137` through `DEC-139`).

Revision note (2026-08-27): version 0.77 resolves the time-zone representation part of `Q-CFG-002` as
one live `system.time_zone` IANA identifier backed by a build-pinned generated catalogue. UTC authority,
provider suggestions, and firmware-only civil-rule updates remain distinct (`DEC-140`).

Revision note (2026-08-27): version 0.78 fixes the remaining `weather.location_label` contract at 96
UTF-8 bytes with an empty disabled default and explicit text/enabling validation, making the bounded weather
implementation task admissible (`DEC-141`).

Revision note (2026-08-27): version 0.79 replaces the trend service's unconditional internal-RAM placement
with the accepted access/ownership policy. Correctness-critical current/control state stays internal; the
maintained target statically places bounded bulk volatile trend storage in PSRAM, with weather/display bulk
stores following the same profile-declared rule and no silent fallback. The small bounded significant-event
ring remains internal RAM (`DEC-142`).

Revision note (2026-08-27): version 0.81 narrows `WTHR-007` from a 24-hour-plus-daily weather projection
to model-current conditions plus six native-hourly records, adds current wind direction/gusts and
visibility, and excludes interpolated 15-minute and provider daily data. Sunrise/sunset remains a separate
future local astronomical derivation rather than weather-provider state (`DEC-144`).

Revision note (2026-08-27): version 0.82 adds provider-current dew point to the compact weather snapshot
and presentation projection without turning weather into a canonical station metric or evaluator input
(`DEC-145`).

Revision note (2026-08-28): version 0.83 fixes the always-powered MQTT publication model as one retained
QoS-0 complete-state snapshot plus a separate retained QoS-1 online/offline availability and Last Will.
It forbids per-metric topics, offline history, commands, and current Home Assistant Discovery while leaving
exact cadence/schema/device identity and broker transport/trust configuration under `Q-MQTT-001`
(`DEC-146`).

Revision note (2026-08-28): version 0.84 moves WGS84 coordinates and their editable display label from
weather-owned settings to one shared system location under `LOC-001`. Weather retains only enabled/cadence
settings and consumes the shared location; IANA time-zone policy remains independently explicit, and any
future sunrise/sunset derivation remains local and provider-independent. The active-development change
advances the configuration schema without retaining the obsolete location-owner layout (`DEC-147`).

Revision note (2026-08-28): version 0.85 makes the active-development persistence policy explicit:
unsupported record versions remain detectable and diagnostic, but development-data migrations, fallback
readers, legacy aliases, and compatibility branches are not retained before a public compatibility baseline.
It also removes migration-only write and unit-test obligations from the current iteration (`DEC-148`).

Revision note (2026-08-28): version 0.86 resolves `Q-MQTT-001` with full-MAC identity, an exact v1
complete-state JSON projection, bounded settings and cadence/material-transition behavior, clean MQTT 3.1.1
session policy, and plaintext-only local-LAN transport for the current iteration (`DEC-149`).

Revision note (2026-08-28): version 0.87 introduced the proposed source-conditioning boundary, narrowed persistent
sensor state, and fixed the physical factory-reset contract (`DEC-150` through `DEC-152`).

Revision note (2026-08-28): version 0.88 supersedes the speculative common source conditioner: every newly completed
validated physical observation is processed once and enters aggregation unchanged, while device-internal filters,
evaluator windows, trend reduction, and fixed browser-owned presentation cadence remain separate. Web current status
uses sequential one-second visible-page polling with entity validation and no user setting (`DEC-153`).

Revision note (2026-08-29): version 0.89 assigns project-data factory reset to the pinned ESP-IDF bootloader using
an internally pulled-up active-low GPIO8 input, a continuous three-second hold, and an `enenra_data`-only erase before
the selected application continues into first enrollment (`DEC-154`).

Revision note (2026-08-29): version 0.90 promotes SPS30 manual fan cleaning as the first explicit user maintenance
operation with concrete-instance routing, owner-authorized Web confirmation, ten-second acquisition exclusion,
fresh-frame completion, bounded failure/recovery, and no persistence or automatic-interval change (`DEC-155`).

Revision note (2026-08-29): version 0.91 resolves the evaluator-profile transaction as one fixed-size expert
setting with immutable factory values, coherent whole-object validation, bounded PM windows and dwell, compatible
typed actions, live transient-state reset, exact restore, and diagnostic generation/default identity (`DEC-156`).

Revision note (2026-08-29): version 0.92 resolves manual wall-clock synchronization as an authorized,
non-persistent browser-time operation with a bounded UTC range, station-owned execution/result, normal later SNTP
supersession, and a future RTC-write warning that does not discard usable current-boot MCU time (`DEC-157`).

Revision note (2026-08-29): version 0.93 applies the already accepted mandatory connected-product composition from
`DEC-130` consistently to active product, architecture, RGB, history, network, Web, and verification requirements.
Only sensor-driver families and the temporary OLED retain functional build-selection; MQTT and Weather retain their
runtime enable/disable settings without becoming build variants.

Revision note (2026-08-29): version 0.94 makes SCD4x, SCD30, and SGP30 runtime compensation idempotent in each
device's encoded command domain, distinguishes a real physical application from an unchanged no-op, retains
reapplication after reinitialization, selects the official in-band changed-only SCD30 update, and gives SGP30 enough
source freshness to cover two tolerated misses plus the next bounded read without hiding recovery. It also retains
bounded boot-lifetime acquisition-error evidence after a later success and separates the concrete vendor-neutral
absolute-humidity evaluator from physical-driver and core orchestration ownership (`DEC-159` through `DEC-161`).

Revision note (2026-08-30): version 0.95 adds compiler-provided build date/time to firmware diagnostics without
granting it wall-clock authority, and requires Web diagnostics to distinguish a never-applied driver input from a
previously applied value skipped as unchanged (`DEC-162`).

Revision note (2026-08-30): version 0.96 retains Preact/Vite/uPlot while selecting build-time Tailwind CSS and a
strictly whitelisted DaisyUI component layer after one shared project-owned token source exists. It bounds project
presentation primitives, keeps domain semantics outside the CSS libraries, rejects dynamic Tailwind-class
construction and a Svelte/custom-widget rewrite, and requires exact asset/browser/dependency evidence (`DEC-164`).

Revision note (2026-08-31): version 0.97 moves per-capability source preference out of concrete driver descriptors into
one ordered product-composition catalogue. Preference is authored by list order and explicit equivalent tiers, then
resolved once to compact private runtime ordinals; no public, persisted, or driver-owned numeric priorities remain
(`DEC-166`).

Revision note (2026-09-01): version 0.98 excludes forced/field calibration and any calibration wizard from the
maintained product rather than leaving them as an implied future service feature. Read-only ASC diagnostics and an
explicitly selected fixed per-family ASC policy remain separate configuration work without a metrological claim
(`DEC-168`, subsequently superseded only for the explicit CO2 operations in `DEC-178`).

Revision note (2026-09-01): version 0.99 adds a non-clearing 60-second SPS30 Device Status read in Measurement-Mode,
keeps diagnostic transport failure outside acquisition/lifecycle policy, suppresses identical contiguous device-fault
events, and exposes the common supported/unsupported status snapshot with each station device (`DEC-169`).

Revision note (2026-09-02): version 0.100 promotes the connected SHT4x-family module through a family-level provider,
fixes its non-blocking high-precision acquisition, conversion/quality, recovery, heater exclusion, opaque-variant
identity boundary, and canonical temperature/humidity preference (`DEC-170`).

Revision note (2026-09-02): version 0.101 accepts the SGP40/SGP41 family, official Gas Index Algorithm,
paired canonical T/RH compensation, blackout and independent accuracy-limited learning intervals, and
VOC-index/tVOC coexistence with independent NOx assessment (`SGP4X-001` through `SGP4X-008`, `DEC-171`).
This acceptance does not claim runtime or target completion. `Q-SGP4X-001` is resolved by the nominal
nine-second conditioning deadline and explicit late/failing-transition handling in `SGP4X-003`.

Revision note (2026-09-03): version 0.102 adds diagnostic-only VEML7700 acquisition on the local-system
bus (`LIGHT-001` through `LIGHT-005`, `DEC-174`). Positive identity, bounded sampling/retry, and shared
light diagnostics remain separate from environmental inventory, metrics, and automatic-brightness policy.
`ARCH-007` explicitly names environmental sensors to avoid imposing their provider contract on system peripherals.

Revision note (2026-09-03): version 0.103 accepts `ARCH-028` and `DEC-175` task placement with a
lower-priority future GUI on CPU1. Task diagnostics report actual observed core/priority and configured
runtime affinity without claiming per-core CPU utilization or final display timing acceptance.

Revision note (2026-09-03): version 0.104 / `DEC-176` replaces recommendation-only suppression with
expert factor participation while preserving canonical data and hardware health. It also anchors exactly
six cached hourly weather records strictly after refresh start rather than including the current hour.

Revision note (2026-09-03): version 0.105 / `DEC-177` removes custom-profile disclosure from Web Status
and omits its no-action recommendation panel, without changing assessment or diagnostic metadata.

Revision note (2026-09-04): version 0.107 / `DEC-179` isolates Weather DNS/socket/TLS/HTTP/parse work in one
static CPU0 worker after pinned ESP-IDF source review proved the caller-driven asynchronous client can still wait
inside the station task. Station-facing provider operations are fixed-mailbox calls and worker resource evidence
is part of platform diagnostics. Version 0.106 implemented the already accepted `DEC-178` CO2 maintenance surface.

Revision note (2026-09-05): version 0.108 / `DEC-181` updates `HW-002` to the exact ESP-IDF v6.0.3
security/bugfix release without changing product behavior, stored schemas, or the accepted threat boundary.

Revision note (2026-09-05): version 0.109 records the owner-approved audit correction batch under `DEC-182`:
bounded MQTT transport ownership/offline acknowledgement, whole Weather and HTTP request lifetimes, canonical
HTTP authority and bounded browser reads. No credential storage, calibration or migration behavior changes.

Revision note (2026-09-07): version 0.110 adds `HW-029`/`TEST-029` and `DEC-183`: a current-limited,
default-off power boundary shall prevent a failed removable card on the selected integrated display module from
browning out the station. Exact component/current sizing remains `Q-HW-015` pending valid-module measurements.

Revision note (2026-09-08): version 0.111 / `DEC-184` records the positively verified Waveshare 29318 as the
maintained local-display target and selects LVGL 9 plus the official target port and an SDL host workbench as the
implementation toolchain. Exact artwork/layout, display settings, and bounded buffer placement remain open.

Revision note (2026-09-09): version 0.112 changes the maintained target to portrait 320 by 480 and adds `UI-038` /
`DEC-185`: the primary summary uses four semantic groups, explicit equivalent-metric fallback, existing volatile
history, and omission of persistent branding and redundant normal-state labels. Exact artwork and later pages remain
open.

Revision note (2026-09-10): version 0.113 / `DEC-186`--`DEC-187` replaces the incrementally stale compiler label with
a dependency-aware UTC image timestamp, default-disables the temporary SSD1306 adapter, and makes ordinary/full
development incremental while retaining fingerprinted inverse/protected and explicit clean validation.

Revision note (2026-09-16): version 0.114 / `DEC-188` adds `BOSCH-007` to capture the first intermittent raw-unavailable
Bosch observation without a connected computer, persistent logging, or a change to sensor recovery.

Revision note (2026-09-16): version 0.115 / `DEC-189` promotes SFA40 as a separately identified formaldehyde
measurement with native readiness and accuracy caveats. Room-condition thresholds and advice for HCHO remain
unaccepted; adding this capability does not change existing VOC semantics.

Revision note (2026-09-17): version 0.116 expands `BOSCH-007` / `DEC-188` with bounded first/latest and recent
raw-unavailable comparison evidence; measurement and recovery policy remain unchanged.

Revision note (2026-09-18): version 0.117 / `DEC-190` clarifies `HIST-008`: the Web chart selector excludes
wholly empty fixed-schema capabilities but retains real historical series after a source becomes unavailable.
The fixed history response and explicit gap semantics remain unchanged.

Revision note (2026-09-18): version 0.118 extends `BOSCH-007` / `DEC-188` with bounded accepted raw frames
before and after the first/latest fault. This closes the threshold-crossing evidence gap without changing
measurement validity or adding continuous logging.

Revision note (2026-09-24): version 0.119 / `DEC-191` resolves that evidence: the Bosch midpoint raw codes are
valid enabled-channel conversion inputs, so the false unavailable classification and its temporary trace are
removed. It also distinguishes the SCD30 admissible/accuracy ranges, bounds the Status history suffix, and
corrects the pinned ESP-TLS weather connection step without changing storage or task ownership.

Revision note (2026-09-24): version 0.120 / `DEC-192` restores the full 24-hour Web trend while replacing
the all-metric transfer with a compact catalogue and one lazily selected metric series. The fixed PSRAM ring,
five-minute buckets, quality/gap semantics, and optional bounded suffix remain unchanged.

Revision note (2026-09-25): version 0.121 / `DEC-193` makes assessment disposition an explicit integration
gate for every new human-relevant canonical environmental capability. It promotes the missing HCHO assessment
profile to an active P1 question/task without inventing thresholds or changing the current observation-only
SFA40 behavior.

Revision note (2026-09-25): version 0.122 / `DEC-194` adds formaldehyde as an independent Room-condition
domain using a fixed 30-minute bounded mean, 40/80/100 ppb product bands, 10 ppb recovery margin, explicit
factor/action/tie order, expert threshold/participation controls, and complete quality/non-reliance semantics.

Revision note (2026-10-23): version 0.123 / `DEC-195` promotes owner-selectable Open-Meteo, WeatherAPI.com
and Yandex Weather adapters. It revises `WTHR-001`, `005`, `007` through `012` and `TEST-007`, adds
`WTHR-014` through `019`, and replaces assumed field completeness and raw provider codes with explicit
availability, normalized conditions/units, period semantics, capability/access profiles and bounded switching.
The operational snapshot serves personal local presentation, not a caching proxy or redistribution service;
provider-use interpretation remains a public-distribution review, not a Yandex implementation blocker.

Revision note (2026-11-10): version 0.124 / `DEC-195` fixes the Yandex Smart Home refresh interval at
one hour and makes it read-only in Web expert settings. The configured refresh preference remains
available to Open-Meteo and WeatherAPI.com under `WTHR-008`.

Revision note (2026-11-10): version 0.125 / `DEC-195` extends the `WTHR-015` condition vocabulary
to distinguish haze, dust, sandstorms, smoke and smog from fog.

Revision note (2026-11-10): version 0.126 / `DEC-195` gives development Web one linked source
label per provider and records additional provider notices and branding as end-user release checks.

Revision note (2026-11-10): version 0.127 adds `DIAG-021` for the six individual Room-condition
domain results, including the `AQI-021` formaldehyde window status.

Revision note (2026-11-11): version 0.128 adds `UI-039` / `DEC-196` for selected MDI/Weather
SVG sources, custom variants and reproducible shared Web/LVGL icon resources.

Revision note (2026-11-11): version 0.129 adds `WEB-012` / `DEC-197` for display-aligned Web
groups, existing per-reading evaluator results and bounded recent pollutant sparklines.

Revision note (2026-11-11): version 0.130 clarifies first-data loading of an initially empty compact
trend under `WEB-012`, preserving the ordinary five-minute refresh interval for populated series.

Revision note (2026-11-16): version 0.131 adds `UI-040` / `DEC-198`: one static presentation catalogue
owns broad metric groups and primary-summary eligibility shared by Web and the physical display.
Acquisition, assessment, diagnostics, history and MQTT remain independent.

## Release revisions 0.132 through 0.150

Revision note (2026-11-16): version 0.132 / `DEC-199` makes Web and primary-display rendering consume
the shared selected collection and catalogue groups, replacing fixed summary slots and four-card
membership. Display capacity derives from metadata; native scrolling retains overflowing readings.

Revision note (2026-11-18): version 0.136 / `DEC-202` revises `UI-023`, `UI-040`, and `TEST-026`.
The primary physical display uses fixed screens with direct changes, with pages or details for overflow.
Optional animation under `UI-030` is limited to elements that render smoothly on the panel.

Revision note (2026-11-25): version 0.137 / `DEC-203` revises `MQTT-001` and `MQTT-005`.
Broker activity waits for valid shared UTC. The first publication carries the newest complete generation.

Revision note (2026-11-25): version 0.138 / `DEC-204` adds `BMP58X-001` through `BMP58X-005`
for the Bosch barometer, shared-address discovery and canonical pressure preference.

Revision note (2026-12-04): version 0.139 / `DEC-205` resolves list and detail paging for Devices
under `UI-023`.

Revision note (2026-12-04): version 0.140 / `DEC-206` specifies the selected per-reading Gases trends
under `UI-040`.

Revision note (2026-12-04): version 0.141 / `DEC-207` consolidates physical measurement details in
Devices → Readings under `UI-021`, `UI-032`, and `UI-040`.

Revision note (2026-12-04): version 0.142 / `DEC-208` revises `HIST-008` to defer the full 24-hour
Web history series until the owner opens the section.

Revision note (2026-12-04): version 0.143 / `DEC-209` specifies per-metric Web disclosure and fixed,
right-aligned trend windows on Web and the primary display.

Revision note (2026-12-04): version 0.144 / `DEC-210` simplifies compact trends, extends Web Microclimate
and replaces the Web history table with point inspection.

Revision note (2026-12-04): version 0.145 / `DEC-211` clarifies Web navigation, history refresh after
tab return, and value scaling for 24-hour charts.

Revision note (2026-12-04): version 0.146 / `DEC-212` adopts compact Web reading headers and
quality styling by history interval.

Revision note (2026-12-04): version 0.147 / `DEC-213` extends segmented trend quality and shared
artwork to the 24-hour Web accordion.

Revision note (2026-12-04): version 0.148 / `DEC-215` restores the shared Microclimate selection
on Web and uses the metric name and disclosure marker for each 24-hour row.

Revision note (2026-12-04): version 0.149 / `DEC-216` moves Web summary artwork to group headings.

Revision note (2026-12-08): version 0.150 / `DEC-217` makes the firmware manifest authoritative for the
maintained SDK release in `HW-002`.
