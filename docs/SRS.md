# Software Requirements Specification

## ESP32 Indoor Air Quality Station

| Field | Value |
|---|---|
| Version | 0.7 |
| Status | Draft — not baselined |
| Normative scope | PoC iteration 1 only |
| Current milestone | PoC iteration 1 — standalone local operation |
| Platform | AI-S3 (ESP32-S3-DevKitC-1 header compatible) / ESP32-S3-WROOM-1-N16R8 / ESP-IDF v6.0.2 |
| Hardware record | `HARDWARE_POC.md` |
| Normative language | English |

## 1. Purpose

This specification covers behavior, constraints, data contracts and acceptance tests for PoC
iteration 1 of the ESP32-S3 indoor monitor.

The station validates and normalizes local readings, selects one source for each quantity, assesses
air quality and displays the results locally.

Only this specification defines product requirements. Other documents apply only where
a requirement explicitly references them. Post-PoC candidates are preserved separately in
`ROADMAP.md` and do not apply to this release.

## 2. Product scope

### 2.1 Product goals

| ID | Requirement |
|---|---|
| PROD-001 | The product shall monitor indoor environmental conditions in residential, office, and comparable controlled indoor spaces. |
| PROD-002 | The product shall operate as a useful local monitor without an Internet connection, MQTT broker, Home Assistant instance, or weather service. |
| PROD-003 | The product shall show current conditions and sensor/device health on its local display. |
| PROD-006 | The product shall distinguish measured CO2 from estimated equivalent CO2. |
| PROD-007 | The product shall report unavailable, stale, degraded, and invalid data without presenting it as a valid current measurement. |
| PROD-008 | The local UI shall highlight the most important status. A list of equally prominent readings alone is insufficient. Recommendation/action text, if enabled, shall follow the separately baselined evaluator rules referenced by `Q-AQI-006`. |

### 2.2 Users and operating context

The reference station is an open-source personal/DIY project for technically capable home users and enthusiasts. Commercialization, serial production, certification, and regulatory or medical claims are not planned. It is not a safety instrument, certified reference instrument, occupational exposure monitor, or control system.

The codebase shall nevertheless be structured as maintainable, reusable product-quality firmware rather than a throwaway demonstration. It shall support build-time product and hardware profiles without becoming a runtime plugin platform.

### 2.3 PoC boundary

PoC iteration 1 includes:

- conforming drivers and bring-up coverage for the available I2C sensor set;
- local acquisition, validation, source selection, and evaluator algorithms;
- local presentation on the currently available temporary color display;
- settings needed to exercise the standalone device; hardware/build selections use Kconfig and a board profile, while the exact minimal runtime-settings set remains open;
- diagnostics, bounded persistent state required by enabled drivers/settings, and USB development flashing/recovery.

PoC iteration 1 does not include Wi-Fi, MQTT, Home Assistant, an HTTP/web interface, external weather, network OTA distribution, a backup battery, or local trend/history features. Candidate behavior for those capabilities is non-normative and lives in `ROADMAP.md`.

The temporary display shall be replaceable through the board/display abstraction; choosing the later preferred display is not a prerequisite for the PoC.

### 2.4 Out of scope for PoC iteration 1

- industrial, outdoor, medical, or safety-certified measurement;
- sensor interfaces other than I2C;
- Zigbee and other alternative transports;
- cloud service, MQTT broker, or home-automation server implementation;
- Wi-Fi provisioning, MQTT, Home Assistant, web configuration, external weather, and network OTA firmware distribution;
- battery/charger integration and sleep-oriented power profiles;
- unbounded or long-term environmental history on the device;
- runtime code loading, scripting, or binary plugins;
- a generic home-automation controller;
- PCB, enclosure, manufacturing, sourcing, and certification specifications;
- adaptive/user-authored dashboards unless explicitly added to the release scope.

## 3. Terminology and data entities

| Term | Definition |
|---|---|
| Device | The complete monitoring product, not an individual sensor. |
| Sensor | A physical component that measures one or more environmental quantities. |
| Driver | Sensor-specific software that identifies, initializes, reads, maintains, and diagnoses a supported sensor type. |
| Driver instance | Runtime representation of one detected physical sensor. |
| Capability | Static contract for a measurable or derived quantity, including canonical identifier, type, and unit. |
| Raw metric | A validated measurement associated with one driver instance before source selection. |
| Canonical metric | The selected device-level value for one capability. |
| Derived metric | A value calculated from canonical or other derived metrics. |
| Diagnostic metric | A value describing device/component health rather than the environment. |
| Quality | Machine-readable state describing validity, freshness, and confidence. |
| Aggregator | Component that deterministically selects a canonical source for each capability. |
| Evaluator | Component that consumes metrics and produces derived metrics or recommendations. |

