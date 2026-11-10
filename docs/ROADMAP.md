# Product roadmap

Status: non-normative candidate scope

Last updated: 2026-08-23

These proposals are deferred. To adopt one, select a release and define its requirements
and acceptance criteria in `SRS.md`.

The reserved IDs link these proposals to SRS versions 0.3 through 0.6.

## Promoted connected behavior

Wi-Fi, full LAN/captive Web configuration, MQTT telemetry, Open-Meteo, freshness/failure isolation,
connected diagnostics/security, and shared configuration ownership were promoted into SRS v0.61 by
`DEC-109` through `DEC-111`. Their unresolved implementation choices now live in
`OPEN_QUESTIONS.md`, not in this roadmap.

`DEC-195` promotes selectable Open-Meteo, WeatherAPI.com and Yandex Weather adapters into the current
iteration. Other providers are contract-extension reference cases, not additional committed adapters;
see [the provider contract note](research/WEATHER_PROVIDER_CONTRACT.md) and the implementation queue.

`DEC-146` later fixed the base always-powered MQTT state/availability publication model. Home Assistant
Discovery remains deferred here; it is not implied by the accepted raw MQTT topics or by future compatibility.

One deliberately small local trend view was promoted into SRS v0.66 by `DEC-117`: a build-selected,
RAM-only, 24-hour ring with 288 five-minute buckets for nine canonical metrics. It is not long-term
storage and never writes measurement samples to NVS.

## Deferred external reference projections

The station-owned Room condition remains the current product assessment. A later release may add
separate GO IAQS and/or pollutant-specific WHO AQG projections only after `Q-REF-001` selects exact
published revisions, scopes, time bases, coverage/quality rules, verification evidence, and publication
terms. Natural compatibility is useful, but neither reference is a hardware target or permission to
relabel an approximate/partial result. The research basis is recorded in
[`research/INDOOR_ENVIRONMENT_ASSESSMENT.md`](research/INDOOR_ENVIRONMENT_ASSESSMENT.md).

## Deferred display and input selection

The current reference profile is intentionally headless. Before local UI implementation resumes, promote a bounded hardware-selection milestone into the SRS that:

- selects the actual display and input hardware, supply arrangement, bus, board-profile GPIO map, orientation, and brightness control;
- selects an established GUI/runtime stack and reproducibly pins its dependencies;
- defines measurable bring-up evidence for initialization, rendering, input coordinates/events, update latency, and recovery;
- compares only the buffer strategies applicable to the selected resolution, interface, internal-RAM/PSRAM budgets, and required interaction model;
- preserves presentation-neutral sensor, metric, evaluator, settings, and screen-model contracts.

Open questions for that milestone include resolution and viewing distance, touch versus physical controls, accessibility/contrast, screen-off and night behavior, buffer/resource budgets, and replaceability expectations.

Enclosure lighting may later extend the RGB current-state output from the reference board's single
on-board pixel to a bounded serial pixel chain, underbody lighting, or multiple independently mapped
zones. The semantic `StationModel` projection remains shared; the selected enclosure/hardware profile
must define pixel topology, GPIO/power budget, zone mapping, brightness, and failure behavior before
independent zones become product requirements.

## Deferred sensor evolution and maintenance

These items are intentionally absent from the PoC implementation but retained for explicit later
selection. Their presence here does not authorize an implementation until the item is promoted into the
SRS with sensor-specific prerequisites, outcomes, persistence rules, and acceptance evidence.

The accepted persistence boundary is narrower than the maintenance command set: only explicit slowly changed
fixed installation/integration configuration may be promoted. Measurements, filter windows, learned baselines,
adaptive algorithm state, and maintenance progress are not planned persistent data. Reopening that boundary would
require a new product decision rather than an implementation convenience.

- Replace the PoC SGP30 profile with an SGP41 profile, including VOC/NOx Gas Index processing, cadence,
  temperature/humidity input, lifecycle, evaluator semantics, and source preference.
