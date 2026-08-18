# Project memory

Last updated: 2026-08-18

SRS baseline: draft v0.7, PoC-only, not approved

See `docs/SRS.md` for requirements and `docs/DECISIONS.md` for the reasons behind them.

## Current state

- The original fragmented 105-document requirements draft has been consolidated into one normative PoC-only SRS; future candidates are preserved separately in `docs/ROADMAP.md`.
- Requirements clarification is in progress. Questions are being closed in short thematic rounds rather than as one questionnaire.
- A minimal native ESP-IDF v6.0.2 scaffold now builds for `esp32s3`. It includes a project-owned C++20 core seam, a host smoke test, dependency manifest/lock, formatting and static-analysis scripts, and exact commands in `AGENTS.md` and `README.md`.
- Display, touch, sensor drivers, and real-hardware acceptance are not implemented. Detailed coding packets must not assume answers to blocking P0 questions or unrecorded GPIO wiring.

## Stable product facts

- Product: an autonomous indoor air-quality station for controlled indoor spaces, plus a reusable firmware platform for compile-time product profiles.
- Audience and project model: open-source personal/DIY use by home enthusiasts. Commercialization, serial production, certification, and medical/regulatory claims are not planned.
- Current milestone: standalone PoC iteration 1, focused on conforming drivers, acquisition/assessment algorithms, the local display, and settings. External integrations are post-PoC.
- PoC controller: ESP32-S3-WROOM-1-N16R8 with 16 MiB flash and 8 MiB PSRAM, using ESP-IDF v6.0.2 on the owner-identified AI-S3 carrier with an ESP32-S3-DevKitC-1-compatible header pinout. The final breadboard GPIO map remains a bring-up selection.
- The station must remain locally useful without Internet, MQTT, Home Assistant, or weather data.
- Initial environmental sensors use I2C only.
- Available driver/test set: SCD41, SCD30, SPS30, SGP30, and one breakout marked/sold as BME280/BMP280. The Bosch variant must be identified by chip ID and humidity is exposed only for BME280. All available devices may be used for bring-up and tests; build profiles may later disable older/inferior alternatives. There is no production BOM.
- PoC display/input: temporary 3.5-inch 480 × 320 SPI ILI9488 module with an integrated SPI XPT2046 resistive-touch controller. Touch pins and calibration/orientation policy remain open; the later replacement display remains open.
- PoC mechanics/topology: open breadboard bench, stationary USB power, one fixed I2C bus, no hot-plug, and no multiple instances of the same sensor model.
- Initial UI hierarchy: summary attention plus dominant factor, separate CO2/PM/VOC/comfort cards, separate diagnostics, and only evaluator-produced action text. Detail remains for the UI/data round.
- MQTT, Home Assistant, web configuration, weather, network OTA distribution, battery support, and trends are non-normative post-PoC candidates in `docs/ROADMAP.md`.
- Firmware must be flashable and recoverable over USB in the PoC.

## Stable architecture decisions

- An I2C response at an address is not identification. A driver performs a safe positive probe before registration.
- The accepted sensor inventory is persisted. New, missing, or replaced devices require an explicit user-facing acceptance workflow.
- Capability, raw metric, canonical metric, derived metric, aggregator, and evaluator are separate contracts.
- Drivers declare one default priority per capability. The aggregator selects one usable canonical source globally; consumers do not select their own sources.
- Sensor compensation uses only manufacturer-supported internal measurements. Generic cross-sensor compensation is outside PoC iteration 1.
- Aggregated metrics are immutable. Evaluators append traceable outputs according to a dependency DAG.
- Units are static versioned contract metadata and are not repeated in each telemetry value.
- Evaluators own thresholds and recommendations; presentation metadata owns color, icon, formatting, and visual priority.
- The mono-repository uses statically linked, build-time-selected drivers and optional components. Runtime executable plugins are prohibited.
- There is no general local long-term environmental history. An evaluator may hold only bounded algorithm-specific state.
- Delivery starts with an ILI9488/XPT2046 hardware-confidence spike and then an SCD41 end-to-end walking skeleton, rather than completing every horizontal framework layer first.
- Project-owned application/domain code uses C++20 without exceptions or RTTI. Core contracts remain host-testable through fake clocks, buses, sensors, and deterministic inputs.
- Freshness, age, ordering, retry, timeout, and hysteresis use monotonic time. Significant diagnostics use a bounded event ring with observable overwrite count.
- The leading UI runtime is ESP-IDF `esp_lcd` plus LVGL v9; Lopaka is permitted only as optional reviewed code generation and cannot own product logic or be required for the build.
- Runtime dependencies and build inputs must be reproducibly pinned. Native ESP-IDF `idf.py` v6.0.2 is the sole canonical frontend for the first scaffold; PlatformIO is intentionally absent.
- Component dependencies belong in the owning `idf_component.yml`; resolved versions belong in the checked-in `dependencies.lock`, while `managed_components/` remains generated and ignored.

## Highest-impact unresolved decisions

- Final AI-S3 GPIO/wiring map, XPT2046 calibration/orientation, bus electrical parameters, on-board RGB pin discrepancy, and later display.
- Positive chip-ID result for the available BME280/BMP280-family breakout.
- Exact UI component versions.
- Minimum user-visible status/action model and the distinction between measurements, attention states, and recommendations.
- Capability catalog, quality states, sampling/freshness rules, canonical tie-breaking, and AQI/comfort model.
- PoC non-functional budgets, hardware test matrix, and release acceptance evidence.

## Where to look

- Normative requirements: `docs/SRS.md`
- Unresolved decisions: `docs/OPEN_QUESTIONS.md`
- Accepted decision rationale: `docs/DECISIONS.md`
- Accepted engineering constraints: `docs/ENGINEERING_BASELINE.md`
- Non-normative future candidates: `docs/ROADMAP.md`
- Consolidation findings: `docs/SRS_AUDIT.md`
- Phase order and task-packet template: `PLAN.md`
- Immediate handoff state: `STATUS.md`
- Scaffold setup, build, test, and dependency workflow: `README.md`

## Maintenance rule

Keep only facts that apply across tasks. When a user answer becomes a decision, first incorporate
it into the SRS and decision log, close or revise the corresponding question, then update this
summary in the same change.