## 4. System context and architecture constraints

The required logical flow is:

```text
physical sensor
  -> I2C service
  -> driver / raw metrics
  -> validation and quality evaluation
  -> aggregator / canonical metrics
  -> evaluators / derived metrics
  -> local UI
```

| ID | Requirement |
|---|---|
| ARCH-001 | Display and evaluator components shall not access sensor registers or concrete driver implementations directly. |
| ARCH-002 | Drivers shall not implement UI rendering, downstream publication, cross-sensor source selection, or product-level air-quality assessment. |
| ARCH-003 | Optional features and sensor drivers shall be selectable at build time through ESP-IDF configuration. |
| ARCH-004 | Disabling an optional component shall exclude its code and inactive registry entries from the configured firmware image where supported by the toolchain. |
| ARCH-005 | Firmware extensions shall be statically linked; the product shall not load executable modules at runtime. |
| ARCH-006 | Runtime buffers, queues, registries, and histories shall have explicit finite bounds. |
| ARCH-007 | Adding a sensor type shall require a driver, capability mapping, registry entry, build option, tests, and documentation; it shall not require sensor-specific changes to the aggregator or UI. |
| ARCH-008 | Product behavior shall not depend on an unbounded background task or unbounded dynamic allocation. |
| ARCH-009 | Core, driver framework, device/capability/metric/evaluator registries, aggregator, pipeline infrastructure, and configuration framework shall be mandatory build components. |
| ARCH-010 | Drivers, evaluators, and other optional PoC components shall be statically registered and removable from a build through ESP-IDF/Kconfig configuration. |
| ARCH-011 | The project shall use one mono-repository for firmware, components, tests, and documentation; new support shall be delivered through source changes and a firmware release, not downloadable runtime modules. |
| ARCH-012 | Deprecated drivers may remain in the repository but shall be disabled in maintained release profiles when they are no longer recommended hardware. |
| ARCH-013 | PoC code shall use the same explicit component, driver, data, and test boundaries intended for the continuing platform; hardware-specific bring-up shortcuts shall not bypass those contracts. |

## 5. Hardware and platform requirements

### 5.1 Controller and framework

| ID | Requirement |
|---|---|
| HW-001 | The PoC reference profile shall use an ESP32-S3-WROOM-1-N16R8 module on the owner-identified AI-S3 development carrier, whose header pinout is compatible with ESP32-S3-DevKitC-1. AI-S3-specific fixed connections and verified GPIO availability shall be recorded in the board profile and `HARDWARE_POC.md`. |
| HW-002 | The firmware shall pin ESP-IDF v6.0.2 and the tool versions installed by that ESP-IDF release. |
| HW-003 | The board profile shall centrally define pin assignments, bus instances, peripheral controllers, memory sizes, and hardware revision. |
| HW-004 | The firmware shall expose a stable device identifier and board/firmware version information. |
| HW-005 | The PoC reference controller profile shall provide 16 MiB Quad SPI flash and 8 MiB Octal SPI PSRAM. |

### 5.2 Sensor bus

| ID | Requirement |
|---|---|
| HW-010 | Environmental sensors in PoC iteration 1 shall communicate over I2C through one common bus service. |
| HW-011 | Application components shall not access the I2C peripheral directly. |
| HW-012 | Bus number, SDA, SCL, clock rate, and timeout shall be board-profile parameters. |
| HW-013 | The I2C service shall serialize transactions and report timeout, NACK, and bus-recovery outcomes to diagnostics. |
| HW-014 | The PoC shall use one shared I2C bus with sensors connected before power-up; runtime hot-plug, multiplexers, and per-sensor power switching are outside PoC scope. GPIOs, pull-up ownership, clock, timeout, and software bus recovery remain board-profile selections (`Q-HW-005`, `Q-HW-008`). |
| HW-015 | The PoC shall not require multiple physical instances of the same sensor model. Different supported models may coexist when their addresses and electrical requirements are compatible. |

