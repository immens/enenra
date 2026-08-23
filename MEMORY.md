# Project memory

Last updated: 2026-08-23

SRS baseline: draft v0.68, connected standalone iteration, not approved

Use the SRS, architecture, decision log, plan and status to resolve discrepancies.

## Product and hardware

- The project is named **Enenra** with the brief **Indoor environment monitoring station**. Current
  technical namespaces, public include paths, build/configuration prefixes, and the project NVS label use
  `enenra`; stable `AQI-*` requirement IDs and archived evidence retain their historical names.
- This is an open-source/personal DIY indoor-environment station, not a certified, medical, regulatory,
  commercial, or production instrument. Its `overall_attention` is presented as station-owned Room
  condition, not AQI/IAQI. GO IAQS and WHO AQG are optional separate reference projections under
  `Q-REF-001`. The station must remain locally useful without network integrations.
- The active connected iteration adds Wi-Fi, one full local Preact Web UI over LAN/captive access, MQTT,
  weather, and a fixed volatile 24-hour trend ring. Captive access is not a reduced network wizard.
- Release secrets use HMAC-based NVS with one device eFuse key against passive flash dumps; owner
  reflash/debug remains unrestricted, without Flash Encryption, Secure Boot, TLS, or debug lockdown.
  Captive `Enenra-XXXXXX` uses a volatile eight-digit WPA2 PoP. Web uses a private unversioned API and
  per-request password confirmation without a session. `DEC-118` fixes PBKDF2-HMAC-SHA-256 over 8–64
  exact UTF-8 bytes, a 16-byte salt, 3,200 iterations, 32-byte result, volatile global throttle, and local
  password-only recovery.
- The reference controller is ESP32-S3-WROOM-1-N16R8 on the owner-identified AI-S3 carrier with
  ESP32-S3-DevKitC-1-compatible headers. Native USB is the verified flash/monitor/recovery path.
- Current sensor hardware is SCD41 (`0x62`), SCD30 (`0x61`), BME280 (`0x76`), SGP30 (`0x58`), and SPS30
  (`0x69`) on GPIO5/GPIO6. The temporary 128x64 OLED at `0x3C` uses GPIO15/GPIO7 and a fixed 25-column
  viewport from the pinned five-pixel-advance font; it does not select the final product display.
- Breakout modules are currently powered from 5 V through their own regulators while I2C logic is 3.3 V.
  Their changing parallel pull-ups are not a product constant. Final common bus electrical/timing/recovery
  behavior remains blocked by `Q-HW-005` and `Q-HW-008`.
- The equivalent ESP32-S3 I2C controllers have fixed roles: I2C0 owns the GPIO5/GPIO6 sensor bus; I2C1 is
  the GPIO15/GPIO7 local-system bus for the ordered DS3231-family RTC and compatible future touch/light
  endpoints. RTC uses 100 kHz; a 400 kHz endpoint still requires populated-bus electrical acceptance.
- Display/input is not accepted; Waveshare 29318 is the current target candidate. Its touch example matches
  GPIO15/GPIO7, while its example GPIO6 backlight must be remapped around sensor SCL.
- RTC is a system peripheral, not sensor inventory. The concrete RTC driver owns device-format/status
  validation and emits a normalized UTC sample; DS3231 requires a coherent structurally valid calendar
  with `OSF=0`. The common wall-clock service knows no BCD/register details and stores no NVS trust marker.
  NTP or explicit manual synchronization writes/read-verifies through that boundary. The delivered module's
  IC, cell/charging, pull-ups, levels, and retention remain open under `Q-HW-014`; monotonic behavior remains
  independent.
- The actual AI-S3 carrier's single on-board WS2812B-compatible pixel is on GPIO48; a distinct GPIO47
  probe produced no response. It is an optional product `StationModel` output, not a debug-only LED. Its
  maintained animation cadence is controlled by one private 10 ms constant; 8 ms is the documented 125 Hz
  comparison value and does not change effect durations.

## Toolchain and implementation constraints

- Native `idf.py` through `./tools/idf.sh` with ESP-IDF v6.0.2 is the only canonical target build graph.
  PlatformIO and parallel dependency graphs are excluded.
- `firmware/` is the self-contained ESP-IDF project inside the wider product monorepository. Root `tools/`
  remain the stable entry points; target composition, private ESP-IDF adapters, and target diagnostics live
  under `firmware/main/{station,platform,diagnostics}`. Future PCB, schematic, and enclosure artifacts own
  separate root subtrees when they exist.
- Project application/domain code is C++20 without exceptions or RTTI. Production ownership is bounded
  and allocation-free: no owning dynamic STL, recurring heap allocation, recursion, or private recurring
  driver tasks.
- Optional drivers/services use positive Kconfig flags and must disappear from the source graph when
  disabled. Sensor-path capacities derive from enabled-driver metadata rather than a global maximum.
- The ordinary image is INFO-only. `tools/idf-debug.sh <tag[,tag...]|all>` compiles selected project DEBUG
  call sites without runtime tag machinery or unrelated ESP-IDF DEBUG output. UART/monitor defaults are
  576000.
- Use `./tools/check.sh quick` while iterating and `./tools/check.sh full` before handoff. Do not commit,
  push, rewrite history, or discard unrelated changes without explicit owner direction.

## Durable architecture facts

- Drivers acquire and validate physical data. The aggregator selects one canonical source per capability
  by fixed driver-owned priority. Evaluators create derived/attention results. Presentation consumes only
  complete `StationModel` generations plus bounded startup/system state when no model can exist.
