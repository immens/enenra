# Post-PoC roadmap

Status: non-normative candidate scope

Last updated: 2026-08-18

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

## Connectivity and external interfaces

| Reserved ID | Candidate behavior |
|---|---|
| NET-001..NET-006 | Optional 2.4 GHz Wi-Fi, bounded reconnect, provisioning/time-sync behavior, and diagnostics. |
| MQTT-001..MQTT-009 | MQTT as the primary external telemetry transport with a versioned schema, bounded reconnect/offline behavior, optional commands, and an approved security profile. |
| HA-001..HA-002 | Home Assistant remains an optional consumer; discovery needs a complete entity and lifecycle contract. |
| WEB-001..WEB-003 | A bounded local provisioning/configuration/maintenance/diagnostic interface, not a history or dashboard product. |
| WTHR-001..WTHR-004 | Optional Open-Meteo provider behind an abstraction with source/time/freshness/error provenance. |

## Power, OTA, security, and external diagnostics

| Reserved ID | Candidate behavior |
|---|---|
| HW-031..HW-032 | Optional backup-power hardware and supported power-fault reporting. |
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

- **Q-PWR-001..Q-PWR-005:** purpose and duration of backup power, battery hardware, low-power behavior, sleep, and battery health.
- **Q-OTA-001..Q-OTA-006:** release source/manifest, signing, channels, compatibility/downgrade, health confirmation/rollback, and storage-schema migration.
- **Q-NFR-007:** firmware-size and dual-slot OTA budget.

### Operations and later architecture

- **Q-CFG-004:** whether configuration import/export/backup is needed and how compatibility and secrets are handled.
- **Q-UI-005:** whether later releases need runtime localization and how locale formatting remains separate from contract units.
- **Q-OPS-001:** support-bundle content and privacy.
- **Q-COMPAT-001:** compatibility policy for external schemas.
- **Q-LIFE-001:** support lifetime for hardware revisions and deprecated sensors.
- **Q-UI-010:** recommendation localization and ownership.
- **Q-ARCH-001:** whether a concrete later use case justifies a separate event-bus/plugin subsystem beyond static typed interfaces.
- **Q-API-001:** whether any REST/HTTP API is needed beyond the selected web UI and MQTT contracts.

## Promotion rule

For any roadmap milestone:

1. select the exact outcome and release boundary;
2. answer only the questions applicable to that outcome;
3. add or revise normative SRS requirements and measurable checks;
4. update decisions, memory, plan, status, and traceability;
5. then create implementation task packets.
