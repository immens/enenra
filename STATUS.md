# Project status

Last updated: 2026-08-18

Stage: requirements baseline

Active item: `REQ-ROUND-03`

## Current focus

Confirm sensor outputs and lifecycle behavior, capability/quality contracts, canonical-source handling, and the first testable attention/comfort model. Resolve the canonical build frontend before Phase 1.

## Completed

- Consolidated the original 105-file draft into `docs/SRS.md` v0.3 with stable requirement IDs.
- Initially separated 125 unresolved decisions into `docs/OPEN_QUESTIONS.md`; after limiting the normative baseline to PoC, 58 remain active, 17 are recorded as closed, and post-PoC questions are preserved in `docs/ROADMAP.md`.
- Recovered and recorded 35 accepted decisions in `docs/DECISIONS.md`.
- Added the repository-level agent contract, durable memory, phase plan, and handoff status.
- Confirmed an open-source personal/DIY project for home enthusiasts with no commercial, serial-production, certification, or medical/regulatory goal.
- Limited SRS v0.7 to high-quality standalone drivers, algorithms, local display, settings, diagnostics, and USB recovery; external integrations and optional features are non-normative roadmap candidates.
- Confirmed the physical test matrix as SCD41, SCD30, SPS30, SGP30, and a BME280/BMP280-family breakout. The Bosch variant must be identified by chip ID and exposes humidity only when identified as BME280.
- Accepted the initial summary/domain-card UI hierarchy while leaving thresholds and action rules for the data/evaluator round.
- Fixed the PoC reference to ESP32-S3-WROOM-1-N16R8 and ESP-IDF v6.0.2.
- Fixed the temporary display/input to a 3.5-inch 480 × 320 SPI ILI9488 module with an integrated XPT2046 resistive-touch controller; calibration/orientation remains a bring-up selection.
- Fixed one non-hot-plug I2C bus, no same-model duplicate requirement, and an open breadboard/bench assembly.
- Accepted walking-skeleton delivery: first an ILI9488/XPT2046 hardware-confidence spike, then an SCD41 end-to-end slice before broad horizontal framework expansion.
- Accepted a host-testable C++20 core without exceptions/RTTI, monotonic internal time, bounded diagnostic events/runtime structures, reproducibly pinned dependencies, and an established GUI stack instead of a custom one.
- Recorded `esp_lcd` plus LVGL v9 as the leading UI runtime and Lopaka as optional reviewed authoring/code generation only.

## Blocked or not yet available

- The SRS is not baselined; implementation-critical P0 questions remain open.
- Carrier GPIO map, I2C electrical/timing parameters, XPT2046 pin/calibration details, and USB connector/path are not yet recorded.
- The fitted Bosch die on the BME280/BMP280-family breakout has not yet been read by chip ID.
- The canonical build frontend is unresolved (`Q-TOOL-001`). Native `idf.py` is recommended for the first scaffold because it directly matches the accepted ESP-IDF v6.0.2 pin; the stable PlatformIO platform evaluated on 2026-08-18 mapped to ESP-IDF v6.0.0.
- Capability/metric catalog, sampling and quality semantics, and AQI/comfort model are incomplete.
- No firmware scaffold, build/test commands, CI, or real-hardware acceptance matrix exists yet.

## Next actions

1. Resolve `Q-TOOL-001`: accept native ESP-IDF `idf.py` as canonical or define the exact equivalence evidence required before PlatformIO can replace it.
2. Collect the project owner's sensor/data answers for `REQ-ROUND-03`.
3. Build the versioned capability table and per-driver timing/quality profiles from datasheets and accepted product choices.
4. Define testable attention states without inventing an unsupported universal indoor AQI or health claims.
5. After sufficient P0 closure, baseline the PoC subset and decompose Phase 1 into local-model task packets.

## Validation record

- Documentation-only repository state inspected on 2026-08-18.
- No build or automated test command is available yet.
- Documentation consistency checks for this change: active/closed question counts, requirement/decision ID uniqueness, SRS question references, Markdown links/paths, `git diff --check`, and working-tree diff review.