### 5.3 Display, input, USB, and indicators

| ID | Requirement |
|---|---|
| HW-020 | The PoC shall use the available 3.5-inch 480 × 320 color TFT module with an ILI9488 display controller connected over SPI. |
| HW-021 | The display implementation shall be replaceable through explicit display/input interfaces; application screens shall not depend directly on ILI9488 commands or this module's GPIO assignments. |
| HW-022 | The PoC shall use the touch input integrated into the temporary display module for navigation and approved maintenance/configuration actions. |
| HW-023 | The PoC touch controller shall be the module-integrated XPT2046 resistive controller connected over SPI. Display orientation, raw-coordinate transformation, calibration procedure, and any persistent calibration storage shall be defined by the board/input profile (`Q-HW-014`). |
| HW-024 | USB shall provide ESP-IDF firmware flashing, serial monitoring, and a recovery path through a connector/path supported by the selected carrier (`Q-HW-011`). |
| HW-025 | An on-board RGB LED is not a required PoC product-status interface; if used during bring-up, it shall be treated as an optional debug indicator until behavior is explicitly baselined (`Q-HW-013`). |

### 5.4 Power and physical environment

| ID | Requirement |
|---|---|
| HW-030 | The baseline product shall use stationary USB power. |
| HW-033 | PoC development shall use an open breadboard/bench assembly. Enclosure airflow, thermal isolation, and assembled-product accuracy are later validation concerns (`Q-SENS-012`, `Q-SENS-013`). |
| HW-034 | PoC operation is limited to ordinary controlled indoor development conditions and the published operating limits of every enabled module; no separate product environmental rating is claimed. |

## 6. Initial sensor support

### 6.1 Driver support matrix

“Supported” means that the firmware distribution contains a conforming driver. It does not mean that every build profile or physical station contains the sensor.

| Sensor | Interface | Required capabilities | Initial status |
|---|---|---|---|
| Sensirion SCD41 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Supported driver |
| Sensirion SCD30 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Supported driver |
| Sensirion SPS30 | I2C | PM mass concentrations; exact capability set TBD (`Q-SENS-003`) | Supported driver |
| Bosch BME280 | I2C | `temperature`, `relative_humidity`, `atmospheric_pressure` | Supported Bosch-family variant |
| Bosch BMP280 | I2C | `temperature`, `atmospheric_pressure` | Supported Bosch-family variant |
| Sensirion SGP30 | I2C | TVOC and equivalent CO2; canonical IDs TBD (`Q-SENS-004`) | Supported driver |
| Sensirion SHT45 | I2C | — | Excluded from PoC iteration 1 |
| Sensirion SVM41 | I2C | — | Excluded from PoC iteration 1 |

The available bring-up hardware consists of SCD41, SCD30, SPS30, SGP30, and one breakout sold/marked as BME280/BMP280. The Bosch chip variant shall be established by a positive chip-ID probe rather than the breakout silkscreen or photo. PoC development may use the entire set to exercise discovery, competing sources, and alternative drivers. There is no production BOM. Maintained profiles shall be able to enable accessible sensor alternatives and disable older or lower-quality drivers without removing them from the source tree. SCD30 and SCD41 are alternative true-CO2 implementations, although both may be present on a development/test topology.

### 6.2 Discovery and identity

| ID | Requirement |
|---|---|
| DISC-001 | At startup, the firmware shall probe only configured I2C buses and supported addresses using device-safe identification operations. |
| DISC-002 | A driver shall be instantiated only after its matching procedure positively identifies a supported device. |
| DISC-003 | An unknown or unsupported I2C device shall be reported in diagnostics and otherwise ignored. |
| DISC-004 | Discovery failure for one sensor shall not prevent independent sensors from starting. |
| DISC-005 | The runtime inventory shall record driver type, bus, address, operational state, and all manufacturer/model/serial/firmware fields available from the device. |
| DISC-006 | A persistent association shall use a manufacturer serial number when available and an explicitly documented fallback identity otherwise. |
| DISC-007 | The firmware shall detect removal, communication loss, reappearance, and replacement of configured sensors during operation or controlled rediscovery. |
| DISC-008 | The PoC driver/discovery contracts shall not require multiple instances of the same sensor model. A future profile may enable them only when its hardware topology and identity rules make every instance individually addressable. |
| DISC-009 | Startup discovery shall compare the found inventory with the last explicitly accepted inventory and classify missing, new, and replaced devices. |
| DISC-010 | A new or replacement device shall not silently become part of the accepted hardware profile; the user shall be shown the mismatch and shall explicitly accept or rescan it through the defined workflow (`Q-SENS-015`). |