- Value contracts distinguish the capability-wide semantic domain, each sensor's technically admissible
  output domain, and any narrower manufacturer-guaranteed accuracy/performance interval. Drivers own the
  latter two and initial quality; an admissible value outside the guaranteed interval is preserved as
  `degraded/accuracy_not_guaranteed`, while the aggregator checks only common semantics and preserves that
  quality.
- `ISensorDriverProvider` owns positive model-specific probing/construction; `ISensorDriver` owns device
  lifecycle, capabilities, scheduling, acquisition, diagnostics, optional inputs, and maintenance. Common
  layers contain no concrete sensor branches.
- Cross-sensor compensation uses declared source-independent driver inputs resolved only from canonical or
  derived metrics. Drivers never call each other, consume another raw source directly, choose input
  provenance, or turn a runtime input into an implicit persistent write.
- The maintained input paths are canonical BME280 pressure to SCD4x/SCD30 and derived absolute humidity
  from canonical temperature/RH to SGP30. Missing optional input never blocks acquisition.
- Missing/replaced/unsupported accepted hardware remains a device-health fault independently from
  canonical metric fallback or unavailability. Runtime hot-plug is absent.
- Measurements, the fixed 288-by-five-minute seven-metric trend ring, logs, and diagnostic events are
  volatile and never periodically persisted. Trend storage is at most 36 KiB internal RAM, consumes only
  complete `StationModel` generations, and remains outside core/evaluators.
- One presentation-independent schema-2 configuration registry owns build-derived fixed entry/value
  capacities and atomic generations. Network contributes one validated Personal station profile
  (four settings/880 bytes); secret reads expose only configured state. Real credentials remain blocked
  until the accepted HMAC-NVS release path is provisioned and verified.
- Inventory uses two complete CRC/schema/length/generation records in the 32 KiB `enenra_data` NVS partition.
  Both at-most-834-byte records are read sequentially through one scratch blob; no active-slot marker is
  authoritative. First absence enrolls all positively identified compiled devices. Corrupt/incompatible/
  unreadable storage never silently re-enrolls.
- Current presentation contracts require main, per-domain detail, and system/diagnostics groups, but no
  final renderer or display/input hardware is selected; the temporary SSD1306 output is only a bounded
  diagnostic projection. The main summary serves an ordinary room viewer without requiring
  sensor knowledge; details and system/diagnostics serve the technical owner/maintainer through progressive
  disclosure. Five primary journeys cover glance status, reason/action, environmental-versus-device fault,
  technical inspection, and offline configuration/recovery. Human-facing outputs may omit unsupported
  detail but cannot contradict shared environmental, health, urgency, factor, or action semantics. Final
  display acceptance uses full-scale rendering on the selected physical panel rather than pixel mockups
  alone. RGB/display/Web/MQTT are build-selected subscribers to complete model generations; output-specific
  behavior remains in each adapter.

## Current implementation snapshot

- SCD41, SCD30, BME280, SGP30, SPS30, temporary OLED, and optional RGB output are integrated and observed
  on the reference hardware. The host suite contains 19 CTest executables. SPS30 `not_ready` during its
  internal-cleaning-length gap is not an error.
- Software supports SCD40/SCD41/SCD42/SCD43 through one variant-profiled `scd4x` driver; only SCD41 has
  been physically verified. SCD30 is a separate family and driver.
- The ordinary profile builds one five-device, 16-capability current station view and persists the accepted
  five-device inventory. First enrollment and subsequent valid generation-1 reload/reconciliation were
  observed on target.
- The selected N16R8 layout keeps 32 KiB system NVS, 32 KiB project NVS, 8 KiB OTA metadata, 128 KiB
  reserved coredump space, and two 4 MiB OTA app slots without a factory app.
- Resource proposals are estimated first from static storage, dependency closure, cadence/work, and
  ownership/stack. The full gate fingerprints profile-sensitive inputs, incrementally builds the default
  target when unchanged, and rebuilds both default/no-sensors profiles only when that contract changes;
  `./tools/check-build-profiles.sh measure` forces clean paired attribution for final acceptance.
- Inventory, variable-value configuration, the bounded network coordinator/ESP-IDF radio-IP adapter, and
  local captive-credential projection are complete. Radio composition, Web, protected credentials, and history remain later.

## Unresolved decisions worth checking first

- `Q-HW-005`, `Q-HW-008`: final populated-bus electrical/timing/recovery package.
- `Q-HW-014`: physical acceptance of the delivered RTC IC/module, backup/charging, pull-ups, levels, retention,
  and later populated local-system bus.
- `Q-CFG-002`, `Q-CFG-005`: concrete enabled setting registry/defaults/ranges and evaluator override bounds.
- `Q-NFR-006`: final adapter blocking/watchdog values.
- Display/input selection remains deferred; do not infer it from old mockups or research.

## Routing

- Current work and exact next action: `STATUS.md`
- Phase/task selection and packet template: `PLAN.md`
- Normative behavior: `docs/SRS.md`
- Accepted rationale and unresolved questions: `docs/DECISIONS.md`, `docs/OPEN_QUESTIONS.md`
- Implemented flow/ownership: `docs/ARCHITECTURE.md`
- Hardware profile: `docs/HARDWARE_POC.md`
- Build and contribution workflow: `README.md`, `CONTRIBUTING.md`

Update this file only when a durable non-obvious fact changes. Put temporary logs, detailed validation,
and completed-task narratives in status or archive/evidence files instead.
