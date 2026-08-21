# Post-PoC roadmap

Status: non-normative candidate scope

Last updated: 2026-08-20

These proposals are outside PoC iteration 1. To adopt one, select a release and define its
requirements and acceptance criteria in `SRS.md`.

The reserved IDs link these proposals to SRS versions 0.3 through 0.6.

## Candidate product and UI behavior

| Reserved ID | Candidate behavior |
|---|---|
| PROD-004 | Expose canonical measurements and derived assessments to configured external consumers. |
| PROD-005 | Failure of an optional external integration must not stop acquisition, assessment, or local presentation. |
| EVAL-007 | External weather, if enabled, remains optional and freshness-aware and never replaces local measurements. |
| UI-007 | Define provisioning, update, and other post-PoC lifecycle screens when those features enter scope. |
| UI-012 | Remove stale external weather information from ordinary presentation instead of showing it as current. |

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

- Replace the PoC SGP30 profile with an SGP41 profile, including VOC/NOx Gas Index processing, cadence,
  temperature/humidity input, lifecycle, evaluator semantics, and source priority.
- Reconsider manufacturer-supported algorithm-state continuity only if a selected future sensor and
  observed reset/outage behavior demonstrate material benefit. The default future strategy is one
  eligible dirty-state checkpoint at controlled low-battery shutdown, with manufacturer maximum-age,
  sensor identity, algorithm version, integrity, and invalidation checks on restore.
- Add manual SPS30/SEN5x fan cleaning or automatic-cleaning interval control only if continuous internal
  manufacturer cleaning proves insufficient for the selected operating/power profile.
- Add opt-in manufacturer self-tests only as explicit assembly/service diagnostics with exact duration,
  acquisition interruption, result interpretation, and recovery behavior.
- Add persistent ASC or other sensor configuration only for a concrete product need, with EEPROM-wear,
  validation, defaults, diagnostics, reset, and migration rules.
- Add future sensor-persistent reset/configuration operations only behind an explicit destructive-
  operation contract. The PoC application/settings factory-reset boundary is already fixed by `DEC-089`.

The following sensor families were named during requirements and hardware discussions. They are an
evaluation register, not a production BOM, promised support matrix, or accepted source-priority order:

- **SGP41** — intended successor to the PoC SGP30, evaluated with the manufacturer VOC/NOx algorithms
  and canonical temperature/humidity inputs rather than by preserving the SGP30 eCO2/TVOC contract.
- **SHT4x, especially SHT45** — candidate dedicated ambient temperature/humidity source and compensation
  input, evaluated against BME280 for module availability, placement sensitivity, self-heating, accuracy,
  and cost.
- **SFA30/SFA40** — optional formaldehyde capability; adding it requires its own metric/evaluator meaning
  and must not relabel the reading as generic VOC or air safety.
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

User calibration, forced calibration, and offset tuning that require controlled external references are
not roadmap candidates by default; `DEC-084` remains authoritative unless the owner explicitly reopens
that product boundary.

## Deferred history and trends

Long-term environmental history remains an external-system responsibility by default. MQTT or another
selected external schema may expose current canonical/derived values and provenance to a time-series
consumer without coupling acquisition to that consumer.

A later local trend feature is a separate candidate, not permission to add a general history service to
the PoC. It shall remain volatile: reset or power loss may discard it completely, and it shall not write
measurements or trend samples to non-volatile memory. Before promotion it must define the exact user
outcome, covered metrics, sample reduction, volatile retention duration, fixed RAM/PSRAM capacity,
overflow policy, and rendering/publication consumers. Evaluator-local windows and the diagnostic event
ring remain separate bounded owners and shall not be repurposed as measurement history (`DEC-090`).

## Connectivity and external interfaces