### 6.3 Driver contract

| ID | Requirement |
|---|---|
| DRV-001 | Every driver shall expose identification, initialization, capability enumeration, measurement acquisition, state, diagnostics, and shutdown behavior through the common driver interface. |
| DRV-002 | Driver states shall include at least detected, initializing, operational, degraded, failed, and unavailable, with defined transitions. |
| DRV-003 | A driver shall validate device responses before emitting a raw metric. |
| DRV-004 | A raw metric shall identify its driver instance and acquisition time. |
| DRV-005 | Manufacturer-specific calibration, compensation, cleaning, and reset operations shall be exposed as typed maintenance operations only when supported by that device. |
| DRV-006 | Destructive or disruptive maintenance operations shall require authorization and confirmation appropriate to the interface (`Q-SENS-009`). |
| DRV-007 | Drivers shall implement bounded retry/backoff behavior and shall not block unrelated acquisition indefinitely. |
| DRV-008 | Each supported driver shall define warm-up, measurement-ready, polling, stale-data, recovery, and maintenance timing based on its device specification (`Q-SENS-005` through `Q-SENS-008`). |
| DRV-009 | Equivalent CO2 from SGP30 shall never be published under the canonical true-CO2 identifier. |
| DRV-010 | Internal temperature/humidity readings used primarily for sensor compensation shall remain identifiable by source and shall not automatically outrank an agreed dedicated ambient sensor. |
| DRV-011 | In PoC iteration 1, a driver shall use only its own manufacturer-supported internal measurements for sensor compensation; generic cross-driver compensation is outside scope. |
| DRV-012 | The Bosch environmental driver shall distinguish BME280 from BMP280 by a positive device identifier and shall not emit `relative_humidity` for a BMP280. |

## 7. Measurement and data model

### 7.1 Capability registry

| ID | Requirement |
|---|---|
| DATA-001 | Every measurable or derived quantity shall have one unique canonical capability ID. |
| DATA-002 | The capability registry shall define value type, canonical unit, valid range or validation rule, freshness rule, and presentation metadata for each capability. |
| DATA-003 | Canonical units and conversions shall be applied before aggregation. |
| DATA-004 | Capability IDs and their meanings shall be versioned data-contract elements. |
| DATA-005 | The initial capability catalog, identifiers, and units shall be baselined before driver implementation is accepted (`Q-DATA-001`). |

### 7.2 Metric contract

| ID | Requirement |
|---|---|
| DATA-010 | Every runtime metric shall contain capability ID, typed value, acquisition/evaluation timestamp, quality state, and source/provenance sufficient for diagnostics. |
| DATA-011 | Units shall be defined by the versioned capability/metric contract using conventional EU/Russian units and shall not be repeated in each runtime metric value. |
| DATA-012 | Raw, canonical, derived, and diagnostic metrics shall remain distinguishable. |
| DATA-013 | Quality shall represent at least valid, degraded, stale, invalid, and unavailable states, with exact transitions and confidence representation TBD (`Q-DATA-002`). |
| DATA-014 | A consumer shall be able to determine the age of a current metric. |
| DATA-015 | Invalid or expired inputs shall not silently produce a valid derived result. |
| DATA-016 | Buffer sizes and the lifetime of raw/previous values shall be bounded and documented. |
| DATA-017 | Acquisition ordering, metric age, freshness, timeout, retry, and hysteresis shall use monotonic time. Optional wall-clock metadata shall remain separate and shall not change monotonic age when the wall clock is synchronized or corrected. |

### 7.3 Scheduling and acquisition

| ID | Requirement |
|---|---|
| MEAS-001 | The measurement scheduler shall honor driver-specific minimum intervals, warm-up, and readiness constraints. |
| MEAS-002 | One slow or failed sensor shall not indefinitely delay unrelated sensors. |
| MEAS-003 | Scheduling and I2C access shall be deterministic for the configured sensor set. |
| MEAS-004 | Poll intervals, publication intervals, and UI refresh intervals shall be independently configurable within safe bounds. |
| MEAS-005 | Deadline, jitter, and end-to-end freshness targets are TBD (`Q-NFR-002` through `Q-NFR-004`). |

