# PoC engineering baseline

Status: accepted implementation baseline

Last updated: 2026-08-18

These constraints apply when implementation starts. The SRS defines product behavior.

## Delivery strategy

- Keep the normative SRS limited to PoC iteration 1. Post-PoC candidates and questions live in `ROADMAP.md`.
- Build the product through walking skeletons rather than completing every horizontal framework layer before hardware feedback.
- The first two implementation slices after the repository scaffold are:
  1. an ILI9488/XPT2046 confidence spike covering initialization, orientation, calibration, touch events, buffer strategies, and measured rendering behavior;
  2. an SCD41 end-to-end slice covering positive probe, acquisition, raw/canonical metric flow, a minimal evaluator result, diagnostics, and local presentation.
- Extract or generalize abstractions only when the current slice demonstrates the need; preserve the SRS architecture boundaries throughout.

## Language and runtime policy

- Project-owned application and domain components use C++20.
- ESP-IDF and third-party C APIs are consumed behind narrow adapters and RAII ownership where ownership is non-trivial.
- C++ exceptions and RTTI remain disabled.
- Expected runtime failures use explicit typed status/result values. Assertions are reserved for violated internal invariants.
- Steady-state queues, registries, histories, event logs, and retry state are bounded. Uncontrolled allocation in recurring real-time paths is prohibited.
- A generic runtime plugin or event-bus framework shall not be introduced merely to anticipate future features; any such addition needs a concrete task and decision.

## Host-testable core

- Capability, metric, quality, aggregation, evaluator, and policy logic shall not expose FreeRTOS handles or ESP-IDF peripheral types in their public contracts.
- Time, sensor acquisition, storage, and event delivery are injected through narrow interfaces or test seams.
- Host tests use fake clocks, fake buses/sensors, deterministic ordered input sequences, and table-driven expected outputs.
- Hardware tests cover peripheral adapters and behavior that cannot be represented faithfully on the host.

Run core host tests with CMake and CTest. See `AGENTS.md` and `README.md` for commands.
Add pytest device tests once the hardware checks have defined inputs and expected results.

## Time model

- Metric acquisition ordering, age, freshness, timeout, retry, and hysteresis use monotonic time.
- Optional wall-clock/UTC metadata is separate and shall not alter monotonic age when time synchronization corrects the clock.
- A metric may be locally useful before wall-clock synchronization.

## Diagnostics

- The PoC includes a bounded in-memory event ring for significant lifecycle and recovery events, not measurement history.
- Event records include monotonic time, event ID, component/source identity, severity, and bounded typed context.
- The ring has an explicit compile-time/profile capacity, overwrites the oldest record on overflow, and increments an observable dropped/overwritten counter.

## Display and UI

- Do not implement a custom widget/event/rendering framework.
- The leading runtime stack is ESP-IDF `esp_lcd` plus LVGL v9 behind project-owned display/input/screen-model boundaries. Final component versions require the hardware confidence spike.
- The XPT2046 implementation remains behind the project input adapter even if a registry component is reused.
- The display spike shall compare full-frame, strip-buffer, and dirty-region behavior on the actual 480 × 320 SPI module before a buffer policy is accepted.
- Lopaka may be used as an optional LVGL authoring/code-generation aid. Generated code is reviewed and checked in like handwritten code, contains no product/evaluator logic, and is not required to build the firmware. The original Lopaka design source shall be checked in if it becomes part of the maintained workflow.

## Dependencies and reproducibility

- ESP-IDF remains pinned to v6.0.2 unless a later explicit decision changes it.
- Every third-party runtime dependency is pinned through an ESP-IDF component manifest and resolved lock file or by an equally reproducible reviewed source pin.
- Prefer a sensor manufacturer's maintained protocol driver or reference implementation when it fits ESP-IDF. A convenience wrapper is accepted only after reviewing its protocol coverage, blocking behavior, allocation model, error reporting, license, maintenance state, and testability.
- Third-party sensor/display types shall not leak into core data or driver contracts. Project adapters own identification, lifecycle, capability mapping, quality semantics, and diagnostics even when a library performs wire-level transactions.
- Generated dependency directories are not edited and are not committed; lock files are committed when they contain no machine-local paths.
- The repository provides one verified EIM bootstrap path and exact target-build, host-test,
  formatting, and static-analysis commands. Add hardware test commands when the first hardware test
  is defined.

## Canonical build frontend

Native ESP-IDF `idf.py` v6.0.2 is the sole canonical build/test frontend (`DEC-036`). PlatformIO is intentionally absent from the first scaffold.

The decision used evidence checked on 2026-08-18:

- native `idf.py` directly supports the pinned ESP-IDF v6.0.2 toolchain and component manager;
- PlatformIO is a viable ESP-IDF frontend, but the current stable `platform-espressif32` v7.0.0 release declares ESP-IDF v6.0.0 rather than v6.0.2;
- overriding PlatformIO framework/tool packages would add a second compatibility surface that must demonstrate identical configuration, component resolution, host tests, target builds, flashing, monitoring, and CI results.

A later proposal to add PlatformIO must be a separate decision and demonstrate that it consumes the same pinned project without introducing a second configuration or dependency graph.

## Evaluation references

- [ESP-IDF host applications](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-guides/host-apps.html)
- [ESP-IDF pytest guide](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/contribute/esp-idf-tests-with-pytest.html)
- [ESP-IDF LCD API](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/lcd/index.html)
- [Espressif LVGL port component](https://components.espressif.com/components/espressif/esp_lvgl_port)
- [ESP-IDF build-system and dependency-lock behavior](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/build-system.html)
- [PlatformIO ESP-IDF framework mapping](https://docs.platformio.org/en/latest/frameworks/espidf.html)
- [PlatformIO Espressif32 releases](https://github.com/platformio/platform-espressif32/releases)
- [Lopaka supported platforms and LVGL status](https://lopaka.app/pages/docs/platforms)
