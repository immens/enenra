# Project memory

Last updated: 2026-08-30

SRS baseline: draft v0.96, connected standalone iteration, not approved

Use the SRS, architecture, decision log, plan and status to resolve discrepancies.

## Product and hardware

- The project is **Enenra — Indoor environment monitoring station**. Current technical identifiers use
  `enenra`; stable historical requirement/evidence IDs are unchanged.
- This is an open-source/personal DIY indoor-environment station, not a certified, medical, regulatory,
  commercial, or production instrument. Its `overall_attention` is presented as station-owned Room
  condition, not AQI/IAQI. GO IAQS and WHO AQG are optional separate reference projections under
  `Q-REF-001`. The station must remain locally useful without network integrations.
- The connected iteration uses one full local Preact Web UI over LAN/captive access and a volatile 24-hour
  trend ring; captive mode is not a reduced wizard. The default-disabled Open-Meteo profile owns
  model-current conditions plus six native-hourly records for glance-oriented display/Web presentation;
  it does not request daily or interpolated 15-minute data. Sunrise/sunset is a separate future local
  derivation; current dew point is provider-supplied and presentation-only (`DEC-141`, `DEC-144`, `DEC-145`).
  MQTT is the next connected slice: one retained QoS-0 complete-state snapshot plus separate retained QoS-1
  availability/LWT, with no commands, offline history, per-metric topics, or current HA Discovery (`DEC-146`).
- The accepted pending Web styling migration retains Preact/Vite/uPlot, depends on one project-owned shared token
  source, and uses build-time Tailwind plus a strict prefixed DaisyUI family whitelist. Six shared presentation
  primitives and genuinely semantic domain components replace per-module style variants; Svelte/SvelteKit,
  built-in Daisy themes, runtime CSS/CDN, dynamic utility construction, and a custom widget framework remain out
  (`DEC-164`). Portable project workflows live under `.agents/skills/`; skills are not build inputs or product authority.
- Maintained release secrets use HMAC-NVS against passive flash dumps while owner reflash/debug stays open;
  there is no Flash Encryption, Secure Boot, TLS, or debug lockdown. Captive uses volatile eight-digit WPA2
  PoP; Web uses per-request PBKDF2-backed owner confirmation without login/session (`DEC-118`).
- The reference controller is ESP32-S3-WROOM-1-N16R8 on the owner-identified AI-S3 carrier with
  ESP32-S3-DevKitC-1-compatible headers. Native USB is the verified flash/monitor/recovery path.
- Current sensor hardware is SCD41 (`0x62`), SCD30 (`0x61`), BME280 (`0x76`), SGP30 (`0x58`), and SPS30
  (`0x69`) on GPIO5/GPIO6. The temporary 128x64 OLED at `0x3C` uses GPIO15/GPIO7 and a fixed 25-column
  viewport from the pinned five-pixel-advance font; it does not select the final product display.
- Breakouts currently use 5 V module power and 3.3 V I2C. Breadboard pull-ups are not a product constant;
  final bus electrical/timing/recovery behavior remains `Q-HW-005`/`Q-HW-008`.
- The equivalent ESP32-S3 I2C controllers have fixed roles: I2C0 owns the GPIO5/GPIO6 sensor bus; I2C1 is
  the GPIO15/GPIO7 local-system bus for the ordered DS3231-family RTC and compatible future touch/light
  endpoints. RTC uses 100 kHz; a 400 kHz endpoint still requires populated-bus electrical acceptance.
- Waveshare 29318 LCD, touch, and read-only microSD pass bring-up. LVGL 9, official `esp_lvgl_port`, and a 480x320 SDL
  simulator are selected; layout/artwork and buffer placement remain open. The future carrier
  must current-limit/default-off its shared display/card power domain; GPIO6 still belongs to sensor SCL.
- RTC is a system peripheral, not sensor inventory. Its driver owns format/status validation and normalized
  UTC; common wall time knows no device registers or NVS trust marker. Physical module acceptance remains
  `Q-HW-014`, and monotonic scheduling stays independent.
- The AI-S3 carrier's WS2812B-compatible pixel is on GPIO48 (GPIO47 probe failed). It is a product
  `StationModel` output; one private 10 ms cadence controls its effects.