### 7.4 Aggregation and source selection

| ID | Requirement |
|---|---|
| AGG-001 | The aggregator shall group raw metrics by canonical capability ID. |
| AGG-002 | For each available capability, the aggregator shall select at most one current canonical value. |
| AGG-003 | Each driver shall declare one default priority per provided capability; among valid, fresh, operational sources, the aggregator shall select the source with the highest priority. Tie-breaking and failback timing remain TBD (`Q-DATA-003`). |
| AGG-004 | The aggregator shall not contain hard-coded branches for individual sensor models. |
| AGG-005 | The canonical metric shall retain provenance identifying the selected source. |
| AGG-006 | When the selected source becomes unusable, the aggregator shall switch to the next eligible source and emit a source-change diagnostic/event. |
| AGG-007 | Automatic averaging, voting, or fusion of several sensors is outside PoC iteration 1 unless added by the answer to `Q-DATA-004`. |

### 7.5 Evaluators and assessments

| ID | Requirement |
|---|---|
| EVAL-001 | An evaluator shall declare required inputs, optional inputs, produced metrics, and trigger conditions. |
| EVAL-002 | Evaluators shall consume canonical or derived metrics and shall not read sensors directly. |
| EVAL-003 | Evaluator execution order shall follow declared dependencies; cycles and duplicate output ownership shall be rejected during pipeline construction. |
| EVAL-004 | Missing, stale, or degraded inputs shall result in documented reduced-confidence, unavailable, or partial output behavior. |
| EVAL-005 | Assessment output shall expose the contributing metric(s) and reason; an unexplained aggregate score alone is insufficient. |
| EVAL-006 | Thresholds, hysteresis, and recommendation rules shall be versioned configuration/data-contract elements. |
| EVAL-008 | An evaluator shall create new metrics and shall not modify or delete canonical or previously derived metrics. |
| EVAL-009 | An evaluator may retain only explicitly bounded state required for its own algorithm, such as a previous value or short sliding window; the core shall not provide a general environmental-history store. |
| EVAL-010 | The evaluator dependency graph shall be built and validated during startup or an explicit pipeline rebuild, then reused during measurement processing without repeated graph construction. |

### 7.6 Air-quality model

| ID | Requirement |
|---|---|
| AQI-001 | PoC iteration 1 shall provide separate assessments for each agreed pollutant or comfort quantity. |
| AQI-002 | If an overall air-quality class or score is provided, its standard/formula, thresholds, averaging window, units, missing-input policy, and regional profile shall be documented and testable (`Q-AQI-001` through `Q-AQI-006`). |
| AQI-003 | A displayed or published overall assessment shall identify the dominant adverse factor when determinable. |
| AQI-004 | Measurement quality and freshness shall propagate into assessment quality. |
| AQI-005 | If recommendation text is enabled, it shall be derived from explicit evaluator results; presentation components shall not invent environmental rules. |

## 8. Local user interface

| ID | Requirement |
|---|---|
| UI-001 | The main screen shall show the highest-priority current environmental status and enough metric context to explain it. |
| UI-002 | The UI shall provide access to current measurements, data age/quality, device health, and approved settings/maintenance actions. |
| UI-003 | PoC iteration 1 shall use predefined layouts. |
| UI-004 | Stale, degraded, invalid, unavailable, and sensor-error states shall be visually distinguishable from valid readings. |
| UI-005 | UI formatting shall use the metric registry/presentation metadata and shall not apply independent measurement conversions or assessment rules. |
| UI-006 | Touch actions that change configuration or start disruptive maintenance shall provide feedback and require confirmation where defined. |
| UI-008 | Display rendering shall not block acquisition or watchdog servicing beyond the agreed limit. |
| UI-009 | Screen list, navigation, resolution-specific layouts, brightness, timeout, and accessibility requirements are TBD (`Q-UI-001` through `Q-UI-004` and `Q-UI-006` through `Q-UI-008`). Runtime localization is post-PoC. |
| UI-010 | The initial UI language shall be English and shall prefer familiar pictograms and compact status cues over explanatory text where meaning remains unambiguous. |
| UI-011 | The UI shall map evaluator-produced status/severity metrics to presentation metadata; it shall not calculate environmental thresholds or recommendations. |
| UI-013 | The PoC main screen shall show a compact overall attention state, a dominant adverse factor when determinable, and separate available-domain cards for CO2, particulate matter, VOC, and comfort. |
| UI-014 | Environmental attention and sensor/data health shall remain distinguishable; a failed or unavailable sensor shall not be presented as poor air quality. |
| UI-015 | Raw competing measurements and detailed diagnostics shall be available outside the main screen. An action card, if present, shall identify its triggering evaluator result. |

