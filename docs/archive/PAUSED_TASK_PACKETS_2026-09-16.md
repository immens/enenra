# Paused tasks (2026-09-16)

See `PLAN.md` and `STATUS.md` for current work, `docs/SRS.md` and `docs/DECISIONS.md` for requirements and decisions.

## BME280-NOT-READY-01 — observation pending

- Requirements: `BOSCH-003`, `BOSCH-007`, `DIAG-008`, `DIAG-019`, `TEST-003`. The soldered bus removed other observed sensor faults, but Bosch raw-unavailable events recurred; root cause is not yet established.
- Component assessment: the already reviewed Bosch SensorAPI 3.5.1 / `c90d419492e26dd95586598a794e65eb2760753a` provides register reads and raw-frame parsing, not a station-owned first-fault latch. Adapt its register semantics; keep this tiny, existing-driver diagnostic extension project-owned. No reusable ESP-IDF facility or new dependency is involved.
- Capture the first raw-unavailable frame before recovery: P/T/H raw fields, unavailable-field mask, elapsed conversion time, and one bounded read of contiguous `0xF2`–`0xF4` with native I/O result. Preserve the original acquisition error and subsequent lifecycle policy. No recurring read, task, flash write, or environmental metric.
- Expose the fixed volatile capture through the common station diagnostic snapshot, `/api/station`, and the existing Web Diagnostics sensor row. Null means not observed this boot. After a reboot the latch clears.
- Verified: host normal/sanitized tests, Web assets, full gate, ordinary flash without NVS erase, ELF identity, empty boot latch, and desktop/mobile ordinary Web layout. Await spontaneous evidence on external power; the conditional fault row and captive view were not exercised physically.

## FINAL-DISPLAY-UI-01(paused)

- Purpose: make the verified portrait 320x480 hardware the primary local presentation without moving UI state into `StationModel` or controller/GPIO details into screens.
- Requirements: `ARCH-017`, `ARCH-020`, `ARCH-021`, `ARCH-028`, `HW-020`--`HW-023`, `UI-009`--`UI-019`, `UI-021`--`UI-024`, `UI-026`--`UI-033`, `TEST-026`, `NFR-009`, `NFR-014`.
- Boundaries: exact layout/artwork/settings remain `Q-UI-001`/`003`/`006`; measured RAM/PSRAM placement remains `Q-HW-002`. Runtime selection does not resolve them.
- Component gate (`DEC-184`): use pinned `esp_lvgl_port` 2.9.0/LVGL 9.5.0 adapters and stock widgets/assets. Adapt SDL/touch; reject allocating/fatal-I2C `lvgl_port_add_touch()`, browser/custom UI, and LVGL Pro. Use exact Waveshare mode-3, D/C, panel/gamma values; validate at 20 then 40 MHz.
- Slice 1 — verified: the exact SDL fixture and target share `DisplayUi`; physical rendering, RGB565 wire order, touch, CPU1 placement, bounded PSRAM/stack, and absent-card behavior pass. Cleaned vendor init, direct touch, and 40 MHz SPI pass physically. A dark-tone band reproduced outside LVGL is panel-uniformity evidence.
- Slice 2 — implemented, validation active: render the unbranded four-group main summary from coalesced complete `StationModel` generations and the latest 36 existing history buckets. Simulator fixtures cover valid, warm-up, degraded, stale, unavailable, fallback, and device-fault states.
- Later: detail, diagnostics, maintenance, brightness/night mode, and navigation are separate changes.
- Validate with focused simulator/tests, deterministic assets, narrow target build, `./tools/check.sh full`, resource evidence, and physical `TEST-026`. Do not flash during task definition.