- Add manual SPS30/SEN5x fan cleaning or automatic-cleaning interval control only if continuous internal
  manufacturer cleaning proves insufficient for the selected operating/power profile.
- Add opt-in manufacturer self-tests only as explicit assembly/service diagnostics with exact duration,
  acquisition interruption, result interpretation, and recovery behavior.
- Add fixed ASC enablement/interval or other sensor configuration only for a concrete product need, with
  validation, defaults, diagnostics, reset behavior, and project-NVS ownership. Reapply the setting at device
  initialization by default; writing sensor NVM additionally requires explicit endurance and verification evidence.
- Add future sensor-persistent reset/configuration operations only behind an explicit destructive-
  operation contract. The application/settings factory-reset boundary and its physical invocation are fixed by
  `DEC-089`/`DEC-154`; fixed sensor-configuration persistence is bounded by `DEC-152`.

The following sensor families were named during requirements and hardware discussions. They are an
evaluation register, not a production BOM, promised support matrix, or accepted source-priority order:

- **SGP41** — intended successor to the PoC SGP30, evaluated with the manufacturer VOC/NOx algorithms
  and canonical temperature/humidity inputs rather than by preserving the SGP30 eCO2/TVOC contract.
- **VEML7700** — connected candidate local-system ambient-light peripheral for display/night behavior. It
  remains outside environmental inventory, canonical metrics, and assessment; implementation requires an
  explicit automatic-brightness policy and populated-I2C1 evidence.
- **SFA30** — SFA40 measurement is promoted by `SFA4X-001`–`SFA4X-005`; a distinct SFA30 protocol still
  requires separate evidence and acceptance. HCHO assessment is no longer roadmap scope: `DEC-194` and
  `AQI-021` own its versioned profile. HCHO is never a generic VOC or whole-room
  safety claim.
- **SCD43** — compact true-CO2 alternative to the maintained SCD30/SCD41 families, subject to the same
  positive identification, lifecycle, compensation, placement, and assembled-accuracy review.
- **SEN5x, especially SEN55, and SVM41** — integrated particulate/VOC/NOx/environment candidates. A
  future profile must decide whether such a module replaces or coexists with dedicated sensors without
  duplicating lifecycle, maintenance, derived-metric, or source-selection logic.

Promotion of any candidate requires an obtainable and reasonably priced module profile suitable for the
intended DIY audience, positive device identification, capability/source descriptors, a deliberately
spaced priority assignment, declared driver inputs, bounded lifecycle and maintenance behavior, bus and
power evidence, evaluator/presentation semantics, and proportional host plus real-hardware acceptance.
Older accessible drivers may remain build-time options even when a newer release profile selects a better
default sensor; replacement does not imply deleting compatibility support.

`DEC-178` promotes only the explicit SCD30/SCD4x expert ASC/FRC and SCD4x full sensor reset in `MAINT-012`.
Other calibration/offset/wizard commands remain excluded until separately accepted. Outdoor placement is not
a known reference, and neither the accepted operations nor their software tests establish metrological traceability.

## Promoted bounded trends and deferred long-term history

Long-term environmental history remains an external-system responsibility by default. MQTT or another
selected external schema may expose current canonical/derived values and provenance to a time-series
consumer without coupling acquisition to that consumer.

The promoted local service is limited to the exact `HIST-001` through `HIST-008` contract. Longer
retention, another resolution/metric set, persistent storage, export archives, adaptive dashboards, or a
general query engine remain separate candidates requiring their own user outcome, resource estimate, and
acceptance. Evaluator-local windows and the diagnostic event ring remain separate bounded owners and
shall not be repurposed as measurement history (`DEC-090`, `DEC-117`).

## Deferred external interfaces