## Toolchain and implementation constraints

- Internal RAM owns correctness-critical current/control state, RTOS/ISR/DMA objects, bounded transfer buffers,
  the 32-record significant-event ring, and transient secret scratch. External BSS in static PSRAM owns the bounded
  trend and weather/provider backing stores plus pinned ESP-IDF state explicitly annotated as external-safe; later
  display bulk storage follows the same profile-declared policy. Immutable generated resources remain in flash and durable state
  in its owned NVS domain. Missing profile-required PSRAM is explicit failure, never silent internal fallback; N16R8
  remains the development profile rather than a proven minimum product configuration (`DEC-142`).
- The maintained N16R8 profile pins its integrated Octal PSRAM to the module-specified stable 80 MHz maximum;
  40 MHz is not inherited and experimental Octal 120 MHz is excluded (`DEC-143`).

- Native `idf.py` through `./tools/idf.sh` with ESP-IDF v6.0.3 is the only canonical target build graph.
  PlatformIO and a second dependency/task graph are excluded; safe independent work uses native tool
  parallelism under `DEC-131` while dependent outer stages remain ordered.
- `firmware/` is the self-contained ESP-IDF project inside the wider product monorepository. Root `tools/`
  remain the stable entry points; target composition, private ESP-IDF adapters, and target diagnostics live
  under `firmware/main/{station,platform,diagnostics}`. Future PCB, schematic, and enclosure artifacts own
  separate root subtrees when they exist.
- Project application/domain code is C++20 without exceptions or RTTI. Production ownership is bounded
  and allocation-free: no owning dynamic STL, recurring heap allocation, recursion, or private recurring
  driver tasks.
- Optional sensor drivers and the temporary OLED use positive Kconfig flags and disappear from the source
  graph when disabled. Other current product services are mandatory. Sensor-path capacities derive from
  enabled-driver metadata rather than a global maximum.
- The ordinary image is WARN/ERROR-only. `tools/idf-debug.sh <tag[,tag...]|all>` compiles selected project DEBUG
  call sites without runtime tag machinery or unrelated ESP-IDF DEBUG output. UART/monitor defaults are
  576000.
- Use concise `./tools/check.sh quick` while iterating and `./tools/check.sh full` for production-code,
  build/dependency, toolchain, or release/sign-off work. `--verbose` is diagnostic only; failure keeps a
  bounded tail and complete temporary log. Do not commit, push, rewrite history, or discard unrelated work
  without explicit owner direction.

## Durable architecture facts

- Drivers acquire and validate physical data. One ordered product-composition catalogue ranks every enabled
  source-capability pair; the aggregator selects one canonical source using its compact resolved rank.
  Evaluators create derived/attention results. Presentation consumes only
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
- Measurements, the 288-by-five-minute seven-metric trend ring, logs, and diagnostics are volatile. Trends
  use at most 36 KiB RAM, consume complete models, and remain outside core/evaluators.
- One presentation-independent schema-5 registry owns fixed-capacity atomic configuration and accepts only
  its exact current record format. Shared `system.location.*` owns coordinates/label;
  Weather owns only enablement/cadence. Secret reads expose only configured state. Plaintext credentials
  are development-only; maintained release acceptance requires verified HMAC-NVS provisioning. Before an
  explicit release compatibility baseline, use a clean schema bump and project-data reset; do not retain
  fallback readers, legacy aliases, migration paths, or obsolete compatibility branches for development data.
- Inventory uses two complete CRC/schema/length/generation records in `enenra_data`, without an authoritative
  active-slot marker. First absence enrolls discovered compiled devices; damaged storage never re-enrolls.
- Presentation requires main, detail, and system/diagnostics groups for room viewers and technical owners.
  Waveshare 29318 is the selected display/input target. Outputs may omit unsupported detail but cannot contradict shared
  environment/health/action state. RGB and Web are mandatory subscribers; OLED and sensor drivers remain
  build-selectable, and output-specific behavior stays adapter-owned.

Current implementation state, exact resource evidence, and next work live only in `STATUS.md` and `PLAN.md`;
do not duplicate their fast-changing snapshot here.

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