## 9. Configuration and persistence

### 9.1 Configuration

| ID | Requirement |
|---|---|
| CFG-001 | Effective configuration precedence shall be runtime stored values, then board/product profile defaults, then firmware defaults. |
| CFG-002 | Every setting shall define type, allowed range/values, default, mutability, sensitivity, and whether restart is required. |
| CFG-003 | Invalid stored configuration shall be reported and shall fall back to a documented safe value or recovery mode. |
| CFG-004 | Multi-setting updates that must remain consistent shall be validated and applied transactionally. |
| CFG-005 | The persisted schema shall be versioned and shall define migration and incompatible-version behavior. |
| CFG-006 | Factory reset scope, physical/remote trigger, confirmation, and preservation rules are TBD (`Q-CFG-001`). |

### 9.2 Persistent state

| ID | Requirement |
|---|---|
| STORE-001 | Persistent storage shall support configuration, device identity/associations, calibration/baseline data required by drivers, and bounded crash/diagnostic state. |
| STORE-002 | Critical updates shall be power-loss tolerant and shall detect corrupted or incompatible records. |
| STORE-003 | Write frequency and retained volume shall be bounded to protect flash endurance. |
| STORE-004 | Long-term environmental measurement history shall not be stored in PoC iteration 1. |
| STORE-005 | The core shall not maintain a shared short-term history. State required for a trend or smoothing algorithm shall belong to that evaluator, be bounded, and follow `Q-STORE-001`. |
| STORE-006 | Storage usage, migration result, corruption, and write failures shall be available to diagnostics. |

## 10. Lifecycle, recovery, and maintenance

### 10.1 Startup

The logical initialization order is:

1. ESP-IDF and platform services;
2. logging and crash/reset reason capture;
3. persistent storage and configuration;
4. registries and common services;
5. board peripherals and I2C;
6. sensor discovery and driver initialization;
7. processing pipeline validation;
8. local UI.

| ID | Requirement |
|---|---|
| LIFE-001 | Startup shall be deterministic for the same hardware and configuration. |
| LIFE-002 | Failure of a nonessential sensor or optional component shall result in degraded operation rather than a reboot loop. |
| LIFE-003 | The device shall expose startup progress and the cause of recovery/degraded mode. |
| LIFE-004 | Unexpected reset reason shall be retained and reported after reboot. |
| LIFE-005 | Startup and service-ready deadlines are TBD (`Q-NFR-001`). |
| LIFE-006 | The pipeline shall be constructed after discovery during startup and rebuilt only after an explicit hardware rescan or a configuration change that affects component availability/dependencies. |

### 10.2 Runtime recovery

| ID | Requirement |
|---|---|
| REC-001 | Sensor, I2C, storage, UI, and any enabled optional-component failures shall have bounded retry or recovery policies. |
| REC-002 | Repeated recovery shall use backoff or a bounded attempt rate and shall expose counters and last failure. |
| REC-003 | A watchdog shall detect loss of critical scheduling/progress and record enough context to diagnose a reset. |
| REC-004 | Recovery of one component shall not discard unrelated valid configuration or state. |
| REC-005 | Manual restart and factory reset shall be distinct operations. |

### 10.3 Calibration and maintenance

| ID | Requirement |
|---|---|
| MAINT-001 | Maintenance operations shall be routed to the owning driver or subsystem and shall report accepted, running, succeeded, failed, and unavailable outcomes as applicable. |
| MAINT-002 | The system shall prevent incompatible acquisition and maintenance operations from running concurrently. |
| MAINT-003 | Calibration/baseline values and timestamps required for interpretation shall survive restart. |
| MAINT-004 | Permissions, confirmation, prerequisites, timeout, and rollback for each initial maintenance operation are TBD (`Q-SENS-009` through `Q-SENS-011`). |

## 11. Security and privacy

The PoC has no network-facing interface. These local input and development safeguards apply to the PoC; future network/update hardening candidates live in `ROADMAP.md`.

