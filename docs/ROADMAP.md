# Product roadmap

Status: non-normative candidate scope

Last updated: 2026-12-20

These proposals are deferred. To adopt one, select a release and define its requirements
and acceptance criteria in `SRS.md`.

The reserved IDs link these proposals to SRS versions 0.3 through 0.6.

## Deferred external reference projections

The station-owned Room condition remains the current product assessment. A later release may add
separate GO IAQS and/or pollutant-specific WHO AQG projections only after `Q-REF-001` selects exact
published revisions, scopes, time bases, coverage/quality rules, verification evidence, and publication
terms. Natural compatibility is useful, but neither reference is a hardware target or permission to
relabel an approximate/partial result. For GO IAQS choose Starter, Ultimate or a supported real-time
score. For WHO AQG select pollutants and guideline or interim targets. Check attribution, name use and
revision policy before publication. The research basis is recorded in
[`research/INDOOR_ENVIRONMENT_ASSESSMENT.md`](research/INDOOR_ENVIRONMENT_ASSESSMENT.md).

## Deferred enclosure lighting

### RGB-SPATIAL-01

[DEC-228](DECISIONS.md#use-one-centered-status-indicator-dec-228) fixes the supported counts
and shared meaning. The [current driver](ARCHITECTURE.md#rgb-current-state-output) broadcasts
one color on longer chains. Prototype spatial motion when a strip and diffuser are available.
Keep the single-pixel build and its approved timing as the visual reference.

Treat the strip as one light. Mirror positions at equal distance from the center.
For three pixels the distances are `1 0 1`. For five they are `2 1 0 1 2`. A single pixel
has no offset. Try the following movements behind the diffuser.

| Event | Proposed motion |
|---|---|
| Startup | Two blue breaths spreading gently from the center |
| Steady room state | One uniform, stationary color |
| Room color change | New color reaches the center first and moves outward |
| Recovery or fault | One cyan or two magenta waves moving outward |
| Connection reminder | Edges dim first, the center follows, then light returns from the center |

Keep one projector for meaning, priority, repeat timing and completion. Vary progress by
position within each fade before quantization. Preserve the shared endpoints, full black
hold, room-color pauses and live brightness control. Retarget from each visible color.
The strip should finish together within the existing timing budget. Keep transport details
inside the RGB adapter and avoid per-pixel service subscriptions.

Before promoting the effects into the SRS, compare a uniform fade with a symmetric wave
on the intended spacing and diffuser. Check the following on the selected hardware.

1. Verify pixel order, GPIO, power margin, startup/reset behavior and total perceived brightness
   at each setting, including off. More emitters can make the same channel values too bright.
2. Measure transport timing, CPU and memory. With today's encoding four complete subframes
   need `4 × (24 × pixels + 1) + 1` RMT symbols including latch and end markers. That is
   101, 293 or 485 symbols respectively. Only the single-pixel sequence fits the current
   144-symbol loop. Compare delivery options before choosing a peripheral mode.
3. Replay the single-pixel reference, check mirror symmetry and interrupted fades on host,
   then inspect low-brightness stepping, flicker and signal separation under station load.
   Record the accepted hardware, timing and transport before enabling spatial effects.

## Deferred sensor evolution and maintenance

These items are intentionally absent from the PoC implementation but retained for explicit later
selection. Their presence here does not authorize an implementation until the item is promoted into the
SRS with sensor-specific prerequisites, outcomes, persistence rules, and acceptance evidence.

The accepted persistence boundary is narrower than the maintenance command set: only explicit slowly changed
fixed installation/integration configuration may be promoted. Measurements, filter windows, learned baselines,
adaptive algorithm state, and maintenance progress are not planned persistent data. Reopening that boundary would
require a new product decision rather than an implementation convenience.

- Retain automatic-cleaning interval control and SEN5x fan cleaning for later evaluation.
  Manual SPS30 fan cleaning is implemented under `SPS30-008` and `MAINT-011`.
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

- **SGP40 and SGP41** already supply Gas Index measurements and feed Room condition
  under `SGP4X-001` and `DEC-171`. A final hardware choice between gas sensors remains separate.
- **VEML7700** already provides local ambient light for automatic brightness under `LIGHT-001`.
  It remains outside environmental inventory and assessment. Final optical checks are tracked in
  [Display settings](../PLAN.md#display-settings).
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

## Deferred long-term history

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
| HW-031..HW-032 | Optional whole-station rechargeable Li-ion/LiPo backup hardware and supported power-fault reporting. |
| PWR-001..PWR-005 | Battery/charging state, dimming/sleep interaction, critical-power behavior, and diagnostics. |
| OTA-001..OTA-006 | Signed, compatible GitHub Releases distribution with health confirmation and rollback; USB recovery remains in the PoC SRS. |
| CFG-007..CFG-008 | Future configuration import/export/backup contract; secrets remain excluded unless an explicitly protected transfer format is accepted. |
| SEC-008..SEC-010 | OTA signing/key rotation and any future remote-access threat model beyond the active local LAN/captive profile. |

## Deferred questions

### Home Assistant and later external compatibility

- **Q-HA-001:** discovery entities, IDs, metadata, availability, and cleanup.
- **Q-COMPAT-001:** compatibility policy for external schemas.

### Battery and OTA

- **Q-PWR-001..Q-PWR-005:** duration of whole-station Li-ion/LiPo backup, battery and charger/protection/power-path hardware, which MCU/sensor loads remain continuously active, low-power behavior, sleep, graceful shutdown, and battery health. Keep the wear-aware persistence policy.
- **Q-OTA-001..Q-OTA-006:** release source/manifest, signing, channels, compatibility/downgrade, health confirmation/rollback, and storage-schema migration.
- **Q-NFR-007:** the maintained partition sizes are now selected by `DEC-095`. Before OTA is enabled,
  account for signed artifact/rollback overhead inside each 4 MiB slot and decide whether any explicitly
  accepted future data area should consume part of the currently unallocated flash reserve.

### OTA release proposal

Working proposal for Q-OTA-001..006. Before distributing firmware images, review the source
and notice requirements for the linked libraries under [DEC-238](DECISIONS.md#project-license-and-warranty-dec-238).
The current [partition table](../firmware/partitions.csv) reserves two 4 MiB application slots
and `otadata`. The current firmware has no OTA client. The development version in
[CMake](../firmware/CMakeLists.txt) cannot identify an individual build.

- **Identify the build.** Build from a clean release commit. Bind the release version, full commit
  ID, target, board profile, partition layout, compatible settings schemas, image length and SHA-256
  to the signed release manifest. Check the digest of the final downloadable image, including its
  signature. Distinguish it from the ELF digest in diagnostics. Include the channel and signing
  key ID. Define key rotation and downgrade policy before shipping the first verifier.
- **Keep the sources reachable.** Put a permanent source link beside the image in the release,
  manifest and update UI. Use the commit archive when it contains all project inputs. Supply any
  missing inputs alongside it, including configuration changes, scripts, required dependency
  sources, licenses and notices. Preserve access for older versions. Verify a fresh unpacked
  build and document installation over USB. The UTC build stamp changes on a rebuild. Compare
  the download with the signed release digest. Keep signing keys and device data private.
- **Preserve recovery.** Verify compatibility and authenticity before switching slots. Use
  [ESP-IDF rollback](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html#app-rollback)
  and confirm a trial boot only after bounded local checks of settings, acquisition and the
  main loop. An unavailable cloud service or missing optional sensor should not force rollback.
  Keep the previous settings readable until confirmation. Reject incompatible upgrades without
  a tested migration path. The manual reset for [schema 12](WORK_HISTORY.md#independent-rgb-timing)
  illustrates why booting the previous application alone can be insufficient.
- **Exercise failure paths.** Test truncated, altered and wrong-board images, interrupted writes,
  power loss during migration, an unconfirmed boot, return to the previous settings, key rotation
  and installation of an owner-built image via USB without a project signing key. Keep the
  recovery path independent of the update service.

### Operations and later architecture

- **Q-SENS-FUT-001:** Only additional SGP4x maintenance remains deferred.
  The former `SGP41-DRIVER-01` work is covered by the [sensor requirements](SRS.md) under `SGP4X-001` onward.
- **Q-CFG-004:** whether configuration import/export/backup is needed and how compatibility and secrets are handled.
- **Q-UI-005:** whether later releases need runtime localization and how locale formatting remains separate from contract units.
- **Q-OPS-001:** support-bundle content and privacy.
- **Q-LIFE-001:** support lifetime for hardware revisions and deprecated sensors.
- **Q-UI-010:** recommendation localization and ownership.
- **Q-ARCH-001:** whether a concrete later use case justifies a separate event-bus/plugin subsystem beyond static typed interfaces.
- **Q-API-001:** whether any REST/HTTP API is needed beyond the selected web UI and MQTT contracts.

### Platform extension questions

- **Hardware profiles.** If a proposed assembly needs two instances of one model,
  check addressing, stable identity and source ranking under `DISC-008`. For a new
  bus or user-selectable priorities, first show where the current I2C and build-time
  profiles fall short.
- **Core reuse.** When a second application needs the measurement pipeline, try one
  independently supplied driver and one consumer against the existing core. Identify
  station-specific dependencies before deciding whether a public library is useful.
- **Delivery.** If independent destinations need guaranteed retries, compare forwarding
  from the MQTT broker with tracking acknowledgements on the station. Account for
  bounded memory and a destination that stays offline.

## Deferred developer workflow choices

- Reconsider PlatformIO only through a separate measured decision that consumes the same pinned native
  ESP-IDF project, Kconfig/component graph, dependency versions, host tests, target profiles, flashing,
  monitoring, and CI outcomes. It must not create a second source of configuration or dependency truth.
- Re-evaluate optional analysis, security, and test tools only when they add useful non-duplicate findings
  at low setup, runtime, suppression, ownership, and local-model workflow cost. A tool is not adopted only
  to replace a small transparent project check with a larger opaque dependency.

## Promotion rule

Agree the intended outcome and release boundary with the owner. Settle the relevant choices,
update the SRS and measurable checks, and keep the affected records current under the
[recording rules](README.md#recording-rules).