| Reserved ID | Candidate behavior |
|---|---|
| HA-001..HA-002 | Home Assistant remains an optional consumer; discovery needs a complete entity and lifecycle contract. |
| API-001 | Any general public REST/HTTP API beyond the selected Web UI and MQTT contracts requires a separate compatibility and security contract. |

## Power, OTA, security, and external diagnostics

| Reserved ID | Candidate behavior |
|---|---|
| HW-031..HW-032 | Optional whole-station rechargeable Li-ion/LiPo backup hardware and supported power-fault reporting; this is distinct from RTC backup power. |
| PWR-001..PWR-005 | Battery/charging state, dimming/sleep interaction, critical-power behavior, and diagnostics. |
| OTA-001..OTA-006 | Signed, compatible GitHub Releases distribution with health confirmation and rollback; USB recovery remains in the PoC SRS. |
| CFG-007..CFG-008 | Future configuration import/export/backup contract; secrets remain excluded unless an explicitly protected transfer format is accepted. |
| SEC-008..SEC-010 | OTA signing/key rotation and any future remote-access threat model beyond the active local LAN/captive profile. |

## Deferred questions

### Home Assistant and later external compatibility

- **Q-HA-001:** discovery entities, IDs, metadata, availability, and cleanup.
- **Q-COMPAT-001:** compatibility policy for external schemas.

### Battery and OTA

- **Q-PWR-001..Q-PWR-005:** duration of whole-station Li-ion/LiPo backup, battery and charger/protection/power-path hardware, which MCU/sensor loads remain continuously active, low-power behavior, sleep, graceful shutdown, and battery health. The future battery is not an RTC cell and does not replace wear-aware PoC persistence policy.
- **Q-OTA-001..Q-OTA-006:** release source/manifest, signing, channels, compatibility/downgrade, health confirmation/rollback, and storage-schema migration.
- **Q-NFR-007:** the maintained partition sizes are now selected by `DEC-095`. Before OTA is enabled,
  account for signed artifact/rollback overhead inside each 4 MiB slot and decide whether any explicitly
  accepted future data area should consume part of the currently unallocated flash reserve.

### Operations and later architecture

- **Q-SENS-FUT-001:** SGP40/SGP41 measurement and Room-condition support is promoted by `DEC-171` into
  `SGP41-DRIVER-01`; only later evidence-justified maintenance remains deferred.
- **Q-CFG-004:** whether configuration import/export/backup is needed and how compatibility and secrets are handled.
- **Q-UI-005:** whether later releases need runtime localization and how locale formatting remains separate from contract units.
- **Q-OPS-001:** support-bundle content and privacy.
- **Q-LIFE-001:** support lifetime for hardware revisions and deprecated sensors.
- **Q-UI-010:** recommendation localization and ownership.
- **Q-ARCH-001:** whether a concrete later use case justifies a separate event-bus/plugin subsystem beyond static typed interfaces.
- **Q-API-001:** whether any REST/HTTP API is needed beyond the selected web UI and MQTT contracts.

## Deferred developer workflow choices

- Reconsider PlatformIO only through a separate measured decision that consumes the same pinned native
  ESP-IDF project, Kconfig/component graph, dependency versions, host tests, target profiles, flashing,
  monitoring, and CI outcomes. It must not create a second source of configuration or dependency truth.
- Re-evaluate optional analysis, security, and test tools only when they add useful non-duplicate findings
  at low setup, runtime, suppression, ownership, and local-model workflow cost. A tool is not adopted only
  to replace a small transparent project check with a larger opaque dependency.

The task-packet, repository-memory, staged validation, and local/open-model workflow are current
engineering infrastructure rather than deferred product features; they remain maintained as the project
evolves.

## Promotion rule

For any roadmap milestone:

1. select the exact outcome and release boundary;
2. answer only the questions applicable to that outcome;
3. add or revise normative SRS requirements and measurable checks;
4. update decisions, memory, plan, status, and traceability;
5. then create implementation task packets.