| ID | Requirement |
|---|---|
| SEC-001 | Data received from peripherals and any developer/user input shall be length-bounded where applicable and validated before use. |

## 12. Diagnostics and logging

| ID | Requirement |
|---|---|
| DIAG-001 | Diagnostics shall expose firmware/build identity, reset reason, uptime, memory/resource status, storage status, current configuration version, and health of each enabled subsystem. |
| DIAG-002 | Every detected sensor shall expose identity, state, last successful measurement time, last error, retry count, and maintenance state where applicable. |
| DIAG-004 | Logs shall include timestamp or monotonic time, severity, component, message/event ID, and bounded structured context. |
| DIAG-005 | Log levels and sinks shall be build/runtime configurable within the production security policy. |
| DIAG-006 | In-memory and persistent logs/event records shall be bounded and shall define overflow/rotation behavior. |
| DIAG-007 | Sensitive values shall be redacted before logging or diagnostic publication. |
| DIAG-008 | Diagnostic collection and publishing shall not block acquisition beyond the agreed timing budget. |
| DIAG-009 | Development/debug builds may expose raw competing measurements through the local serial log; the ordinary user UI shall not become an unbounded raw-data publishing channel. |
| DIAG-010 | The PoC shall maintain a bounded in-memory ring of significant lifecycle, inventory, source-selection, maintenance, and recovery events. Overflow shall replace the oldest event and increment an observable overwrite counter. |

## 13. Non-functional requirements

| ID | Requirement |
|---|---|
| NFR-001 | All queues, retry loops, buffers, histories, and persistent logs shall have configured finite limits. |
| NFR-003 | A single failed sensor shall not invalidate independent metrics from healthy sensors. |
| NFR-004 | Production builds shall report resource exhaustion and shall avoid silent data corruption or unbounded degradation. |
| NFR-005 | Steady-state RAM, flash, task count/stack, CPU, startup time, acquisition latency, and UI latency budgets are TBD (`Q-NFR-001` through `Q-NFR-006`). |
| NFR-006 | Measurement accuracy, repeatability, warm-up, and assembled-product thermal-impact targets are TBD per capability and product variant (`Q-SENS-012` through `Q-SENS-014`). |
| NFR-007 | Required unattended runtime, recovery success rate, and acceptable data-loss window are TBD (`Q-NFR-008` through `Q-NFR-010`). |

## 14. Verification and acceptance

| ID | Requirement |
|---|---|
| TEST-001 | Every mandatory requirement shall have at least one identified verification method: inspection, analysis, automated test, hardware test, or demonstration. |
| TEST-002 | Pure data-model, aggregation, evaluator, configuration-validation, serialization, and migration logic shall have automated unit tests. |
| TEST-003 | Each supported sensor driver shall have tests for matching, initialization, normal measurement, invalid response, timeout, disappearance, recovery, and capability mapping. |
| TEST-004 | Hardware-in-the-loop acceptance shall use the baselined controller, display/touch, power subsystem, and reference sensor assembly. |
| TEST-008 | Release acceptance thresholds, required test environments, supported hardware revisions, and CI gates are TBD (`Q-TEST-001` through `Q-TEST-005`). |
| TEST-009 | Every driver shall be testable without physical hardware through a mock or simulated I2C service. |
| TEST-010 | Evaluators shall be deterministic for the same ordered inputs, configuration, time basis, and retained evaluator state. |
| TEST-011 | Capability, metric, quality, aggregation, evaluator, and policy components shall have host tests that do not require physical hardware or production ESP-IDF peripheral services. |
| TEST-012 | Before the PoC display buffer strategy is accepted, a target-hardware spike shall record memory use, transfer/render latency, and observed behavior for full-frame, strip-buffer, and dirty-region approaches applicable to the ILI9488 module. |

## 15. Release baseline and traceability

This draft cannot be baselined until all P0 questions applicable to PoC iteration 1 are answered and the resulting decisions are incorporated here. `ROADMAP.md` does not block the PoC baseline.

Requirements shall not reuse an existing ID. Changed semantics require either an explicit revision record or a new ID. Deleted requirements remain reserved in document history.

Before release, a traceability matrix shall map each mandatory requirement to:

- product variant and release;
- implementation component;
- verification method and test identifier;
- result/evidence;
- unresolved waiver, if any.
