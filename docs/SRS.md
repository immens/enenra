# Software Requirements Specification

## ESP32 Indoor Air Quality Station

| Field | Value |
|---|---|
| Version | 0.32 |
| Status | Draft — not baselined |
| Normative scope | PoC iteration 1 only |
| Current milestone | PoC iteration 1 — sensor-first headless bring-up |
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
| PROD-008 | The local UI shall highlight the most important status. A list of equally prominent readings alone is insufficient. Recommendation and action text shall come from the versioned evaluator profile in section 7.6. The presentation layer shall not generate it. |
| PROD-009 | Loss or failure of a previously accepted sensor shall remain a user-visible device-health fault even when a lower-priority sensor can continue supplying the affected environmental quantity. |
| PROD-010 | Project documentation distributed with source or firmware shall state prominently that the station is an experimental, non-certified DIY informational monitor and shall not be relied upon as a safety, medical, occupational, emergency, regulatory-compliance, or automatic-control instrument. Any product information/about surface implemented for the PoC shall expose a concise equivalent notice or a direct reference to the complete notice. |

### 2.2 Users and operating context

The reference station is a personal/DIY project for technically capable home users and enthusiasts,
intended for eventual open-source publication. Commercialization, serial production, certification, and
regulatory or medical claims are not planned. It is not a safety instrument, certified reference
instrument, occupational exposure monitor, emergency-warning system, or control system. Its measurements,
assessments, and actions are informational and shall not be the sole basis for decisions affecting health,
safety, people, or property. The [project license](../README.md#license) permits commercial use.
The [safety and use disclaimer](../DISCLAIMER.md) applies to the experimental station.

The codebase shall nevertheless be structured as maintainable, reusable product-quality firmware rather than a throwaway demonstration. It shall support build-time product and hardware profiles without becoming a runtime plugin platform.

### 2.3 PoC boundary

PoC iteration 1 includes:

- conforming drivers and bring-up coverage for the available I2C sensor set;
- local acquisition, validation, source selection, and evaluator algorithms;
- local presentation through a display/input profile selected after the sensor pipeline is operational; bounded serial diagnostics are the temporary bring-up surface;
- settings needed to exercise the standalone device; hardware/build selections use Kconfig and a board profile, while the exact minimal runtime-settings set remains open;
- diagnostics, bounded persistent state required by enabled drivers/settings, and USB development flashing/recovery.

PoC iteration 1 does not include Wi-Fi, MQTT, Home Assistant, an HTTP/web interface, external weather, network OTA distribution, a backup battery, or local trend/history features. Candidate behavior for those capabilities is non-normative and lives in `ROADMAP.md`.

Sensor-driver and pipeline work shall not depend on a selected display or touch controller. A later display/input choice shall remain replaceable through project-owned interfaces.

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
| Driver provider | Statically registered factory/matcher that safely identifies a supported device endpoint and creates its runtime driver instance. |
| Driver instance | Runtime representation of one detected physical sensor. |
| Accepted inventory | Persisted set of physical sensors explicitly accepted for the device and used as the expected hardware set during later startup reconciliation. |
| Capability | Static contract for a measurable or derived quantity, including canonical identifier, type, and unit. |
| Source capability descriptor | Immutable contract joining one driver source to one capability, including source-specific validation, freshness, evidence reference, and fixed selection priority. |
| Source priority | Unsigned fixed build-time preference compared only between sources of the same capability; a larger value is preferred. |
| Driver input | A canonical or derived metric supplied by common orchestration to a driver for a declared manufacturer-supported compensation or calibration purpose. It is not a direct driver-to-driver connection. |
| Driver input descriptor | Immutable source-independent declaration of an input capability, its purpose, requiredness, accepted quality/domain, freshness bound, and minimum application interval. |
| Raw metric | A validated measurement associated with one driver instance before source selection. |
| Canonical metric | The selected device-level value for one capability. |
| Derived metric | A value calculated from canonical or other derived metrics. |
| Diagnostic metric | A value describing device/component health rather than the environment. |
| Quality | Machine-readable state describing whether a metric is valid, usable with a caveat, stale, invalid, or unavailable. |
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
  -> presentation adapters

canonical or derived metric
  -> bounded driver-input orchestration
  -> manufacturer-supported runtime compensation input
```

| ID | Requirement |
|---|---|
| ARCH-001 | Display and evaluator components shall not access sensor registers or concrete driver implementations directly. |
| ARCH-002 | Drivers shall not implement UI rendering, downstream publication, cross-sensor source selection, or product-level air-quality assessment. |
| ARCH-003 | Optional features and sensor drivers shall be selectable at build time through ESP-IDF configuration. |
| ARCH-004 | Disabling an optional component shall exclude its code and inactive registry entries from the configured firmware image where supported by the toolchain. |
| ARCH-005 | Firmware extensions shall be statically linked; the product shall not load executable modules at runtime. |
| ARCH-006 | Runtime buffers, queues, registries, and histories shall have explicit finite bounds. |
| ARCH-007 | Adding a sensor type shall require a driver provider, runtime driver, capability mapping, registry entry, build option, tests, and documentation; it shall not require sensor-specific changes to discovery orchestration, the scheduler, aggregator, evaluators, or UI. |
| ARCH-008 | Product behavior shall not depend on an unbounded background task or unbounded dynamic allocation. |
| ARCH-009 | Core, driver framework, device/capability/metric/evaluator registries, aggregator, pipeline infrastructure, and configuration framework shall be mandatory build components. |
| ARCH-010 | Drivers, evaluators, and other optional PoC components shall be statically registered and removable from a build through ESP-IDF/Kconfig configuration. |
| ARCH-011 | The project shall use one mono-repository for firmware, components, tests, and documentation; new support shall be delivered through source changes and a firmware release, not downloadable runtime modules. |
| ARCH-012 | Deprecated drivers may remain in the repository but shall be disabled in maintained release profiles when they are no longer recommended hardware. |
| ARCH-013 | PoC code shall use the same explicit component, driver, data, and test boundaries intended for the continuing platform; hardware-specific bring-up shortcuts shall not bypass those contracts. |
| ARCH-014 | Project-owned production firmware shall use fixed-capacity ownership and shall not directly use dynamic-allocation APIs, owning dynamic standard-library facilities, recursion, or dynamically created recurring RTOS objects. Any unavoidable allocation inside ESP-IDF or a pinned dependency shall be isolated behind an adapter, bounded where configurable, and included in resource evidence for the affected build profile. |
| ARCH-015 | Fixed-capacity intermediate storage shall have one explicit owner. A processing stage may expose a bounded non-owning view with a documented lifetime when that avoids duplicating the same maximum-capacity data without changing observable behavior. |
| ARCH-016 | Project-owned subsystem boundaries shall apply the SOLID principles in an embedded-appropriate form: types shall have cohesive responsibilities; consumers shall depend on narrow project-owned abstractions at replaceable or hardware-dependent seams; implementations of one contract shall preserve the same ownership, lifetime, status, and timing semantics; and adding a conforming implementation shall not require model-specific branches in common consumers. Composition is preferred. Inheritance shall be limited to substitutable interfaces or documented shared invariants; concrete polymorphic implementations shall be `final` unless further inheritance has an accepted need. These rules shall not introduce RTTI, dynamic ownership, or speculative abstraction. |
| ARCH-017 | Engineering decisions shall optimize, in order, for: correct conformance to accepted behavior and contracts; clear, cohesive, maintainable design with minimal accidental complexity; and bounded, evidence-backed embedded resource efficiency. Named principles and patterns, including SOLID, are review tools rather than independent deliverables. A refactor or abstraction shall not be accepted solely to satisfy a principle, and any added indirection, code size, memory, or runtime cost shall have a concrete current need and evidence proportional to that cost. Resource optimization shall not weaken behavior, contracts, diagnostics, or testability. |
| ARCH-018 | The core shall expose one current, presentation-neutral, fixed-capacity station view containing its monotonic creation time, positively identified live-device identity and health records, at most one canonical metric for each included capability, and evaluator-produced attention/action output. Assembly shall preserve metric quality, reason, timestamp, provenance, and catalog-resolved units; shall keep device health separate from environmental attention; and shall reject invalid, duplicate, or over-capacity input without publishing a partial view. Display layout, navigation, formatting policy, raw competing measurements, settings, maintenance actions, and persisted accepted-inventory reconciliation shall remain outside this current-view contract. |
| ARCH-019 | Each configured firmware build shall derive the compile-time capacities of its statically composed sensor path from machine-checked metadata owned by the enabled driver components. The derived profile shall cover provider references, possible runtime driver instances, registered source descriptors, driver-input bindings and external producers, and live-device records; it shall not reserve an unrelated product-wide maximum. The build shall reject missing or inconsistent driver metadata, and compilation/linking shall remain the final guard that the resulting fixed-storage image fits the selected target. A runtime topology exceeding the configured profile shall still produce an explicit capacity error rather than an out-of-bounds write or silent omission. Before trusted accepted inventory exists, startup may use the complete compiled provider set. After accepted-inventory persistence is implemented, ordinary startup shall register or activate only providers needed by that inventory; the explicit rescan/replacement workflow shall provide controlled access to the complete compiled set as defined under `Q-SENS-015`. |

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
| HW-014 | The AI-S3 sensor bring-up profile shall use one shared I2C bus with SDA GPIO5 and SCL GPIO6 and with sensors connected before power-up. Runtime hot-plug, multiplexers, and per-sensor power switching are outside PoC scope. The SCD30 endpoint-specific clock and clock-stretch/transaction bounds are fixed in `SCD30-002`; common pull-up ownership, populated-bus acceptance, default endpoint timing, and software bus recovery remain board-profile selections (`Q-HW-005`, `Q-HW-008`). |
| HW-015 | The PoC shall not require multiple physical instances of the same sensor model. Different supported models may coexist when their addresses and electrical requirements are compatible. |

### 5.3 Presentation hardware, USB, and indicators

| ID | Requirement |
|---|---|
| HW-020 | No display or touch module is part of the active sensor-bring-up reference profile. Display/input selection and hardware acceptance are deferred until the sensor pipeline produces useful data. |
| HW-021 | A later display implementation shall be replaceable through explicit display/input interfaces; application screens shall not depend directly on controller commands or board GPIO assignments. |
| HW-022 | Sensor-driver and pipeline bring-up acceptance shall use bounded serial diagnostics and shall not depend on display or touch availability. |
| HW-023 | A future display/input module shall be selected explicitly and added to the board profile, SRS, and hardware acceptance plan before its implementation begins. |
| HW-024 | The AI-S3 PoC reference profile shall use the native ESP32-S3 USB connector for ESP-IDF flashing, serial monitoring, and ROM recovery. The CH343P USB-to-UART connector is an optional alternate path and is not required for PoC acceptance. |
| HW-025 | An on-board RGB LED is not a required PoC product-status interface; if used during bring-up, it shall be treated as an optional debug indicator until behavior is explicitly baselined (`Q-HW-013`). |
| HW-026 | The maintained headless development profile shall configure the ESP-IDF console UART and serial monitor at 576000 baud so the complete bounded all-DEBUG stream does not make the diagnostic transport the primary bottleneck. Native USB Serial/JTAG monitoring is not throughput-limited by this UART baud setting. |

### 5.4 Power and physical environment

| ID | Requirement |
|---|---|
| HW-030 | The baseline product shall use stationary USB power. |
| HW-033 | PoC development shall use an open breadboard/bench assembly. Enclosure airflow, thermal isolation, and assembled-product accuracy are later validation concerns (`Q-SENS-012`, `Q-SENS-013`). |
| HW-034 | PoC operation is limited to ordinary controlled indoor development conditions and the published operating limits of every enabled module; no separate product environmental rating is claimed. |

## 6. Initial sensor support

### 6.1 Driver support matrix

“Supported” means that the firmware distribution contains a conforming driver. It does not mean that every build profile or physical station contains the sensor.

| Sensor | Interface | Required output capabilities | Declared input direction | Initial status |
|---|---|---|---|---|
| Sensirion SCD41 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Optional runtime `atmospheric_pressure`; ambient-temperature `calibration_reference` only for a separately authorized offset procedure | Supported driver |
| Sensirion SCD30 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Optional runtime `atmospheric_pressure` | Supported driver |
| Sensirion SPS30 | I2C | `pm_mass_concentration_1_0`, `pm_mass_concentration_2_5`, `pm_mass_concentration_4_0`, `pm_mass_concentration_10`, `pm_number_concentration_0_5`, `pm_number_concentration_1_0`, `pm_number_concentration_2_5`, `pm_number_concentration_4_0`, `pm_number_concentration_10`, `typical_particle_size` | None in the initial profile | Supported driver |
| Bosch BME280 | I2C | `temperature`, `relative_humidity`, `atmospheric_pressure` | None in the initial profile | Supported Bosch-family variant |
| Bosch BMP280 | I2C | `temperature`, `atmospheric_pressure` | None in the initial profile | Supported Bosch-family variant |
| Sensirion SGP30 | I2C | `total_volatile_organic_compounds`, `equivalent_carbon_dioxide` | Optional runtime derived `absolute_humidity` | Supported driver |
| Sensirion SHT45 | I2C | — | — | Excluded from PoC iteration 1 |
| Sensirion SVM41 | I2C | — | — | Excluded from PoC iteration 1 |

The available bring-up hardware consists of SCD41, SCD30, SPS30, SGP30, and one breakout sold/marked as BME280/BMP280. The Bosch chip variant shall be established by a positive chip-ID probe rather than the breakout silkscreen or photo. PoC development may use the entire set to exercise discovery, competing sources, and alternative drivers. There is no production BOM. Maintained profiles shall be able to enable accessible sensor alternatives and disable older or lower-quality drivers without removing them from the source tree. SCD30 and SCD41 are alternative true-CO2 implementations, although both may be present on a development/test topology.

### 6.2 Discovery and identity

| ID | Requirement |
|---|---|
| DISC-001 | At startup, the firmware shall probe only configured I2C buses and supported addresses using device-safe identification operations. |
| DISC-002 | A driver shall be instantiated only after its matching procedure positively identifies a supported device. |
| DISC-003 | An unknown or unsupported I2C device shall be reported in diagnostics and otherwise ignored. |
| DISC-004 | Discovery failure for one sensor shall not prevent independent sensors from starting. |
| DISC-005 | The runtime inventory shall record driver type, bus, address, operational state, and all manufacturer/model/serial/firmware fields available from the device. A manufacturer identity value shall be retained in its complete manufacturer-defined numeric or text form rather than truncated to one common integer width. |
| DISC-006 | A persistent association shall use the complete manufacturer serial number when available and an explicitly documented fallback identity otherwise. A hash may index or correlate a runtime instance, but shall not replace the manufacturer serial as authoritative identity evidence. |
| DISC-007 | During normal operation, each instantiated driver shall detect and report communication loss and shall follow its bounded recovery policy. Topology changes shall be discovered only at startup or by an explicit controlled rescan; the PoC shall not periodically scan for or automatically adopt runtime hot-plug changes. |
| DISC-008 | The PoC driver/discovery contracts shall not require multiple instances of the same sensor model. A future profile may enable them only when its hardware topology and identity rules make every instance individually addressable. |
| DISC-009 | Startup discovery shall compare the found inventory with the last explicitly accepted inventory and classify missing, new, and replaced devices. |
| DISC-010 | A new or replacement device shall not silently become part of the accepted hardware profile; the user shall be shown the mismatch and shall explicitly accept or rescan it through the defined workflow (`Q-SENS-015`). |
| DISC-011 | The last explicitly accepted inventory shall survive power loss and shall not be overwritten merely because a startup scan finds a device missing, new, or replaced. |
| DISC-012 | A missing accepted device shall retain its inventory record, enter device state `unavailable`, invalidate only its own current source candidates, and create a persistent user-visible hardware-fault diagnostic. Independent sensors and fallback source selection shall continue to operate. |
| DISC-013 | Driver recovery may restore communication with the same identified physical device without rebuilding the topology. A different or newly appearing identity shall require explicit controlled rediscovery and the inventory-acceptance workflow. |
| DISC-014 | The common identity contract shall provide an allocation-free, self-contained, discriminated manufacturer-serial value with capacity for the longest supported representation, currently at least 32 bytes for SCD30. Copying a driver identity shall preserve the complete serial and shall not retain a view into another object's storage. |

### 6.3 Driver contract

The common driver boundary consists of a statically registered provider contract used for safe matching and instance creation, and one runtime driver contract used by discovery, scheduling, diagnostics, maintenance, and the measurement pipeline. Sensor-specific register protocols and vendor data types remain behind this boundary.

| ID | Requirement |
|---|---|
| DRV-001 | Every driver shall expose identification, initialization, capability enumeration, measurement acquisition, state, diagnostics, and shutdown behavior through the common driver interface. |
| DRV-002 | Driver states shall include at least detected, initializing, operational, degraded, failed, and unavailable, with defined transitions. |
| DRV-003 | A driver shall validate device responses before emitting a raw metric. |
| DRV-004 | A raw metric shall identify its driver instance and acquisition time. |
| DRV-005 | Manufacturer-specific calibration, cleaning, reset, and disruptive or persistent configuration operations shall be exposed as typed maintenance operations only when supported by that device. Ephemeral runtime compensation supplied through the common driver-input contract is not a maintenance operation. |
| DRV-006 | Destructive or disruptive maintenance operations shall require authorization and confirmation appropriate to the interface (`Q-SENS-009`). |
| DRV-007 | Drivers shall implement bounded retry/backoff behavior and shall not block unrelated acquisition indefinitely. |
| DRV-008 | Each supported driver shall define warm-up, measurement-ready, polling, stale-data, recovery, and maintenance timing based on its device specification. The initial maintained profiles are defined in sections 6.4 through 6.8. |
| DRV-009 | Equivalent CO2 from SGP30 shall never be published under the canonical true-CO2 identifier. |
| DRV-010 | Internal temperature/humidity readings used by a multi-function sensor shall remain normal source-identified raw metrics, but their fixed capability priorities may be lower than those of a dedicated ambient sensor. For example, a build profile may prefer BME280 temperature over SCD41 temperature without changing either raw measurement. |
| DRV-011 | A driver may consume a manufacturer-supported external compensation or calibration reference only through its immutable declared input contract and common orchestration. It shall not read another driver, consume another source's raw metric directly, select a source, or query the aggregator/evaluator pipeline. |
| DRV-012 | The Bosch environmental driver shall distinguish BME280 from BMP280 by a positive device identifier and shall not emit `relative_humidity` for a BMP280. |
| DRV-013 | Every runtime sensor driver shall implement the project-owned, versioned C++ abstract interface `ISensorDriver`. Discovery, scheduling, aggregation, evaluation, diagnostics, maintenance orchestration, and presentation components shall depend only on this interface and the common contracts it references, not on concrete driver types. |
| DRV-014 | Every supported sensor type shall provide a statically registered `ISensorDriverProvider` implementation that declares its supported endpoint constraints, performs a device-safe positive match, returns common identity evidence, and creates a bounded runtime driver instance only after a positive match. |
| DRV-015 | `ISensorDriver` shall expose, through common types, immutable driver/instance identity, lifecycle operations, immutable output-capability descriptors and fixed build-profile priorities, immutable input descriptors, readiness/cadence scheduling information, bounded measurement acquisition and input application, current driver health/state, a diagnostic snapshot, supported maintenance-operation descriptors, maintenance execution, and orderly shutdown. |
| DRV-016 | Driver contracts shall use project-owned transport-independent identifiers, status/result types, monotonic timestamps/deadlines, capability descriptors, metric batches, health data, diagnostic records, and maintenance commands. The common bus result shall retain a portable transport category and one bounded opaque adapter-native numeric detail without exposing ESP-IDF, FreeRTOS, third-party-library, or vendor-protocol types to drivers or upper layers. Portable driver policy shall depend only on the common category. |
| DRV-017 | Bus access, monotonic time, configuration, and persistence required by the driver shall be supplied through explicit project-owned service interfaces. A driver shall not obtain those dependencies through hidden globals. Driver output and events shall leave the driver only through the common bounded result contract. |
| DRV-018 | A driver shall advance its lifecycle/acquisition/recovery state through bounded non-blocking calls made by the common scheduler. It shall not create an unbounded private task, own the product scheduler, or call the aggregator, evaluators, or presentation components directly. |
| DRV-019 | Each driver call that can produce data or work shall return a common bounded result containing the operation status and, where applicable, a non-owning bounded view of zero or more validated raw metrics, bounded diagnostic/events, and the next monotonic action deadline. Metric storage shall remain owned by the driver and valid until its next non-const lifecycle, acquisition, input, maintenance, or shutdown call; common orchestration shall consume the view before that call and shall not retain it as metric ownership. A driver-specific failure shall be mapped to a common error category plus bounded typed diagnostic context. |
| DRV-020 | The contract shall support drivers with one or several immutable output capabilities, zero or more immutable input capabilities, differing readiness mechanisms, differing cadences, optional maintenance operations, and multi-step initialization/recovery without adding model-specific branches to an upper layer. An individual acquisition call may legitimately return no metric while a device is not ready. |
| DRV-021 | Adding a conforming driver shall require only its provider/driver implementation, capability mappings, static registry/build entries, tests, and documentation. Model-name or model-ID switch statements in discovery orchestration, the scheduler, aggregator, evaluators, or UI are prohibited. |
| DRV-022 | A reusable driver-contract conformance suite shall verify provider matching, lifecycle transitions, output/input descriptor stability, bounded acquisition and input application, malformed-response handling, timeout/NACK behavior, recovery, diagnostics, maintenance rejection when unsupported, and shutdown for every supported driver. |
| DRV-023 | Driver providers, instances, descriptors, capability views, and returned batches shall have explicit ownership and lifetime rules. Registry and instance capacities shall be finite; the interface shall not require recurring heap allocation or transfer ambiguous ownership. |
| DRV-024 | Driver lifecycle/health state and metric quality are separate contracts. A lifecycle transition shall not silently rewrite previously accepted metrics, and each newly emitted metric shall carry its own quality and reason according to section 7.2. |
| DRV-025 | Lifecycle, acquisition, recovery, and maintenance calls for one driver instance shall be serialized by common orchestration. A driver need not be re-entrant; concurrent access to the shared physical bus shall remain the responsibility of the common bus service. |
| DRV-026 | Every driver input descriptor shall identify a capability, purpose, optional/required status, accepted metric-quality policy, maximum input age, minimum application interval, and device-supported value domain. It shall not identify or prefer a concrete source driver. |
| DRV-027 | Common orchestration shall resolve an input from the current canonical or derived metric for the declared capability and shall supply its value, monotonic acquisition/evaluation time, quality, and complete provenance through a bounded project-owned update type. Source priority and fallback remain exclusively aggregator behavior. |
| DRV-028 | Driver input purposes shall distinguish ephemeral `runtime_compensation` from `calibration_reference`. A calibration reference shall not enter the ordinary polling dependency order or cause a calibration/configuration write without an accepted maintenance operation and its required authorization. |
| DRV-029 | All runtime-compensation inputs in the initial PoC profile shall be optional and non-blocking. A missing, stale, invalid, unavailable, out-of-domain, or otherwise ineligible input shall not prevent the sensor from measuring with its manufacturer-defined default, internal, or last safely applied behavior. |
| DRV-030 | Runtime compensation shall use only manufacturer-supported commands and value semantics. Applying an input shall not persist it to sensor non-volatile memory unless a separately authorized maintenance contract explicitly requires that write. |
| DRV-031 | A driver shall expose the current state of each declared input, including whether it is active, missing, stale, rejected, or failed to apply, plus the last successfully applied monotonic time and provenance where applicable. Input failure shall update diagnostics without being mislabeled as an environmental condition. |
| DRV-032 | The maintained PoC input catalog shall support `atmospheric_pressure` as optional runtime compensation for SCD41 and SCD30, and derived `absolute_humidity` as optional runtime compensation for SGP30. The complete input profiles are fixed in `SCD41-007`, `SGP30-007`, and `SCD30-007`. |
| DRV-033 | An external ambient-temperature reference used to determine an SCD41 temperature offset is a `calibration_reference`, not a continuously scheduled temperature feed. Calculating or applying an offset remains a separately authorized calibration/configuration operation and is outside the completed walking skeleton. |
| DRV-034 | Changing, losing, rejecting, or applying a driver input shall not alter source priorities, make a non-selected raw source canonical, or hide an accepted-inventory/device fault. |
| DRV-035 | Drivers that use the same accepted consecutive-error, bounded-recovery, and failed-reprobe policy shall reuse one project-owned fixed-capacity lifecycle controller. That controller shall not own sensor command phases, wire protocol, metric conversion, driver scheduling, or private recurring work; those cohesive device-specific responsibilities remain in the concrete driver. |
| DRV-036 | Every sensor-driver failure shall use the most specific applicable common status, operation context, and bounded numeric detail available without allocation. Known response-size, checksum, malformed-payload, non-finite/below-range/above-range/internally-inconsistent measurement, configuration, device-fault, transport, and lifecycle failures shall not be collapsed into a generic invalid-response category. A runtime transport failure that enters lifecycle policy shall retain the adapter-native numeric result, and a rejected complete measurement shall retain enough bounded evidence to identify the failed value without retaining the frame. The lifecycle snapshot shall retain its typed failure independently of human-readable logging. |

Revision note (2026-08-19): `DRV-005`, `DRV-011`, `DRV-015`, `DRV-020`, and `DRV-022` were revised and
`DRV-026` through `DRV-034` were added after manufacturer-supported cross-sensor compensation and the
declarative driver-input graph were accepted in `DEC-062`. Version 0.20 adds the concrete SCD41 pressure
input, the Bosch BME280/BMP280 profile, and the bounded shared-lifecycle boundary accepted in `DEC-063`
and `DEC-064`.

Version 0.22 adds the accepted SGP30 operating/input profile and the versioned Sensirion
absolute-humidity derivation from `DEC-070`. It reuses the existing `warming_up` quality reason and
common lifecycle/input/evaluator contracts rather than introducing sensor-specific state semantics.

Version 0.23 clarifies the existing `DEC-012` unit contract: measured and derived metrics resolve the
canonical unit from the same versioned capability catalog. Runtime metric storage does not duplicate the
unit, while any diagnostic or presentation consumer that renders a numeric value also renders or
otherwise supplies the resolved unit.

Version 0.24 adds the SPS30 operating profile, the driver-owned bounded metric-view lifetime needed for
its ten-value frame, and the explicit initial 115200-baud headless development default accepted in `DEC-071` and
`DEC-072`. It closes only the SPS30 portions of `Q-SENS-005` through `Q-SENS-008`; fan-cleaning control
remains under `Q-SENS-009`.

Version 0.25 raises the fixed console-UART and serial-monitor diagnostic profile from 115200 to 576000
baud under revised `DEC-072`. The ordinary INFO profile remains the default firmware behavior; the
higher transport rate exists for complete or focused DEBUG builds and the optional UART0/CH343P path.

Version 0.26 adds the accepted SCD30 identity, endpoint transport, acquisition, quality, recovery, and
optional pressure-input profile under `DEC-073`. It also refines the common manufacturer-serial contract
under `DEC-074` so numeric and text serials are preserved losslessly in bounded self-contained storage.

Version 0.31 adds the common allocation-free sensor-error contract and safe device-status capability from
`DEC-080`. It distinguishes transport, protocol, validation, configuration, and device-reported faults;
automatic production or disruptive self-tests remain outside normal acquisition and recovery.

Version 0.32 completes the bounded transport/validation evidence from `DEC-082`. Runtime lifecycle
failures retain the native I2C-adapter result behind a portable category, ESP-IDF invalid-response and
not-found results map to NACK, and SPS30 frame rejection identifies the exact validation class, value
index, and raw IEEE-754 bits without retaining a second measurement frame.

### 6.4 Initial SCD41 operating profile

| ID | Requirement |
|---|---|
| SCD41-001 | The initial SCD41 driver shall use the sensor's standard periodic measurement mode. It shall check data readiness once per second and expect a new measurement at the mode's five-second update interval. These cadences shall not be user-configurable in PoC iteration 1. |
| SCD41-002 | After starting or restarting periodic measurement, the driver shall remain `initializing` until it receives the first CRC-valid, range-valid measurement frame, then enter `operational`. Metrics from that first frame and the following 120 seconds shall have quality `degraded` with reason `warming_up`; afterward new valid frames shall have quality `valid` unless another condition applies. |
| SCD41-003 | An accepted SCD41 metric shall be current through an age of 15 seconds and shall become `stale` when its age exceeds 15 seconds. |
| SCD41-004 | Three consecutive acquisition errors shall move the driver to `degraded` and start reinitialization. Recovery attempts shall use delays of 1 second, 5 seconds, and 30 seconds. If all three recovery cycles fail, the driver shall enter `failed` and perform a device-safe re-probe no more often than once every 300 seconds. The PoC shall not require or attempt a hardware power-cycle of the sensor. |
| SCD41-005 | A successful recovery or re-probe shall return the driver through `initializing` and the complete 120-second `warming_up` quality period before subsequent measurements become `valid`. |
| SCD41-006 | The initial SCD41 walking-skeleton implementation shall not perform forced recalibration, temperature-offset, altitude, ambient-pressure-compensation, ASC changes, or sensor-persistent/EEPROM writes. It shall leave the current ASC setting unchanged and expose its readable state through diagnostics; an explicit ASC setting and its fresh-air assumptions require a later accepted maintenance/configuration contract. |
| SCD41-007 | The post-walking-skeleton SCD41 driver shall declare optional `atmospheric_pressure` runtime compensation with canonical unit hPa, `valid` quality only, a maximum age of 3 seconds, and an inclusive device domain of 700 through 1200 hPa. Common orchestration shall coalesce newer eligible values and apply the latest value no more often than once every 60 seconds. The driver shall round hPa to the nearest supported whole-hPa command value, use the manufacturer's ephemeral ambient-pressure command during periodic measurement, and shall not persist the input. Missing, stale, rejected, or failed input application shall remain diagnostic and shall not block CO2 acquisition; the sensor continues with its manufacturer-defined default or last safely applied behavior. |

`SCD41-007` adds only runtime pressure compensation to the behavior tested under `SCD41-006`.
It excludes forced recalibration, temperature offset, altitude, ASC changes and persistent writes.

### 6.5 Initial Bosch BME280/BMP280 operating profile

| ID | Requirement |
|---|---|
| BOSCH-001 | The Bosch environmental provider shall probe only I2C addresses `0x76` and `0x77` and shall positively identify BME280 chip ID `0x60` or a documented BMP280 chip ID (`0x56`, `0x57`, or `0x58`). Other values are not a match. Because these devices expose no manufacturer serial number, the PoC fallback instance identity shall be derived deterministically from driver type, bus, address, and positive chip ID and shall be reported as fallback identity evidence. |
| BOSCH-002 | The runtime driver shall use forced mode at a fixed one-second cadence with temperature, pressure, and, for BME280 only, humidity oversampling set to `x1`; the IIR filter shall be disabled. It shall trigger one measurement, return a non-blocking next deadline, and read the result no earlier than 10 ms later. The cadence and oversampling shall not be user-configurable in PoC iteration 1. |
| BOSCH-003 | Initialization shall read and validate the device calibration coefficients before emitting a metric. A CRC facility is not provided by these devices; malformed chip identity, invalid calibration (including zero `dig_P1`), non-finite compensated values, and values outside the source descriptor domain shall be reported through their specific common protocol, configuration, or measurement-validation status. BME280 shall emit temperature, pressure, and relative humidity; BMP280 shall emit temperature and pressure only. |
| BOSCH-004 | The Bosch profile has no separate product warm-up interval. The first successfully compensated, range-valid forced measurement shall enter `operational` and may be emitted as `valid`. Each accepted Bosch metric shall be current through an age of 3 seconds and shall become `stale` when its age exceeds 3 seconds. |
| BOSCH-005 | Three consecutive acquisition errors shall move the driver to `degraded` and begin soft-reset/reinitialization attempts after delays of 1 second, 5 seconds, and 30 seconds. If all three attempts fail, the driver shall enter `failed` and positively re-probe the same address no more often than once every 300 seconds. A successful recovery shall reload calibration and return through `initializing`. The PoC shall not require or attempt a hardware power-cycle. |
| BOSCH-006 | The initial Bosch driver shall expose no maintenance operation and no driver input. Configuration writes used to establish the fixed measurement profile are runtime initialization, not persisted user settings. |

### 6.6 Initial SGP30 operating profile

| ID | Requirement |
|---|---|
| SGP30-001 | The SGP30 provider shall probe only I2C address `0x58`. A positive match requires CRC-valid responses to `get serial ID` and `get feature set`, product type `0`, feature-set version at least `0x20`, and a non-zero 48-bit manufacturer serial number. Address ACK alone is not identity evidence. |
| SGP30-002 | The runtime driver shall issue `iaq_init` after start and every successful recovery, then issue `measure_iaq` at a fixed one-second cadence. Each measurement shall be split into a bounded command step and a read no earlier than the documented 12 ms maximum command duration. The cadence shall not be user-configurable in PoC iteration 1. |
| SGP30-003 | During the first 15 one-second measurements after `iaq_init`, the CRC-valid fixed `400 ppm` eCO2 and `0 ppb` TVOC responses shall be retained only as raw `degraded/warming_up` diagnostics. The driver shall remain `initializing`, making those values ineligible for canonical selection. The next CRC-valid, source-range-valid response shall enter `operational` and shall be emitted as `valid`. Recovery shall restart this complete warm-up sequence. |
| SGP30-004 | SGP30 TVOC output shall be validated from 0 through 60000 ppb inclusive and eCO2 from 400 through 60000 ppm inclusive. Both source descriptors shall use priority 30000 and a three-second freshness deadline. eCO2 shall remain `equivalent_carbon_dioxide` and shall never be ingested or evaluated as measured `carbon_dioxide`. |
| SGP30-005 | Three consecutive command, read, CRC, or source-validation errors shall move the driver to `degraded` and begin `iaq_init` recovery attempts after delays of 1 second, 5 seconds, and 30 seconds. If all attempts fail, the driver shall enter `failed` and positively re-probe serial identity and feature set no more often than once every 300 seconds. It shall not issue the I2C General Call reset because that operation is not device-specific, and the PoC shall not require or attempt a hardware power-cycle. |
| SGP30-006 | `absolute_humidity_sensirion_v1` shall derive grams per cubic metre from current canonical temperature `T` in degrees Celsius and relative humidity `RH` in percent using `216.7 * ((RH / 100) * 6.112 * exp((17.62 * T) / (243.12 + T)) / (273.15 + T))`. Its timestamp shall be the older contributor timestamp, quality shall not improve either input, and provenance shall retain both source instance identities. Invalid, non-finite, non-current, future-dated, or otherwise incompatible contributors shall not produce a valid derived metric. |
| SGP30-007 | The SGP30 driver shall declare optional `absolute_humidity` runtime compensation with `valid` quality only, a maximum age of three seconds, a device-command domain from `1/256` through `65535/256` g/m3 inclusive, and a minimum successful application interval of 60 seconds. Common orchestration shall coalesce newer values. The driver shall round to the nearest unsigned 8.8 fixed-point word, append the required CRC, and apply the first eligible value at the first compatible command boundary after `iaq_init`. Missing, stale, rejected, or failed input application shall remain diagnostic and shall not block IAQ acquisition; the sensor continues with its manufacturer-defined default or last safely applied value. |
| SGP30-008 | This slice shall not read, persist, restore, or activate IAQ or inceptive baselines, run the production self-test, or expose a maintenance operation. Baseline persistence/restore remains a separately accepted persistence/maintenance slice under `Q-SENS-009`; no implicit non-volatile write is permitted. |

### 6.7 Initial SPS30 operating profile

| ID | Requirement |
|---|---|
| SPS30-001 | The SPS30 provider shall probe only I2C address `0x69`. A positive match requires a CRC-valid product-type response equal to ASCII `00080000` and a CRC-valid, NUL-terminated, non-zero 16-hex-digit manufacturer serial number, with separator characters ignored only where the manufacturer representation uses them. Address ACK alone is not identity evidence. |
| SPS30-002 | The runtime driver shall start Measurement-Mode with big-endian IEEE 754 float output, then check the CRC-protected data-ready flag at a fixed one-second cadence. It shall read a measurement only when the flag reports new data; `not_ready` is not an acquisition failure. The cadence and output format shall not be user-configurable in PoC iteration 1. |
| SPS30-003 | One accepted SPS30 measurement shall decode and emit all ten float outputs in the manufacturer-defined order: four mass concentrations, five number concentrations, and typical particle size. Every two-byte word shall pass the Sensirion CRC. All values shall be finite and non-negative; mass concentrations shall remain within 0 through 1000 micrograms per cubic metre, number concentrations within 0 through 3000 particles per cubic centimetre, and typical particle size within 0 through 10 micrometres. Within each of the mass and number groups, cumulative size-bin values shall not decrease as the upper particle-size bound increases. Any violation rejects the complete frame without overwriting the previous accepted metrics and shall diagnose non-finite, below-range, above-range, or inconsistent-bin rejection with the failing output index and exact raw float bits. |
| SPS30-004 | After starting or restarting Measurement-Mode, the driver shall remain `initializing` until it accepts a complete frame at least 30 seconds after the start command. Earlier complete frames may be exposed only as raw `degraded/warming_up` diagnostics and shall remain ineligible for canonical selection. The first accepted frame at or after 30 seconds shall enter `operational` and be emitted as `valid`. Each accepted SPS30 metric shall be current through an age of three seconds and shall become `stale` when its age exceeds three seconds. |
| SPS30-005 | Three consecutive command, read, CRC, or source-validation errors shall move the driver to `degraded` and begin device-specific stop/start reinitialization after delays of 1 second, 5 seconds, and 30 seconds. Each stop and start command shall honor its documented 20 ms completion bound. If all three recovery cycles fail, the driver shall enter `failed` and positively re-probe the same product and serial no more often than once every 300 seconds. A successful recovery shall restart the complete 30-second warm-up. The PoC shall not require a device reset or hardware power-cycle. |
| SPS30-006 | The initial SPS30 slice shall leave the sensor's automatic fan-cleaning interval unchanged, shall perform no persistent write, and shall expose no maintenance operation. A data-ready miss while the sensor performs its internal automatic cleaning shall not count as an acquisition error; existing metrics shall age and become stale normally until a new complete frame arrives. Manual fan cleaning and cleaning-interval configuration remain under `Q-SENS-009`. |
| SPS30-007 | When bounded recovery starts, the driver shall make one best-effort read of the CRC-protected Device Status Register before stop/start reinitialization. A reported fan, laser, or fan-speed fault shall be retained as device-status evidence and emitted at ERROR level. Failure to read or decode this diagnostic register shall be reported specifically but shall not replace the triggering acquisition error, count as another acquisition failure, or delay the required recovery sequence. |

### 6.8 Initial SCD30 operating profile

| ID | Requirement |
|---|---|
| SCD30-001 | The SCD30 provider shall probe only I2C address `0x61`. A positive match requires CRC-valid firmware-version evidence and a CRC-valid, non-empty manufacturer serial containing at most 32 printable ASCII bytes. Address ACK alone is not identity evidence. The complete manufacturer serial shall be retained under `DISC-014`; a deterministic hash may be used only as the bounded runtime `instance_id`. |
| SCD30-002 | Only the SCD30 endpoint shall use a 50 kHz I2C device clock, a 200 ms SCL clock-stretch wait bound, and a 250 ms complete-transaction timeout. Every SCD30 command/read exchange shall use `write -> STOP -> documented command delay -> read`; repeated START shall not be used. Other endpoints retain their independently configured timing. This endpoint exception does not close the common electrical, default timing, or software bus-recovery questions in `Q-HW-005` and `Q-HW-008`. |
| SCD30-003 | Before starting periodic measurement, the driver shall read and CRC-validate the existing non-volatile measurement interval and require it to equal two seconds. It shall not write the interval or silently repair a different value. A mismatch shall prevent measurement startup and shall be reported as a configuration mismatch through lifecycle diagnostics. The cadence shall not be user-configurable in PoC iteration 1. |
| SCD30-004 | The runtime driver shall start continuous measurement with pressure argument zero, then poll the CRC-protected data-ready flag at a fixed one-second cadence. It shall read and atomically publish one complete 18-byte CRC-valid big-endian IEEE 754 frame only when data is ready; `not_ready` is not an acquisition failure. After start or recovery, the driver shall remain `initializing`; complete frames before 120 seconds have elapsed may be emitted only as raw `degraded/warming_up` diagnostics and are ineligible for canonical selection. The first complete source-valid frame at or after 120 seconds shall enter `operational` and may be emitted as `valid`. |
| SCD30-005 | Source validation shall accept finite CO2 from 0 through 40000 ppm, temperature from -40 through 70 degrees Celsius, and relative humidity from 0 through 100 percent inclusive. SCD30 source priorities shall be 40000 for `carbon_dioxide` and 30000 for `temperature` and `relative_humidity`. Each accepted metric shall be current through an age of six seconds and shall become `stale` when its age exceeds six seconds. Any CRC, framing, non-finite, or source-domain violation rejects the complete frame without overwriting previous accepted metrics. |
| SCD30-006 | Three consecutive command, read, CRC, or source-validation errors shall move the driver to `degraded` and begin device-specific soft-reset/restart recovery after delays of 1 second, 5 seconds, and 30 seconds. The driver shall wait at least two seconds after soft reset, revalidate the stored interval, and restart the complete 120-second warm-up. If all three recovery cycles fail, the driver shall enter `failed` and positively re-probe the same complete serial and firmware evidence no more often than once every 300 seconds. The PoC shall not require or attempt a hardware power-cycle. |
| SCD30-007 | The SCD30 driver shall declare optional `atmospheric_pressure` runtime compensation with canonical unit hPa, `valid` quality only, a maximum age of three seconds, and an inclusive device domain of 700 through 1400 hPa. Common orchestration shall coalesce newer eligible values and apply the latest value no more often than once every 60 seconds. The driver shall round hPa to the nearest whole-hPa command value and apply it using the manufacturer's start-continuous-measurement command while measurement is running. Missing, stale, rejected, or failed input application shall remain diagnostic and shall not block acquisition; the sensor continues with pressure argument zero or its last safely applied runtime value. |
| SCD30-008 | The initial driver shall leave ASC, forced recalibration, temperature offset, altitude compensation, stored measurement interval, and all other persistent settings unchanged. It shall expose no maintenance operation and shall perform no implicit calibration or non-volatile write. |

## 7. Measurement and data model

### 7.1 Capability registry

| ID | Requirement |
|---|---|
| DATA-001 | Every measurable or derived quantity shall have one unique canonical capability ID. |
| DATA-002 | The capability registry shall define value type, canonical unit, capability-wide validation rule, and presentation metadata for each capability. Source-specific output range, validation, freshness, and accuracy evidence shall belong to the source capability descriptor rather than redefine the canonical capability. |
| DATA-003 | Canonical units and conversions shall be applied before aggregation. |
| DATA-004 | Capability IDs and their meanings shall be versioned data-contract elements. |
| DATA-005 | The measured capability catalog for PoC iteration 1 shall contain the identifiers, logical value types, units, and capability-wide validation rules in the table below. |
| DATA-006 | Every source capability descriptor shall identify its driver source and canonical capability and shall declare the source-specific valid output domain, freshness deadline, fixed source priority, and a versioned manufacturer evidence reference for range/performance claims. The descriptor shall not claim assembled-product accuracy. |
| DATA-007 | `float32` values shall be finite IEEE 754 binary32 values; NaN and infinities are invalid. `uint32` values shall be unsigned 32-bit integers. Runtime metric payloads shall use the logical type declared by the capability. |
| DATA-008 | A new sensor providing an existing quantity shall reuse the existing capability ID, type, and canonical unit. Adding or changing a quantity's meaning shall require a versioned capability-catalog change rather than a driver-local alias. |
| DATA-009 | Derived enum-like values shall use bounded, closed identifiers defined by their versioned profile. `condition_level`, `factor_id`, and `action_id` values outside the active profile shall be rejected rather than passed through as arbitrary strings. |

| Capability ID | Logical type | Canonical unit | Capability-wide validation rule |
|---|---|---|---|
| `carbon_dioxide` | `float32` | ppm | Finite and non-negative; the source descriptor supplies the supported upper range. |
| `temperature` | `float32` | degrees Celsius | Finite; the source descriptor supplies the supported range. |
| `relative_humidity` | `float32` | %RH | Finite and from 0 through 100 inclusive. |
| `atmospheric_pressure` | `float32` | hPa | Finite and greater than zero; the source descriptor supplies the supported range. |
| `pm_mass_concentration_1_0` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_mass_concentration_2_5` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_mass_concentration_4_0` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_mass_concentration_10` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_number_concentration_0_5` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_1_0` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_2_5` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_4_0` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_10` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `typical_particle_size` | `float32` | micrometres | Finite and non-negative; the source descriptor supplies any stricter supported range. |
| `total_volatile_organic_compounds` | `uint32` | ppb | Non-negative; this is the SGP30 TVOC signal, not a VOC index. |
| `equivalent_carbon_dioxide` | `uint32` | ppm | Non-negative; this is an estimated equivalent value and is distinct from `carbon_dioxide`. |

The catalog's broad validation rules protect semantic compatibility across alternative and future sensors. Each driver shall additionally reject values outside the range supported by its positively identified device and operating mode. Manufacturer accuracy/performance evidence is source-specific and supports the preference table below; assembled-station accuracy remains unresolved by `Q-SENS-012` and `Q-TEST-003`.

The following technical derived capability is part of the PoC data contract even when it is not shown as
an ordinary user-facing measurement:

| Capability ID | Logical type | Canonical unit | Capability-wide validation rule |
|---|---|---|---|
| `absolute_humidity` | `float32` | grams per cubic metre | Finite and non-negative; its versioned derivation rule and the consuming device descriptor supply stricter bounds. |

### 7.2 Metric contract

| ID | Requirement |
|---|---|
| DATA-010 | Every runtime metric shall contain capability ID, typed value, acquisition/evaluation timestamp, quality state, and source/provenance sufficient for diagnostics. |
| DATA-011 | Units shall be defined by the versioned capability/metric contract using conventional EU/Russian units and shall not be repeated in each runtime metric value. This shall apply equally to raw, canonical, and derived metrics. A diagnostic or presentation consumer that renders a numeric metric value shall resolve and render or otherwise supply its canonical unit from the capability contract. |
| DATA-012 | Raw, canonical, derived, and diagnostic metrics shall remain distinguishable. |
| DATA-013 | The initial quality contract shall contain exactly the states `valid`, `degraded`, `stale`, `invalid`, and `unavailable`; a metric shall also carry a machine-readable reason when its quality is not `valid`. |
| DATA-014 | A consumer shall be able to determine the age of a current metric. |
| DATA-015 | Invalid or expired inputs shall not silently produce a valid derived result. |
| DATA-016 | Buffer sizes and the lifetime of raw/previous values shall be bounded and documented. |
| DATA-017 | Acquisition ordering, metric age, freshness, timeout, retry, and hysteresis shall use monotonic time. Optional wall-clock metadata shall remain separate and shall not change monotonic age when the wall clock is synchronized or corrected. |
| DATA-018 | `valid` means that the value passed its producer's validation, is within its freshness limit, and has no known usability caveat. `degraded` means that the value remains usable but a known condition such as warm-up or reduced source health applies and is identified by the quality reason. |
| DATA-019 | `stale` means that a previously accepted value exceeded its freshness limit. Its value, provenance, acquisition time, and age shall remain available for explanation and diagnostics, but it shall not be presented or selected as a valid current measurement. |
| DATA-020 | `invalid` means that a produced observation or derived result failed validation and is not eligible as a current value. `unavailable` means that no usable value can currently be produced for that source or capability. Neither state shall be presented as poor environmental quality. |
| DATA-021 | Numeric confidence is not part of the PoC iteration 1 metric contract. Consumers shall use the quality state, machine-readable reason, source health, and provenance rather than inventing a confidence percentage. |
| DATA-022 | A producer owns validation and the initial `valid`, `degraded`, or `invalid` classification. The common freshness stage owns transition of an accepted metric to `stale`. Aggregators and evaluators may preserve or worsen input quality according to their contract but shall not improve it without new valid evidence. |
| DATA-023 | A failed acquisition that yields no validated metric, including an I2C or CRC error, shall not overwrite the last accepted metric. The failure shall update driver health/diagnostics while the last accepted metric continues to age and becomes `stale` normally. |
| DATA-024 | `absolute_humidity` shall be derived from current canonical temperature and relative humidity according to `absolute_humidity_sensirion_v1` in `SGP30-006`, shall retain the complete provenance of both inputs, and shall not be presented as a direct sensor measurement. A different formula or coefficient set requires a new versioned derivation identifier. |
| DATA-025 | Supplying a metric as a driver input shall not mutate the metric, change its canonical source, or create a new environmental measurement. The driver-input application result is diagnostic state rather than a replacement metric. |
| DATA-026 | The monotonic timestamp representation and deadline arithmetic shall not wrap a future deadline into an earlier value. Duration addition shall saturate or use an equivalently safe bounded operation; an observed backward time discontinuity shall be treated as invalid/stale timing evidence rather than as a young metric. |

### 7.3 Scheduling and acquisition

| ID | Requirement |
|---|---|
| MEAS-001 | The measurement scheduler shall honor driver-specific minimum intervals, warm-up, and readiness constraints. |
| MEAS-002 | One slow or failed sensor shall not indefinitely delay unrelated sensors. |
| MEAS-003 | Scheduling and I2C access shall be deterministic for the configured sensor set. |
| MEAS-004 | Sensor polling, canonical publication, and UI refresh shall be independently scheduled within safe bounds. A cadence shall be user-configurable only when its sensor or product-profile contract explicitly permits it. |
| MEAS-005 | Deadline, jitter, and end-to-end freshness targets are TBD (`Q-NFR-002` through `Q-NFR-004`). |
| MEAS-006 | After startup discovery, and again only after an explicit controlled rescan changes the instantiated topology, common orchestration shall build a fixed-capacity dependency graph from driver output capabilities, canonical/derived producers, and declared driver inputs. The graph shall not contain sensor-model-specific branches. |
| MEAS-007 | Graph construction shall reject a direct or transitive self-dependency and every cycle. A rejected optional input path shall produce a profile/configuration diagnostic and remain disabled without preventing unrelated sensor acquisition. |
| MEAS-008 | Driver readiness and monotonic deadlines shall remain the primary scheduling constraints. Dependency order shall sequence simultaneously ready producer, derivation, and input-application work, but shall not force all sensors into one synchronous polling round. |
| MEAS-009 | A new eligible canonical or derived metric shall mark dependent runtime inputs pending. Common orchestration shall coalesce updates, honor each input's minimum application interval and freshness/domain policy, and attempt the update before the next compatible driver step where the device contract permits; it shall not claim same-sample causality unless the device protocol guarantees it. |
| MEAS-010 | Waiting for, rejecting, or failing to apply an optional driver input shall not delay an otherwise ready acquisition or unrelated driver work. |

### 7.4 Aggregation and source selection

| ID | Requirement |
|---|---|
| AGG-001 | The aggregator shall group raw metrics by canonical capability ID. |
| AGG-002 | For each available capability, the aggregator shall select at most one current canonical value. |
| AGG-003 | Each driver shall declare one fixed priority in source code or compile-time build-profile metadata for every capability it provides. A source is eligible while it has a current `valid` or `degraded` metric and its driver is `operational` or `degraded`; among eligible sources, the aggregator shall select the source with the highest declared priority. |
| AGG-004 | The aggregator shall not contain hard-coded branches for individual sensor models. |
| AGG-005 | The canonical metric shall retain provenance identifying the selected source. |
| AGG-006 | When the selected source becomes ineligible, the aggregator shall select the next-highest-priority eligible source and emit a source-change diagnostic/event. When a higher-priority source later produces a new eligible metric after its own recovery, the next aggregation shall select it again and emit the corresponding source-change event; no additional failback delay or sample-count hysteresis applies. |
| AGG-007 | PoC iteration 1 shall not average, vote, fuse, or dynamically score competing sources. Non-selected raw metrics shall remain available only through bounded diagnostics/debugging. |
| AGG-008 | Metric quality and driver health determine source eligibility but shall not reorder eligible sources. In particular, a higher-priority current `degraded` metric remains preferred over a lower-priority `valid` metric; its caveat shall propagate through the canonical metric. |
| AGG-009 | Enabled driver priorities shall form a strict total order for each capability in a product/build profile. Duplicate priorities for one capability shall be rejected as a pipeline/profile configuration error during startup rather than resolved by a runtime sensor-specific tie-breaker. |
| AGG-010 | Source priority shall use an unsigned 16-bit value. Values `0` and `65535` are reserved and shall not be assigned to a source. Priority values shall be compared only within one capability; equal values on different capabilities have no relationship. |
| AGG-011 | The maintained PoC profile shall use the source priorities in the table below. Enabling only a subset of drivers shall retain these numeric values rather than renumber the remaining sources. |
| AGG-012 | Adding a sensor source shall assign an unused priority according to an explicit engineering preference for each capability it provides. Existing values shall remain stable unless a versioned product decision intentionally changes source preference; driver registration order, discovery order, I2C address, and model name shall not affect selection. |

| Source | Capability | Priority |
|---|---|---:|
| BME280 | `temperature` | 50000 |
| SCD30 | `temperature` | 30000 |
| BMP280 | `temperature` | 20000 |
| SCD41 | `temperature` | 10000 |
| BME280 | `relative_humidity` | 50000 |
| SCD30 | `relative_humidity` | 30000 |
| SCD41 | `relative_humidity` | 10000 |
| SCD30 | `carbon_dioxide` | 40000 |
| SCD41 | `carbon_dioxide` | 30000 |
| BMP280 | `atmospheric_pressure` | 40000 |
| BME280 | `atmospheric_pressure` | 30000 |
| SPS30 | `pm_mass_concentration_1_0` | 30000 |
| SPS30 | `pm_mass_concentration_2_5` | 30000 |
| SPS30 | `pm_mass_concentration_4_0` | 30000 |
| SPS30 | `pm_mass_concentration_10` | 30000 |
| SPS30 | `pm_number_concentration_0_5` | 30000 |
| SPS30 | `pm_number_concentration_1_0` | 30000 |
| SPS30 | `pm_number_concentration_2_5` | 30000 |
| SPS30 | `pm_number_concentration_4_0` | 30000 |
| SPS30 | `pm_number_concentration_10` | 30000 |
| SPS30 | `typical_particle_size` | 30000 |
| SGP30 | `total_volatile_organic_compounds` | 30000 |
| SGP30 | `equivalent_carbon_dioxide` | 30000 |

The initial scale deliberately uses coarse tiers. Every gap between adjacent assigned priorities for the same capability contains at least 9999 unused integer values; the current lowest and highest tiers also leave headroom below and above. A future sensor can therefore be inserted between existing sources, or outside the current preference range, without renumbering the existing catalog. The table expresses product source preference, not a claim that one module is universally more accurate in every mechanical arrangement or environmental condition.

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
| EVAL-011 | PoC iteration 1 shall use the versioned fixed evaluator profile `indoor_attention_v1`. Its thresholds, windows, hysteresis, factor order, and action mappings shall be firmware/profile contract data and shall not be user-configurable runtime settings. |
| EVAL-012 | Evaluator-specific smoothing or dwell state shall not replace or modify canonical measurements. Current unsmoothed canonical values and their quality/provenance shall remain available independently of assessment outputs. |
| EVAL-013 | Evaluator state shall be bounded, shall use monotonic time, and shall not persist across reboot in PoC iteration 1. A reboot shall restart every evaluator window and transition candidate without changing sensor-persistent state. |

### 7.6 Air-quality model

| ID | Requirement |
|---|---|
| AQI-001 | PoC iteration 1 shall provide independent CO2, particulate, TVOC-signal, and temperature/humidity comfort assessments when their required canonical inputs are enabled. |
| AQI-002 | The PoC shall not calculate or label a numeric composite indoor AQI, exposure limit, safety score, or regulatory-compliance result. It shall provide an ordinal `overall_attention` derived from independent domain assessments. |
| AQI-003 | The profile shall use exactly the ordered condition levels `good`, `fair`, `poor`, and `very_poor`, where `good < fair < poor < very_poor` for deterministic comparison. These labels describe product attention state, not a certified health category. |
| AQI-004 | The initial derived catalog shall contain the outputs in the table below. Each output shall retain its evaluator profile version, evaluation time, quality/reason, and contributing metric provenance according to section 7.2. |
| AQI-005 | `overall_attention` shall be the worst current level among the enabled domain assessments. It shall not average levels or hide a poor domain behind good domains. |
| AQI-006 | `dominant_factor` shall identify the factor responsible for `overall_attention`. Equal-level ties shall use this fixed order: `pm2_5`, `pm10`, `carbon_dioxide`, `tvoc`, `humidity_high`, `humidity_low`, `temperature_high`, `temperature_low`. If all current domain assessments are `good`, the factor shall be `none`. |
| AQI-007 | `equivalent_carbon_dioxide`, atmospheric pressure, PM1.0, PM4.0, particle-number concentrations, and typical particle size shall remain informational and shall not determine `indoor_attention_v1`. Equivalent CO2 shall never substitute for measured `carbon_dioxide`. |
| AQI-008 | Input quality and freshness shall propagate as defined below. Loss or degradation of data shall never be converted into a worse environmental condition level merely to attract attention. |
| AQI-009 | Environmental attention and accepted-inventory/device health shall remain separate outputs. A hardware fault may coexist with `overall_attention=good`; the presentation layer shall expose both and apply its separately defined display priority. |

| Derived capability ID | Logical type | Unit | Meaning |
|---|---|---|---|
| `co2_condition` | `condition_level` | none | Ventilation-oriented condition derived only from measured `carbon_dioxide`. |
| `particulate_condition` | `condition_level` | none | Worse of the PM2.5 and PM10 mass-concentration conditions available. |
| `voc_condition` | `condition_level` | none | Engineering signal band for `total_volatile_organic_compounds`; not a health-risk classification. |
| `comfort_condition` | `condition_level` | none | Worse of the available temperature and relative-humidity comfort conditions. |
| `overall_attention` | `condition_level` | none | Worst current enabled domain condition. |
| `dominant_factor` | `factor_id` | none | Deterministic primary contributor to `overall_attention`. |
| `primary_action` | `action_id` | none | Typed action selected from the dominant factor and rendered as presentation text. |

#### 7.6.1 Condition bands

The `indoor_attention_v1` base bands are inclusive at the written outer boundary. Inputs outside a producer's valid source domain remain invalid rather than being classified by these tables.

| Level | Measured CO2, ppm | SGP30 TVOC signal, ppb |
|---|---:|---:|
| `good` | 0 through 800 | 0 through 200 |
| `fair` | greater than 800 through 1000 | greater than 200 through 600 |
| `poor` | greater than 1000 through 1500 | greater than 600 through 2000 |
| `very_poor` | greater than 1500 | greater than 2000 |

| Level | PM2.5 mass concentration, micrograms per cubic metre | PM10 mass concentration, micrograms per cubic metre |
|---|---:|---:|
| `good` | 0 through 15 | 0 through 45 |
| `fair` | greater than 15 through 37.5 | greater than 45 through 75 |
| `poor` | greater than 37.5 through 50 | greater than 75 through 100 |
| `very_poor` | greater than 50 | greater than 100 |

| Level | Temperature, degrees Celsius | Relative humidity, %RH |
|---|---|---|
| `good` | 18 through 24 | 30 through 50 |
| `fair` | 16 through less than 18, or greater than 24 through 27 | 25 through less than 30, or greater than 50 through 60 |
| `poor` | 12 through less than 16, or greater than 27 through 30 | 20 through less than 25, or greater than 60 through 70 |
| `very_poor` | less than 12, or greater than 30 | less than 20, or greater than 70 |

The CO2 bands are a ventilation-oriented product profile: 1000 ppm is used as the nominal adequate-ventilation boundary and sustained values above 1500 ppm as poor ventilation, while 800 ppm is a conservative product target. The PM values reuse WHO 2021 24-hour AQG/interim-target numbers only as early-attention anchors; the five-minute product assessment is not a WHO 24-hour result or compliance statement. The TVOC values are explicit engineering signal bands because an SGP30 ppb value for an unknown gas mixture has no universal health conversion. The comfort bands use the WHO 18 degrees Celsius cold-season minimum and the EPA recommendation to keep indoor RH below 60%, ideally 30-50%, together with explicit product comfort subdivisions.

#### 7.6.2 Windows, hysteresis, and transitions

| ID | Requirement |
|---|---|
| AQI-010 | PM2.5 and PM10 conditions shall use a trailing five-minute arithmetic mean of one-second monotonic buckets, with at most 300 buckets per capability. Multiple samples in one bucket shall be averaged into that bucket. The window shall be reset after reboot or an input discontinuity longer than that source's freshness deadline. |
| AQI-011 | A provisional particulate condition may be emitted after the first current input, but it shall have quality `degraded` and reason `warming_window` until 300 seconds of continuous window coverage are available. Raw/canonical PM values shall remain current independently of this window. |
| AQI-012 | CO2, TVOC, temperature, and humidity condition inputs shall use the latest current canonical value without arithmetic smoothing or evaluator outlier rejection. Producer validation remains authoritative; the transition hysteresis below prevents category flicker. No short-term trend metric is part of PoC iteration 1. |
| AQI-013 | The first condition after startup or recovery from a non-current input state shall be classified immediately. Thereafter, a worse candidate level shall remain continuously satisfied for 30 seconds before commitment; a better candidate level shall remain continuously satisfied for 120 seconds and cross the relevant boundary by the recovery margin below. A candidate timer shall reset whenever its condition stops being satisfied, and a multi-level transition shall commit directly to the sustained candidate level. |
| AQI-014 | Loss of current input, transition to stale/invalid/unavailable, and propagation of a degraded reason shall take effect immediately and shall not wait for environmental dwell timers. Hysteresis state shall not delay or conceal a data-quality or device-health change. |

| Quantity | Recovery margin into the better band |
|---|---:|
| CO2 | 50 ppm |
| PM2.5 mass concentration | 2 micrograms per cubic metre |
| PM10 mass concentration | 5 micrograms per cubic metre |
| TVOC signal | 50 ppb |
| Temperature | 0.5 degrees Celsius |
| Relative humidity | 3 percentage points |

#### 7.6.3 Missing/degraded inputs and actions

| ID | Requirement |
|---|---|
| AQI-015 | A `valid` input shall produce a `valid` condition after any applicable PM window warm-up. A `degraded` input shall produce the same computed level with quality `degraded` and a chained reason. A stale input shall leave the last result explainable but `stale`; an invalid input shall produce `invalid`; and an unavailable or absent required input shall produce `unavailable`. |
| AQI-016 | `particulate_condition` may use either PM2.5 or PM10 when only one is current, and `comfort_condition` may use either temperature or relative humidity when only one is current. Such a partial domain result shall have quality `degraded` with reason `partial_inputs`; if no domain input is current, that domain shall be unavailable. |
| AQI-017 | `overall_attention` shall be current when at least one enabled domain condition is current. If another domain required by the active product profile is unavailable/stale/invalid, or any contributing current domain is degraded, the overall output shall be `degraded` with an appropriate coverage/input reason while retaining the worst level from current domains. A domain intentionally disabled by the build profile shall not count as missing. If no domain is current, overall attention shall be unavailable. |
| AQI-018 | `primary_action` shall use the fixed mapping below whenever `overall_attention` is `fair`, `poor`, or `very_poor`; `good` shall map to `none`. The level conveys urgency, while the action ID remains stable. Presentation text shall preserve the stated outdoor-air caveat and shall not add emergency, medical, or regulatory claims. |

| Dominant factor | Action ID | Default English presentation text |
|---|---|---|
| `none` | `none` | No action needed. |
| `carbon_dioxide` | `improve_ventilation_if_outdoor_air_allows` | Increase ventilation if outdoor conditions allow. |
| `pm2_5`, `pm10` | `reduce_particle_sources` | Reduce particle sources; check cooking, smoke, candles, and dust. |
| `tvoc` | `reduce_voc_sources_and_ventilate_if_outdoor_air_allows` | Reduce solvent, fragrance, and cleaner sources; ventilate if outdoor conditions allow. |
| `temperature_low` | `warm_room` | Increase the room temperature. |
| `temperature_high` | `cool_room` | Reduce heat or cool the room. |
| `humidity_low` | `increase_humidity_cautiously` | Increase humidity cautiously and avoid condensation. |
| `humidity_high` | `reduce_humidity` | Reduce humidity and check moisture sources. |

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
| UI-016 | A missing, failed, replaced, or unavailable accepted sensor shall produce a persistent visible device-health indication with the affected identity and reason until the fault is resolved or the accepted inventory is explicitly changed. Successful fallback to another source shall not clear or hide that hardware indication. |
| UI-017 | When no eligible source exists for an expected capability, the UI shall present that capability as unavailable and shall not present an older numeric value or an environmental status as if it were current. Expected initialization and recovery states shall remain distinguishable from a missing or failed sensor by their machine-readable reason. |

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
| STORE-005 | The core shall not maintain a shared short-term history. Evaluator-local window and transition state shall be bounded as defined in section 7.6 and shall not persist across reboot in PoC iteration 1. |
| STORE-006 | Storage usage, migration result, corruption, and write failures shall be available to diagnostics. |
| STORE-007 | The accepted hardware inventory shall be a versioned, bounded, power-loss-tolerant persistent record. Reconciliation shall preserve the accepted record until an explicit acceptance operation atomically replaces it. |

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
| LIFE-007 | Before pipeline construction, startup shall reconcile positively identified current devices with the persisted accepted inventory and expose every mismatch to device health and diagnostics. |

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
| DIAG-011 | Diagnostics shall retain the current accepted-versus-found inventory reconciliation result and shall report source fallback separately from the underlying missing/failed-device fault. |
| DIAG-012 | Diagnostics shall expose each declared driver input's current application state and bounded last-result context, including the capability, failure/rejection reason, last successfully applied monotonic time, and source provenance where applicable. |
| DIAG-013 | Repeated diagnostic records emitted by one orchestration cycle shall carry one bounded cycle-correlation value and a fixed-width stage field so raw acquisition, canonical selection, input application, evaluation, and periodic snapshot records can be grouped visually without separator-only log records. Startup and asynchronous fault records may remain outside a measurement cycle. |
| DIAG-014 | A development diagnostic build shall accept either `all` project-owned DEBUG call sites or a comma-separated set of stable project owner tags. The enabled set shall be fixed at build time, shall not enable unrelated ESP-IDF subsystem DEBUG output, and shall not require a runtime tag registry or dynamic allocation. |
| DIAG-015 | MCU platform/resource diagnostics shall remain outside physical-sensor discovery, canonical environmental aggregation, and evaluator-derived metric contracts. A focused development profile shall expose bounded startup platform/reset information and rate-limited internal-heap, PSRAM, station-task stack, scheduler-lateness, and station-cycle wall-time evidence under a stable system owner. Memory and stack evidence shall include directly understandable bounded utilization percentages alongside the underlying byte counts. The ordinary profile shall not perform that periodic sampling. Station-cycle wall time or its share of the observation window shall not be labeled as whole-device or per-core CPU utilization. |
| DIAG-016 | Sensor diagnostics shall render common operation statuses and contexts as stable symbolic English names. The maintained taxonomy shall distinguish transport NACK/timeout/bus failure, response-size and checksum failure, malformed response, non-finite/below-range/above-range/internally-inconsistent measurement, configuration mismatch, invalid argument/state, unsupported operation, capacity exhaustion, and manufacturer-reported device fault. Bounded numeric protocol, adapter-native, failing-value-index, or manufacturer detail shall accompany the symbolic fields where available but shall not replace them. |
| DIAG-017 | A driver shall expose a bounded device-status diagnostic capability when the sensor provides a safe, non-persistent, non-disruptive status/error read usable in its current operating mode. A positive manufacturer-reported internal hardware fault shall be logged at ERROR level. Long-running, production-line, sleep-inducing, calibration-changing, persistent, or otherwise disruptive self-tests shall never be run implicitly by startup, acquisition, or automatic recovery; they require a separately accepted maintenance contract. |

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
| TEST-004 | Sensor hardware-in-the-loop acceptance shall use the baselined controller, sensor-bus profile, power arrangement, and reference sensor assembly. Display/input hardware requires a separate acceptance profile after selection. |
| TEST-008 | Release acceptance thresholds, required test environments, supported hardware revisions, and CI gates are TBD (`Q-TEST-001` through `Q-TEST-005`). |
| TEST-009 | Every driver shall be testable without physical hardware through a mock or simulated I2C service. |
| TEST-010 | Evaluators shall be deterministic for the same ordered inputs, configuration, time basis, and retained evaluator state. |
| TEST-011 | Capability, metric, quality, aggregation, evaluator, and policy components shall have host tests that do not require physical hardware or production ESP-IDF peripheral services. |
| TEST-012 | Every supported sensor driver shall pass the reusable `ISensorDriver`/`ISensorDriverProvider` contract-conformance suite using injected fake services, including the applicable input-descriptor, accepted/rejected input, optional-input absence, pacing, diagnostics, and non-persistence cases, in addition to its protocol-specific tests and required hardware evidence. |
| TEST-013 | Aggregator host tests shall cover fixed per-capability priority, `valid` and `degraded` eligibility, exclusion of stale/invalid/unavailable/failed sources, immediate fallback and recovery selection, provenance, source-change events, and rejection of duplicate priorities. |
| TEST-014 | Discovery/storage tests shall cover first accepted inventory persistence, unchanged startup, missing/new/replaced reconciliation, preservation across power loss, fallback without fault suppression, and explicit inventory replacement. |
| TEST-015 | Catalog/profile tests shall verify every enabled source-to-capability mapping, logical type and canonical unit, the exact maintained-profile priorities in section 7.4, rejection of reserved priority values, and stable priority values when other drivers are disabled. |
| TEST-016 | `indoor_attention_v1` host tests shall cover every exact condition-band boundary, condition ordering, five-minute PM window warm-up/reset/capacity behavior, 30/120-second transition dwell, every recovery margin, input-quality and partial-domain propagation, dominant-factor tie order, action mapping, and evaluator-state reset after reboot. |
| TEST-017 | Driver-input orchestration host tests shall cover fixed graph construction, capability-based connections, cycle/self-dependency rejection, deterministic topological ordering, source fallback/failback without graph rebuild, stale/invalid/out-of-domain rejection, update coalescing/pacing, and non-blocking optional-input failure. |
| TEST-018 | Every implemented compensation path shall have protocol-specific fake-bus tests for the manufacturer command/value semantics and selected hardware evidence that distinguishes successful measurement from successful input application. |
| TEST-019 | Host tests shall cover monotonic duration addition and elapsed-time behavior at zero, ordinary values, and the representation boundary, including saturation instead of deadline wrap. Diagnostic-profile validation shall reject malformed tag sets, while target observation may verify cycle correlation and module selection without treating log prose or field order as a golden protocol. |

## 15. Release baseline and traceability

This draft cannot be baselined until all P0 questions applicable to PoC iteration 1 are answered and the resulting decisions are incorporated here. `ROADMAP.md` does not block the PoC baseline.

Requirements shall not reuse an existing ID. Changed semantics require either an explicit revision record or a new ID. Deleted requirements remain reserved in document history.

Before release, a traceability matrix shall map each mandatory requirement to:

- product variant and release;
- implementation component;
- verification method and test identifier;
- result/evidence;
- unresolved waiver, if any.