| Reserved ID | Candidate behavior |
|---|---|
| NET-001..NET-006 | Optional 2.4 GHz Wi-Fi, bounded reconnect, provisioning/time-sync behavior, and diagnostics. |
| MQTT-001..MQTT-009 | MQTT as the primary external telemetry transport with a versioned schema, bounded reconnect/offline behavior, optional commands, and an approved security profile. |
| HA-001..HA-002 | Home Assistant remains an optional consumer; discovery needs a complete entity and lifecycle contract. |
| WEB-001..WEB-003 | A bounded local provisioning/configuration/maintenance/diagnostic interface, not a history or dashboard product. It may become the primary client for the broader shared configuration registry, but local bootstrap/recovery and PoC system/diagnostics remain usable without an already-working network (`DEC-093`). |
| WTHR-001..WTHR-004 | Optional Open-Meteo provider behind an abstraction with source/time/freshness/error provenance. |

## Power, OTA, security, and external diagnostics

| Reserved ID | Candidate behavior |
|---|---|
| HW-031..HW-032 | Optional whole-station rechargeable Li-ion/LiPo backup hardware and supported power-fault reporting; this is distinct from RTC backup power. |
| PWR-001..PWR-005 | Battery/charging state, dimming/sleep interaction, critical-power behavior, and diagnostics. |
| OTA-001..OTA-006 | Signed, compatible GitHub Releases distribution with health confirmation and rollback; USB recovery remains in the PoC SRS. |
| CFG-007..CFG-008 | Secret redaction and any future configuration import/export contract. |
| SEC-002..SEC-007 | Credential handling, authenticated state changes, full threat model, production hardening profile, and privacy policy for network/update/debug surfaces. |
| DIAG-003 | Diagnostics for Wi-Fi, MQTT, time, weather, web, OTA, and optional power features when enabled. |
| NFR-002 | Local monitoring remains available during external network/service loss. |
| TEST-005..TEST-007 | External-service outage, update/rollback, schema compatibility, and production-security tests. |

## Deferred questions

### Network, MQTT, Home Assistant, and security

- **Q-NET-001..Q-NET-005:** provisioning/recovery, supported network types, reconnect policy, NTP, timezone, and unsynchronized-time behavior.
- **Q-MQTT-001..Q-MQTT-009:** topic hierarchy, payload/schema, QoS/retain/LWT, cadence, offline queue, catalog negotiation, precision/errors, broker/session behavior, and remote commands.
- **Q-HA-001:** discovery entities, IDs, metadata, availability, and cleanup.
- **Q-SEC-001..Q-SEC-007:** threat model, secure boot/flash encryption, TLS/CA provisioning, authentication/authorization, secret storage, debug exposure, downgrade prevention, and key rotation.

### Web and weather

- **Q-WEB-001..Q-WEB-004:** operating mode, transport/authentication/session security, editable operations, and resource/browser budget.
- **Q-WTHR-001..Q-WTHR-006:** provider extensibility, Open-Meteo usage tier, location/privacy, fields, cadence/cache/staleness, and evaluator rules.

### Battery and OTA

- **Q-PWR-001..Q-PWR-005:** duration of whole-station Li-ion/LiPo backup, battery and charger/protection/power-path hardware, which MCU/sensor loads remain continuously active, low-power behavior, sleep, graceful shutdown, and battery health. The future battery is not an RTC cell and does not replace wear-aware PoC persistence policy.
- **Q-OTA-001..Q-OTA-006:** release source/manifest, signing, channels, compatibility/downgrade, health confirmation/rollback, and storage-schema migration.
- **Q-NFR-007:** the maintained partition sizes are now selected by `DEC-095`. Before OTA is enabled,
  account for signed artifact/rollback overhead inside each 4 MiB slot and decide whether any explicitly
  accepted future data area should consume part of the currently unallocated flash reserve.

### Operations and later architecture

- **Q-SENS-FUT-001:** select and promote the SGP41 replacement profile and any evidence-justified
  maintenance item from the deferred sensor register above.
- **Q-CFG-004:** whether configuration import/export/backup is needed and how compatibility and secrets are handled.
- **Q-UI-005:** whether later releases need runtime localization and how locale formatting remains separate from contract units.
- **Q-OPS-001:** support-bundle content and privacy.
- **Q-COMPAT-001:** compatibility policy for external schemas.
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
