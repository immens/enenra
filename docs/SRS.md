# Software Requirements Specification

## Enenra — Indoor Environment Monitoring Station

| Field | Value |
|---|---|
| Version | 0.150 |
| Product | Enenra |
| Brief | Indoor environment monitoring station |
| Status | Draft — not baselined |
| Normative scope | Connected standalone product iteration, including the completed PoC foundation |
| Current milestone | Connected foundation — shared diagnostics, configuration, Wi-Fi, and LAN Web |
| Platform | AI-S3 (ESP32-S3-DevKitC-1 header compatible) / ESP32-S3-WROOM-1-N16R8 / pinned ESP-IDF |
| Hardware record | `HARDWARE_POC.md` |
| Normative language | English |

## 1. Purpose

This specification covers behavior, constraints, data contracts and acceptance tests for
**Enenra**, a standalone ESP32-S3 indoor monitor with network support. “PoC iteration 1” identifies
earlier sensor and local operation requirements. They still
apply unless a later requirement or revision note explicitly supersedes them.

The station validates and normalizes sensor readings and selects one source for each quantity.
It evaluates indoor conditions independently and displays the results and overall Room condition locally.

Only this specification defines product requirements. Other documents apply only where
a requirement explicitly references them. This release includes Wi-Fi, LAN Web, MQTT telemetry and weather.
The remaining proposals in `ROADMAP.md` are deferred.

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
| PROD-011 | Local presentation shall serve two interaction roles: an ordinary room viewer who need not understand sensor models, protocols, or source selection, and a technical owner/maintainer who needs access to measurements, provenance, quality, device health, configuration, and recovery. The same person may assume both roles. The main summary shall prioritize the viewer role, while details and system/diagnostics shall preserve the maintainer role. |
| PROD-012 | The primary standalone local journeys shall let a user: determine the current overall condition and whether action is needed at a glance; identify the dominant reason and evaluator-produced action; distinguish environmental attention from device/data failure; inspect current measurements, age, quality, provenance, and device health; and reach the diagnostics, recovery, and configuration functions required for standalone operation. These journeys shall not require a working network or external service. |
| PROD-013 | The connected product profile shall provide built-in 2.4 GHz Wi-Fi and an MCU-appropriate LAN Web interface plus runtime-optional MQTT telemetry and freshness-aware external weather without making local acquisition, evaluation, display, diagnostics, or recovery depend on any network or external service. These product services shall remain in the maintained firmware composition; absence of station credentials and disabled MQTT/Weather settings control runtime behavior rather than select another build variant. |
| PROD-014 | The local display shall remain the primary glance-oriented room presentation and shall expose only bounded local controls plus diagnostics/recovery appropriate to the selected input hardware. LAN Web shall provide the complete enabled runtime-setting registry, inventory/maintenance/diagnostic workflows, and a read-only main-status page that preserves the same environmental and device-health semantics as the local main screen. |

### 2.2 Users and operating context

The reference station is a personal/DIY project owned and maintained by technically capable home users and
enthusiasts and intended for eventual open-source publication. Ordinary local viewing may include other
room occupants who are not expected to understand the sensor hardware or firmware architecture. The same
person may act as both viewer and maintainer. Commercialization, serial production, certification, and
regulatory or medical claims are not planned. It is not a safety instrument, certified reference
instrument, occupational exposure monitor, emergency-warning system, or control system. Its measurements,
assessments, and actions are informational and shall not be the sole basis for decisions affecting health,
safety, people, or property. The [project license](../README.md#license) permits commercial use.
The [safety and use disclaimer](../DISCLAIMER.md) applies to the experimental station.

The codebase shall nevertheless be structured as maintainable, reusable product-quality firmware rather than a throwaway demonstration. It shall support build-time product and hardware profiles without becoming a runtime plugin platform.

### 2.3 Current release boundary

The current connected standalone iteration includes the completed PoC foundation plus:

- conforming drivers and bring-up coverage for the available I2C sensor set;
- local acquisition, validation, source selection, and evaluator algorithms;
- local presentation through the selected Waveshare 29318 display/input profile; bounded serial diagnostics remain a bring-up surface;
- settings needed to exercise the standalone device; hardware/build selections use Kconfig and a board profile, while accepted inventory and every enabled user-configurable value use persistent application storage independently of RTC validity and the exact minimal runtime-settings set remains open;
- diagnostics, bounded persistent state required by enabled drivers/settings, and USB development flashing/recovery; environmental measurements, trends, histories, logs, and diagnostic-event rings are never periodically persisted.
- built-in 2.4 GHz station-mode Wi-Fi with bounded first-time/recovery provisioning;
- DHCP and static IPv4 configuration, configurable time synchronization, and network diagnostics;
- a local Web status/configuration/diagnostic/maintenance client reachable through the configured LAN or
  the device's captive-access network over the same presentation-independent contracts;
- a fixed-capacity volatile 24-hour trend history over selected canonical environmental metrics for the
  local Web client and the selected display profile;
- optional MQTT telemetry and owner-selectable Open-Meteo, WeatherAPI.com or Yandex weather behind
  a common project-owned contract.

This iteration does not include Home Assistant discovery, network OTA distribution, a whole-station backup
battery, long-term or persistent local trend/history storage, a cloud management relay, automatic
router/NAT configuration, or Internet-facing hosting. Candidate behavior for those capabilities remains
non-normative in `ROADMAP.md`.

Sensor-driver and pipeline work shall not depend on the selected display or touch controller. The display/input choice remains replaceable through project-owned interfaces.

### 2.4 Out of scope for the current iteration

- industrial, outdoor, medical, or safety-certified measurement;
- sensor interfaces other than I2C;
- Zigbee and other alternative transports;
- cloud service, MQTT broker, home-automation server, remote-access relay, or dynamic-DNS service implementation;
- Home Assistant discovery and network OTA firmware distribution;
- battery/charger integration and sleep-oriented power profiles;
- unbounded or long-term environmental history on the device;
- persistent local environmental history, trend, log, or diagnostic-event storage;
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
| Accepted inventory | Persisted authoritative set of physical sensors established automatically by first enrollment or explicitly accepted after a later rescan and used as the expected hardware set during startup reconciliation. |
| Capability | Static contract for a measurable or derived quantity, including canonical identifier, type, and unit. |
| Source capability descriptor | Immutable producer contract joining one driver source to one capability, including value type, freshness, and evidence reference. Device-specific validation and initial quality remain producer-owned. |
| Source preference | Ordered build-time product-composition policy for one capability. Earlier tiers are preferred; explicitly equivalent entries are permitted only for alternatives that cannot coexist as runtime instances. |
| Driver input | A canonical or derived metric supplied by common orchestration to a driver for a declared manufacturer-supported compensation or calibration purpose. It is not a direct driver-to-driver connection. |
| Driver input descriptor | Immutable source-independent declaration of an input capability, its purpose, requiredness, accepted quality/domain, freshness bound, and minimum application interval. |
| Raw metric | A validated measurement associated with one driver instance before source selection. |
| Canonical metric | The selected device-level value for one capability. |
| Derived metric | A value calculated from canonical or other derived metrics. |
| Diagnostic metric | A value describing device/component health rather than the environment. |
| Configuration registry | Presentation-independent catalog and transaction boundary for every enabled runtime setting, including type, validation, default, sensitivity, disclosure level, mutability, and restart semantics. |
| Volatile trend history | Fixed-capacity RAM-only reduction of selected canonical metrics from complete `StationModel` generations. It is neither evaluator state nor persistent environmental history and may be lost completely on reset or power loss. |
| Private Web API | Documented implementation contract used by the firmware-bundled Web client. It is not a supported external integration API and carries no compatibility or independent versioning promise. |
| Ordinary/Expert disclosure | Web presentation modes over the same owner authority: ordinary mode hides advanced settings by default, while expert mode reveals them. They are not separate user roles or permission levels. |
| Secret | A credential or token whose value may be supplied or replaced by an authorized client but shall not be returned by configuration, diagnostic, ordinary log, export, or status interfaces. `NET-007` defines the sole current exception for deliberate local DEBUG disclosure of one volatile captive passphrase. |
| Weather snapshot | A bounded external-context record containing provider/source identity, values, acquisition time, freshness/expiry, and typed failure state; it is not a local sensor measurement. |
| Quality | Machine-readable state describing whether a metric is valid, usable with a caveat, stale, invalid, or unavailable. |
| Aggregator | Component that deterministically selects a canonical source for each capability. |
| Evaluator | Component that consumes metrics and produces derived metrics or recommendations. |
| Room condition | Human-facing meaning of the station-owned ordinal `overall_attention` result. It summarizes where attention is needed across enabled indoor-environment domains and is not an AQI, IAQI, safety score, exposure limit, guideline result, or compliance result. |
| External reference projection | Optional separately identified result that follows a specific published index or pollutant-guideline scheme, revision, coverage, units, time bases, and calculation contract. |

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

network service
  -> external provider adapter
  -> bounded external-context snapshot
  -> presentation adapter or explicitly declared evaluator input

authorized configuration client
  -> shared configuration registry/transaction service
  -> validated active or pending persistent generation

canonical or derived metric
  -> bounded driver-input orchestration
  -> manufacturer-supported runtime compensation input
```

| ID | Requirement |
|---|---|
| ARCH-001 | Display and evaluator components shall not access sensor registers or concrete driver implementations directly. |
| ARCH-002 | Drivers shall not implement UI rendering, downstream publication, cross-sensor source selection, product-level indoor-environment assessment, or an external reference projection. |
| ARCH-003 | Sensor-driver families and the temporary OLED presentation adapter shall be selectable at build time through ESP-IDF configuration. HMAC-backed project-NVS protection shall remain an independent security build profile rather than a functional module selector. |
| ARCH-004 | Disabling a sensor driver or the temporary OLED adapter shall exclude its implementation and inactive registrations from the configured firmware image where supported by the toolchain. RGB, history, network, Web, diagnostics, configuration, inventory, and the other current product services shall be mandatory and shall not expose functional inclusion settings. |
| ARCH-005 | Firmware extensions shall be statically linked; the product shall not load executable modules at runtime. |
| ARCH-006 | Runtime buffers, queues, registries, and histories shall have explicit finite bounds. |
| ARCH-007 | Adding an environmental sensor type for already modelled capabilities shall require a driver provider, runtime driver, capability mapping, registry entry, build option, tests, and documentation; it shall not require sensor-specific changes to discovery orchestration, the scheduler, aggregator, evaluators, or UI. Introducing a new canonical capability is a product-contract change and shall additionally follow the assessment-disposition gate in `EVAL-014`/`AQI-020`; capability-semantic catalogue/profile changes are not sensor-model branches. |
| ARCH-008 | Product behavior shall not depend on an unbounded background task or unbounded dynamic allocation. |
| ARCH-009 | Core, driver framework, device/capability/metric/evaluator registries, aggregator, pipeline infrastructure, and configuration framework shall be mandatory build components. |
| ARCH-010 | Sensor drivers and the temporary OLED adapter shall be statically registered and removable from a build through ESP-IDF/Kconfig configuration. Runtime configuration shall not be represented as another product-module build matrix. |
| ARCH-011 | The project shall use one mono-repository for firmware, components, tests, and documentation; new support shall be delivered through source changes and a firmware release, not downloadable runtime modules. |
| ARCH-012 | Deprecated drivers may remain in the repository but shall be disabled in maintained release profiles when they are no longer recommended hardware. |
| ARCH-013 | PoC code shall use the same explicit component, driver, data, and test boundaries intended for the continuing platform; hardware-specific bring-up shortcuts shall not bypass those contracts. |
| ARCH-014 | Project-owned production firmware shall use fixed-capacity ownership and shall not directly use dynamic-allocation APIs, owning dynamic standard-library facilities, recursion, or dynamically created recurring RTOS objects. Any unavoidable allocation inside ESP-IDF or a pinned dependency shall be isolated behind an adapter, bounded where configurable, and included in resource evidence for the affected build profile. |
| ARCH-015 | Fixed-capacity intermediate storage shall have one explicit owner. A processing stage may expose a bounded non-owning view with a documented lifetime when that avoids duplicating the same maximum-capacity data without changing observable behavior. |
| ARCH-016 | Project-owned subsystem boundaries shall apply the SOLID principles in an embedded-appropriate form: types shall have cohesive responsibilities; consumers shall depend on narrow project-owned abstractions at replaceable or hardware-dependent seams; implementations of one contract shall preserve the same ownership, lifetime, status, and timing semantics; and adding a conforming implementation shall not require model-specific branches in common consumers. Composition is preferred. Inheritance shall be limited to substitutable interfaces or documented shared invariants; concrete polymorphic implementations shall be `final` unless further inheritance has an accepted need. These rules shall not introduce RTTI, dynamic ownership, or speculative abstraction. |
| ARCH-017 | Engineering decisions shall optimize, in order, for: correct conformance to accepted behavior and contracts; clear, cohesive, maintainable design with minimal accidental complexity; and bounded, evidence-backed embedded resource efficiency. Named principles and patterns, including SOLID, are review tools rather than independent deliverables. A refactor or abstraction shall not be accepted solely to satisfy a principle, and any added indirection, code size, memory, or runtime cost shall have a concrete current need and evidence proportional to that cost. Proposed MCU resource effects shall first be bounded by a theoretical estimate of static storage, operations and cadence, ownership/stack, and dependency closure. Target variants and exact measurements shall be required when that estimate approaches a budget, remains materially uncertain or nonlinear, affects physical behavior, or forms part of final acceptance. Resource optimization shall not weaken behavior, contracts, diagnostics, or testability. |
| ARCH-018 | The core shall expose one current, presentation-neutral, fixed-capacity station view containing its monotonic creation time, the capability set expected from the accepted inventory, an identity and current health record for every accepted device including an explicit missing/unavailable state, at most one canonical metric for each included capability, and evaluator-produced attention/action output. Assembly shall preserve metric quality, reason, timestamp, provenance, and catalog-resolved units; shall keep device health separate from environmental attention; and shall reject invalid, duplicate, or over-capacity input without publishing a partial view. Inventory enrollment/replacement transactions, display layout, navigation, formatting policy, raw competing measurements, settings, and maintenance actions shall remain outside this current-view contract. |
| ARCH-019 | Each configured firmware build shall derive the compile-time capacities of its statically composed sensor path from machine-checked metadata owned by the enabled driver components. The derived profile shall cover provider references, possible runtime driver instances, registered source descriptors, driver-input bindings and external producers, and live-device records; it shall not reserve an unrelated product-wide maximum. The build shall reject missing or inconsistent driver metadata, and compilation/linking shall remain the final guard that the resulting fixed-storage image fits the selected target. A runtime topology exceeding the configured profile shall still produce an explicit capacity error rather than an out-of-bounds write or silent omission. Initial enrollment and explicit controlled rescan shall expose the complete compiled provider set. Ordinary startup with a valid accepted inventory shall register or activate only providers required by that inventory. |
| ARCH-020 | Local presentation and any other product-level consumer of current station state shall consume the latest complete atomically published `StationModel` generation as the sole current-state boundary. It shall not independently join driver records, raw metrics, canonical metrics, or evaluator results. `StationModel` owns the assembled result and publication generation; acquisition, validation, source selection, and evaluation remain responsibilities of their existing stages. |
| ARCH-021 | Product current-state output adapters shall be treated as statically composed subscribers to complete `StationModel` generations. Local display/UI, the on-board RGB LED, Web status, and MQTT publishers are examples of such subscribers; output-specific projection, formatting, transport, rate limiting, and retry remain adapter-owned. Functional build selection remains limited by `ARCH-003`/`ARCH-004`, while an included service may still be runtime-disabled by its accepted configuration contract. Notification shall not transfer model ownership, expose a partial generation, perform unbounded or blocking output inline with publication, or require runtime plugin discovery or dynamic allocation. A subscriber may coalesce superseded generations when its product contract requires only the latest current state. |
| ARCH-022 | When a sensor manufacturer publishes an official maintained implementation, each supported driver shall record and review a pinned revision alongside current product documentation, covering identity, framing/checksums, conversion/compensation, ranges, timing, lifecycle, status/error access, maintenance, and persistence. Material differences shall be corrected or documented as deliberate project policy. Component taxonomy shall follow the manufacturer's current product-family classification even when the PoC initially supports only a positively identified subset of that family; the component shall enumerate the actually supported models and model every supported variant's capabilities, limits, timing, identity, and maintenance explicitly. Variants may deliberately collapse to one family-level runtime identity and source contract only when the official protocol cannot distinguish them and every documented difference is irrelevant to maintained behavior, quality, validation, lifecycle, maintenance, and product preference; that equivalence and the resulting non-claim shall be explicit. Shared registers or project code reuse shall not invent a family absent from manufacturer taxonomy; such a component name shall identify the supported product or products. An official implementation used only as research evidence shall not become a linked dependency or incorporated code without the normal dependency, resource, and license review. |
| ARCH-023 | Local display, LAN Web, and any later configuration client shall invoke one presentation-independent configuration registry and transaction service. No client shall duplicate defaults, validation, dependency rules, persistence, restart semantics, or secret classification. |
| ARCH-024 | A remote weather implementation shall be an infrastructure input adapter behind a project-owned provider interface. It shall publish a bounded freshness- and provenance-bearing weather snapshot, shall not implement `ISensorDriver`, enter accepted hardware inventory, or replace a local canonical metric, and shall not put HTTP/provider types into core data contracts. |
| ARCH-025 | LAN Web shall be both a current-state output subscriber and an authorized command/configuration client. Its status projection shall consume complete published models/snapshots; its state-changing handlers shall call the same owning configuration, inventory, maintenance, and recovery services used by local presentation rather than mutate subsystem state directly. |
| ARCH-026 | The firmware-bundled Web client shall use one documented private HTTP API shared by LAN and captive access. The API is an implementation boundary, not a supported external integration surface: it shall have no independent compatibility/versioning promise, and firmware routes plus bundled client shall change and be tested as one release unit. Unsupported third-party access shall not expand product scope or constrain later route/schema changes. |
| ARCH-027 | The mandatory volatile trend-history service shall consume only complete atomically published `StationModel` generations and expose bounded non-owning snapshots to presentation adapters. It shall not read drivers/raw competing metrics, influence aggregation/evaluation/current publication, own Web/display formatting, use evaluator-local windows, or periodically persist measurements. Its presence shall not make core or evaluator correctness depend on history state or availability. |
| ARCH-028 | The maintained dual-core target shall explicitly separate network-servicing tasks on CPU0 from the lifetime station task on CPU1. The local GUI shall use one separate CPU1 task at lower priority than the station, consume complete snapshots, and perform rendering/transport outside station publication. Sensor drivers shall not gain private tasks. Existing-task placement and priorities are fixed implementation policy in `DEC-175`; SDK callbacks and shared buses/memory are not independent merely because tasks have affinity. DNS/socket/TLS/HTTP progression for Weather shall execute only in the bounded static CPU0 worker specified by `WTHR-013`; request pacing, freshness, retry, and snapshot publication remain station-owned. MQTT's potentially blocking SDK lifecycle/publication calls shall execute in one static CPU0/priority-4 owner worker behind bounded latest-only commands, one immutable pending payload and generation-tagged completion; the station retains pacing/model/retry authority, and the worker exposes stack/placement evidence. Any other expensive service work moved into another task requires measured latency evidence and a separately reviewed bounded ownership contract. |

## 5. Hardware and platform requirements

### 5.1 Controller and framework

| ID | Requirement |
|---|---|
| HW-001 | The PoC reference profile shall use an ESP32-S3-WROOM-1-N16R8 module on the owner-identified AI-S3 development carrier, whose header pinout is compatible with ESP32-S3-DevKitC-1. AI-S3-specific fixed connections and verified GPIO availability shall be recorded in the board profile and `HARDWARE_POC.md`. |
| HW-002 | The target build shall use the exact ESP-IDF release selected in the firmware manifest and the toolchain prescribed by that release. SDK and toolchain updates shall follow the dependency review and verification workflow. |
| HW-003 | The board profile shall centrally define pin assignments, bus instances, peripheral controllers, memory sizes, and hardware revision. |
| HW-004 | The firmware shall expose a stable device identifier and board/firmware version information. |
| HW-005 | The PoC reference controller profile shall provide 16 MiB Quad SPI flash and 8 MiB Octal SPI PSRAM. The maintained ESP-IDF profile shall run that PSRAM at its specified 80 MHz maximum; experimental Octal 120 MHz operation is excluded. |

### 5.2 Sensor bus

| ID | Requirement |
|---|---|
| HW-010 | Environmental sensors in PoC iteration 1 shall communicate over I2C through one common bus service. |
| HW-011 | Application components shall not access the I2C peripheral directly. |
| HW-012 | Bus number, SDA, SCL, clock rate, and timeout shall be board-profile parameters. |
| HW-013 | The I2C service shall serialize transactions and report timeout, NACK, and bus-recovery outcomes to diagnostics. |
| HW-014 | The AI-S3 sensor bring-up profile shall use one shared I2C bus with SDA GPIO5 and SCL GPIO6 and with sensors connected before power-up. Runtime hot-plug, multiplexers, and per-sensor power switching are outside PoC scope. The SCD30 endpoint-specific clock and clock-stretch/transaction bounds are fixed in `SCD30-002`; common pull-up ownership, populated-bus acceptance, default endpoint timing, and software bus recovery remain board-profile selections (`Q-HW-005`, `Q-HW-008`). |
| HW-015 | The PoC shall not require multiple physical instances of the same sensor model. Different supported models may coexist when their addresses and electrical requirements are compatible. |
| HW-016 | The maintained ESP32-S3 profile shall assign general-purpose I2C controller 0 exclusively to the environmental-sensor bus and controller 1 exclusively to a physically separate local-system bus for selected RTC, ambient-light, touch-input, and comparable board-owned peripherals. The two roles shall use independent ESP-IDF bus handles and serialization/recovery domains; failure or blocking behavior on one physical bus shall not directly occupy the other controller. |
| HW-017 | I2C controller number shall not imply one bus-wide speed class. Each selected endpoint shall define a supported SCL rate no greater than 400 kHz, and the bus electrical profile shall support its fastest enabled endpoint. The current sensor bus retains its 100 kHz default and SCD30-specific 50 kHz exception. The maintained local-system profile shall use I2C1 with SDA GPIO15 and SCL GPIO7; its temporary SSD1306-compatible endpoint shall use 400 kHz and its DS3231 endpoint shall use 100 kHz, while a selected touch endpoint may use up to 400 kHz only after the populated electrical profile passes that rate. The bus shall be instantiated only when at least one selected local-system peripheral owns its capacity and lifecycle requirements. |

### 5.2.1 Local-system ambient light

| ID | Requirement |
|---|---|
| LIGHT-001 | The maintained profile shall support the selected VEML7700 on I2C1 GPIO15/GPIO7, 7-bit address `0x10`, at 400 kHz with bounded transactions. Its positive `ENENRA_DRIVER_VEML7700` selection shall exclude the driver when disabled. This board peripheral shall not implement an environmental provider, enter accepted inventory, consume environmental capacities, or publish canonical/evaluator/history/MQTT room metrics. |
| LIGHT-002 | Initialization shall read the documented device/address ID (`0xC481`), configure gain 1/4 and 100 ms integration with interrupts and power saving disabled, and verify configuration readback. ACK or a plausible light value alone shall not identify the device. Unknown IDs shall remain diagnostic without a permissive fallback. |
| LIGHT-003 | Acquisition shall use fixed storage, no new task, and at most one bounded I2C transaction per service step. After a conservative 203 ms settling interval, read ALS once per second. Preserve fractional lux using the current Vishay resolution and low-gain high-light correction. Raw zero is valid darkness; full-scale is a saturated lower bound, not a communication or device failure. No adaptive range, calibration, filtering, history, or NVM writes are required by this profile. |
| LIGHT-004 | Shared diagnostics shall expose disabled/initializing/operational/unavailable state, ID evidence, latest raw/lux sample and monotonic age, saturation, current error, and retained boot-lifetime last-failure/count evidence. A current sample requires operational state and age no greater than three seconds. Errors invalidate current availability without replacing the retained last sample by zero; retry device-local initialization every 30 seconds, without resetting either bus or an environmental sensor. |
| LIGHT-005 | Web diagnostics shall render this peripheral separately from environmental devices, including explicit human labels and lux units. Absence/failure shall not change room assessment or RGB/OLED semantics. Automatic brightness and night-mode policy remain separately gated by `Q-UI-006`/`Q-CFG-002`; merely selecting the light driver shall not enable either behavior. |

### 5.3 Presentation hardware, USB, and indicators

| ID | Requirement |
|---|---|
| HW-020 | The maintained local-display target shall be the Waveshare 3.5-inch Capacitive Touch LCD module, product 29318, in portrait 320 by 480 orientation, using its ST7796S SPI display controller and FT6336U I2C touch controller. Its integrated microSD slot shares the display SPI bus. Positive LCD, four-corner touch, and read-only card access establish the hardware path but do not establish the final GUI, buffer placement, artwork, interaction, or assembled-product acceptance. The temporary SSD1306-compatible output in `HW-027` remains an independent development adapter. |
| HW-021 | A later display implementation shall be replaceable through explicit display/input interfaces; application screens shall not depend directly on controller commands or board GPIO assignments. |
| HW-022 | Sensor-driver and pipeline bring-up acceptance shall use bounded serial diagnostics and shall not depend on display or touch availability. |
| HW-023 | The selected display/input module shall remain explicit in the board profile, SRS, and hardware acceptance plan. Replacing it requires a new controller, wiring, resource, interaction, and physical-acceptance decision rather than a presentation-layer alias. |
| HW-024 | The AI-S3 PoC reference profile shall use the native ESP32-S3 USB connector for ESP-IDF flashing, serial monitoring, and ROM recovery. The CH343P USB-to-UART connector is an optional alternate path and is not required for PoC acceptance. |
| HW-025 | The maintained AI-S3 PoC profile shall drive its single on-board WS2812B-compatible RGB pixel from GPIO48. The RGB output shall remain part of the mandatory product composition and shall be treated as the local product-status output defined by `UI-020`/`UI-025`, not as a debug-only indicator. GPIO47 shall not be used for that LED in the maintained profile. |
| HW-026 | The maintained headless development profile shall configure the ESP-IDF console UART and serial monitor at 576000 baud so the complete bounded all-DEBUG stream does not make the diagnostic transport the primary bottleneck. Native USB Serial/JTAG monitoring is not throughput-limited by this UART baud setting. |
| HW-027 | The connected four-pin SSD1306-compatible 128 by 64 monochrome OLED shall remain an optional, ordinary-profile-disabled development adapter on local-system I2C1 GPIO15/GPIO7 at 400 kHz. The module marking `0x78` shall be treated as its 8-bit write address and `0x3C` as the 7-bit endpoint address. A positive build flag shall include it when explicitly requested; absence or failure of this development display shall be non-fatal, shall not enter environmental sensor discovery/inventory, and shall not change metric availability or device-health semantics. |
| HW-028 | The maintained AI-S3 profile shall reserve GPIO8 for a dedicated active-low project-data factory-reset input. The physical control shall connect GPIO8 momentarily to ground; the pinned ESP-IDF bootloader shall enable the internal pull-up while evaluating the input. GPIO8 shall not be reused by the selected display, touch, sensor/system buses, RGB, USB/UART, PSRAM, or debug interfaces in that profile. The three-second continuous-hold confirmation in `CFG-006` is the debounce contract; an external debounce capacitor is not required for the maintained development wiring. |
| HW-029 | The final carrier shall power the selected removable-storage/display module through a dedicated current-limited high-side switch or eFuse whose hardware default is off. Because the selected Waveshare module does not expose a separate card supply, this boundary may isolate the complete display module. A shorted or failed card shall be allowed to make display, touch, and storage unavailable but shall not brown out or reset the MCU, environmental sensors, RTC, or network subsystem, exceed the upstream rail/connector rating, or be back-powered through SPI/control GPIOs while isolated. Chip selects shall have hardware-inactive defaults and MCU pins shall remain non-driving until the switched rail is valid. The exact device, current threshold, fault indication, discharge behavior, and downstream capacitance shall be selected from measured valid-display/backlight/touch/card startup and peak demand under `Q-HW-015`, not copied from the failed-card incident. |

### 5.4 Power and physical environment

| ID | Requirement |
|---|---|
| HW-030 | The baseline product shall use stationary USB power. |
| HW-033 | PoC development shall use an open breadboard/bench assembly. After the final display/enclosure arrangement exists, thermal coupling and airflow receive the qualitative A/B acceptance observation in `TEST-023`; no assembled-product accuracy guarantee is created. |
| HW-034 | PoC operation is limited to ordinary controlled indoor development conditions and the published operating limits of every enabled module; no separate product environmental rating is claimed. |

### 5.5 Wall-clock source

| ID | Requirement |
|---|---|
| HW-040 | The final local PoC profile shall include an external DS3231-family RTC at I2C address `0x68`, powered from 3.3 V and backed independently so it can retain civil time across controller reset and ordinary station power loss. The ordered mini-module shall not enter the maintained hardware profile until its actual IC marking, backup-cell chemistry, charging topology, pull-ups, 3.3 V logic levels, and retention behavior pass `TEST-027`; seller imagery or a nominal 3.3/5 V compatibility claim is not acceptance evidence. No RTC interrupt, square-wave, or 32.768 kHz output is required by PoC iteration 1. |
| HW-041 | Monotonic time shall remain authoritative for scheduling, ordering, freshness, timeout, retry, and hysteresis. Wall time shall be used only for displayed/calendar timestamps, scheduled presentation behavior, and persistent records whose own explicit contract makes civil age semantically necessary. Accepted inventory, user configuration, display/network/profile settings, and ordinary component-owned state shall neither require valid wall time nor become invalid when wall time is absent or corrected. RTC absence or invalid wall time shall be reported without stopping independent environmental acquisition. |
| HW-042 | Each concrete RTC driver shall own its device-specific register decoding, coherence, oscillator/status-bit interpretation, and calendar validation and shall expose only a project-owned normalized wall-clock sample plus operational status `unavailable`, `invalid`, or `valid`. The common wall-clock service and its consumers shall not interpret DS3231 BCD, `OSF`, century, weekday, or register-layout details. For DS3231, `unavailable` means that the configured endpoint cannot be read; `invalid` means that a coherent read has `OSF=1` or does not decode to a structurally valid calendar; and `valid` requires a coherent read, `OSF=0`, and a structurally valid calendar. That calendar requires valid BCD digits; seconds and minutes in `00..59`; a valid 12-hour or 24-hour representation; month `1..12`; and an existing day for the decoded month/year, including leap-year handling. The DS3231 day-of-week field shall not be required to agree with the date because it is user-defined; software may derive it from the date. `Valid` does not prove that a person or external reference originally set the correct civil time. An RTC driver is a system-peripheral driver and shall not implement the environmental `ISensorDriver` contract or enter sensor discovery/inventory. |
| HW-043 | RTC validity shall remain independent of accepted inventory and shall introduce no project-owned persistent trust/synchronization marker. At boot, a valid RTC value shall seed the MCU system wall clock. The seeded wall clock may remain usable for the rest of that boot if the RTC later becomes unavailable, while RTC device health remains separately visible; a later reset without RTC, NTP, or manual input loses that wall-clock value. Successful NTP or explicit manual synchronization shall update the MCU wall clock and RTC, clear `OSF`, and verify the written calendar by readback before reporting `valid`. Firmware build time shall not establish operational validity. The RTC shall store UTC; local date/time and scheduled presentation shall apply a valid configured time-zone policy outside the RTC adapter. |

## 6. Initial sensor support

### 6.1 Driver support matrix

“Supported” means that the firmware distribution contains a conforming driver. It does not mean that every build profile or physical station contains the sensor.

| Sensor | Interface | Required output capabilities | Declared input direction | Initial status |
|---|---|---|---|---|
| Sensirion SCD40 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Optional runtime `atmospheric_pressure`; ambient-temperature `calibration_reference` only for a separately authorized offset procedure | Supported by the SCD4x family driver |
| Sensirion SCD41 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Optional runtime `atmospheric_pressure`; ambient-temperature `calibration_reference` only for a separately authorized offset procedure | Supported by the SCD4x family driver; hardware verified |
| Sensirion SCD42 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Optional runtime `atmospheric_pressure`; ambient-temperature `calibration_reference` only for a separately authorized offset procedure | Supported by the SCD4x family driver using the official legacy product profile |
| Sensirion SCD43 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Optional runtime `atmospheric_pressure`; ambient-temperature `calibration_reference` only for a separately authorized offset procedure | Supported by the SCD4x family driver |
| Sensirion SCD30 | I2C | `carbon_dioxide`, `temperature`, `relative_humidity` | Optional runtime `atmospheric_pressure` | Supported driver |
| Sensirion SPS30 | I2C | `pm_mass_concentration_1_0`, `pm_mass_concentration_2_5`, `pm_mass_concentration_4_0`, `pm_mass_concentration_10`, `pm_number_concentration_0_5`, `pm_number_concentration_1_0`, `pm_number_concentration_2_5`, `pm_number_concentration_4_0`, `pm_number_concentration_10`, `typical_particle_size` | None in the initial profile | Supported driver |
| Bosch BME280 | I2C | `temperature`, `relative_humidity`, `atmospheric_pressure` | None in the initial profile | Explicitly supported by the combined BME280/BMP280 component |
| Bosch BMP280 | I2C | `temperature`, `atmospheric_pressure` | None in the initial profile | Explicitly supported by the combined BME280/BMP280 component |
| Bosch BMP58x (BMP580/BMP581) | I2C | `temperature`, `atmospheric_pressure` | None | Common positive-ID profile under `BMP58X-001`–`005` |
| Sensirion SGP30 | I2C | `total_volatile_organic_compounds`, `equivalent_carbon_dioxide` | Optional runtime derived `absolute_humidity` | Supported driver |
| Sensirion SGP40 / SGP41 | I2C | `voc_index`; SGP41 additionally `nox_index` | Optional paired canonical temperature and relative humidity | Accepted family implementation |
| Sensirion SHT4x (SHT40/SHT41/SHT43/SHT45) | I2C | `temperature`, `relative_humidity` | None in the maintained profile | Supported as one family-level source; the wire protocol does not identify the accuracy variant |
| Sensirion SVM41 | I2C | — | — | Excluded from PoC iteration 1 |

The available bring-up hardware consists of SCD41, SCD30, SPS30, SGP30, one owner-reported SHT45 module, and one breakout sold/marked as BME280/BMP280. The Bosch chip variant shall be established by a positive chip-ID probe rather than the breakout silkscreen or photo. PoC development may use the entire set to exercise discovery, competing sources, and alternative drivers. There is no production BOM. Maintained profiles shall be able to enable accessible sensor alternatives and disable older or lower-quality drivers without removing them from the source tree. SCD30 and one positively identified SCD4x variant are alternative true-CO2 implementations, although both may be present on a development/test topology. Supporting SCD40, SCD42, and SCD43 in software does not claim physical verification without the corresponding hardware. SHT40, SHT41, SHT43, and SHT45 share the maintained SHT4x commands, output capabilities, conversion, and source domain. Because the protocol exposes no product ID and the serial has no documented model encoding, firmware identity, provenance, and source preference shall remain `SHT4x` rather than assert an accuracy variant.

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
| DISC-009 | When a valid accepted inventory exists, startup discovery shall compare the found inventory with it and classify missing, new, and replaced devices. |
| DISC-010 | A device that is new or replaced relative to an existing valid accepted inventory shall not silently become part of the accepted hardware profile. The user shall be shown the mismatch and shall explicitly accept or reject the proposed inventory through the local system/diagnostics workflow. Initial enrollment under `DISC-015` is the only automatic-acceptance exception. |
| DISC-011 | The last authoritative accepted inventory shall survive power loss and shall not be overwritten merely because a startup scan finds a device missing, new, or replaced. |
| DISC-012 | A missing accepted device shall retain its inventory record, enter device state `unavailable`, invalidate only its own current source candidates, and create a persistent user-visible hardware-fault diagnostic. Independent sensors and fallback source selection shall continue to operate. |
| DISC-013 | Driver recovery may restore communication with the same identified physical device without rebuilding the topology. A different or newly appearing identity shall require explicit controlled rediscovery and the inventory-acceptance workflow. |
| DISC-014 | The common identity contract shall provide an allocation-free, self-contained, discriminated manufacturer-serial value with capacity for the longest supported representation, currently at least 32 bytes for SCD30. Copying a driver identity shall preserve the complete serial and shall not retain a view into another object's storage. |
| DISC-015 | When no accepted-inventory record exists, including after factory reset, startup shall expose the complete compiled provider set, perform one complete bounded discovery, and atomically store the complete positively identified result as the first accepted inventory without user confirmation. The result may be empty. Devices accepted by this enrollment may participate in the same startup after the record is stored successfully. |
| DISC-016 | An absent inventory record shall be distinguishable from a present but unreadable, corrupt, incompatible, or failed record. Only absence shall trigger automatic initial enrollment. Any other inventory-storage failure shall be reported and shall enter a bounded recovery/setup state without silently replacing the stored record from the current scan. |
| DISC-017 | Ordinary startup with a valid accepted inventory shall expose only the compiled providers required to probe and instantiate that expected hardware. An accepted device whose driver is unavailable in the current build shall remain an explicit profile/device-health fault rather than disappearing from the accepted record. |
| DISC-018 | An explicit local rescan shall quiesce affected acquisition, temporarily expose the complete compiled provider set, perform bounded positive discovery, and present the difference from the accepted inventory on the system/diagnostics surface. Runtime hot-plug shall not trigger this operation automatically. |
| DISC-019 | Accepting a rescan result shall atomically replace the complete accepted-inventory record and rebuild the affected runtime topology and dependency graph. Rejecting or abandoning it shall preserve the previous accepted record. Until acceptance, a new or replacement identity may be shown in diagnostics but shall not supply canonical metrics or evaluator inputs. |

Revision note (2026-08-20): `ARCH-019`, `DISC-009`, and `DISC-010` were refined and `DISC-015`
through `DISC-019` were added to distinguish automatic first enrollment from later explicit hardware
replacement, corrupt storage, and inventory-filtered provider activation (`DEC-089`).

### 6.3 Driver contract

The common driver boundary consists of a statically registered provider contract used for safe matching and instance creation, and one runtime driver contract used by discovery, scheduling, diagnostics, maintenance, and the measurement pipeline. Sensor-specific register protocols and vendor data types remain behind this boundary.

| ID | Requirement |
|---|---|
| DRV-001 | Every driver shall expose identification, initialization, capability enumeration, measurement acquisition, state, diagnostics, and shutdown behavior through the common driver interface. |
| DRV-002 | Driver states shall include at least detected, initializing, operational, degraded, failed, and unavailable, with defined transitions. |
| DRV-003 | Before emitting a raw metric, a driver shall validate transport/framing and the identified device's technically admissible output domain, then classify the metric's initial quality. A manufacturer-guaranteed accuracy or performance interval nested inside the admissible output domain shall be treated as a quality boundary, not automatically as a hard validation boundary. |
| DRV-004 | A raw metric shall identify its driver instance and acquisition time. |
| DRV-005 | Manufacturer-specific calibration, cleaning, reset, and disruptive or persistent configuration operations shall be exposed as typed maintenance operations only when supported by that device. Ephemeral runtime compensation supplied through the common driver-input contract is not a maintenance operation. |
| DRV-006 | PoC iteration 1 exposed no user-invokable sensor maintenance operation. The current connected iteration shall expose only operations separately allowlisted by a later requirement with exact authorization, confirmation, prerequisites, acquisition exclusion, timeout, result, and recovery behavior; the first such operation is SPS30 manual fan cleaning under `MAINT-011`. |
| DRV-007 | Drivers shall implement bounded retry/backoff behavior and shall not block unrelated acquisition indefinitely. |
| DRV-008 | Each supported driver shall define warm-up, measurement-ready, polling, stale-data, recovery, and maintenance timing based on its device specification. The initial maintained profiles are defined in sections 6.4 through 6.8. |
| DRV-009 | Equivalent CO2 from SGP30 shall never be published under the canonical true-CO2 identifier. |
| DRV-010 | Internal temperature/humidity readings used by a multi-function sensor shall remain normal source-identified raw metrics, but product composition may rank them below a dedicated ambient sensor for that capability. For example, the maintained profile may prefer BME280 temperature over SCD4x temperature without changing either raw measurement or either driver descriptor. |
| DRV-011 | A driver may consume a manufacturer-supported external compensation or calibration reference only through its immutable declared input contract and common orchestration. It shall not read another driver, consume another source's raw metric directly, select a source, or query the aggregator/evaluator pipeline. |
| DRV-012 | The combined BME280/BMP280 driver shall distinguish the two products by a positive device identifier and shall not emit `relative_humidity` for a BMP280. |
| DRV-013 | Every runtime sensor driver shall implement the project-owned, versioned C++ abstract interface `ISensorDriver`. Discovery, scheduling, aggregation, evaluation, diagnostics, maintenance orchestration, and presentation components shall depend only on this interface and the common contracts it references, not on concrete driver types. |
| DRV-014 | Every supported sensor type shall provide a statically registered `ISensorDriverProvider` implementation that declares its supported endpoint constraints, performs a device-safe positive match, returns common identity evidence, and creates a bounded runtime driver instance only after a positive match. |
| DRV-015 | `ISensorDriver` shall expose, through common types, immutable driver/instance identity, lifecycle operations, immutable output-capability descriptors, immutable input descriptors, readiness/cadence scheduling information, bounded measurement acquisition and input application, current driver health/state, a diagnostic snapshot, supported maintenance-operation descriptors, maintenance execution, and orderly shutdown. Product source preference is not driver-owned metadata. |
| DRV-016 | Driver contracts shall use project-owned transport-independent identifiers, status/result types, monotonic timestamps/deadlines, capability descriptors, metric batches, health data, diagnostic records, and maintenance commands. The common bus result shall retain a portable transport category, the bounded attempted operation (`probe`, `write`, `read`, or `write_read`), and one bounded opaque adapter-native numeric detail without exposing ESP-IDF, FreeRTOS, third-party-library, or vendor-protocol types to drivers or upper layers. Portable driver policy shall depend only on the common category. |
| DRV-017 | Bus access, monotonic time, configuration, and persistence required by the driver shall be supplied through explicit project-owned service interfaces. A driver shall not obtain those dependencies through hidden globals. Driver output and events shall leave the driver only through the common bounded result contract. |
| DRV-018 | A driver shall advance its lifecycle/acquisition/recovery state through bounded non-blocking calls made by the common scheduler. It shall not create an unbounded private task, own the product scheduler, or call the aggregator, evaluators, or presentation components directly. |
| DRV-019 | Each driver call that can produce data or work shall return a common bounded result containing the operation status and, where applicable, a non-owning bounded view of zero or more validated raw metrics, bounded diagnostic/events, and the next monotonic action deadline. Metric storage shall remain owned by the driver and valid until its next non-const lifecycle, acquisition, input, maintenance, or shutdown call; common orchestration shall consume the view before that call and shall not retain it as metric ownership. A driver-specific failure shall be mapped to a common error category plus bounded typed diagnostic context. |
| DRV-020 | The contract shall support drivers with one or several immutable output capabilities, zero or more immutable input capabilities, differing readiness mechanisms, differing cadences, optional maintenance operations, and multi-step initialization/recovery without adding model-specific branches to an upper layer. An individual acquisition call may legitimately return no metric while a device is not ready. |
| DRV-021 | Adding a conforming driver shall require only its provider/driver implementation, capability mappings, static registry/build entries, tests, and documentation. Model-name or model-ID switch statements in discovery orchestration, the scheduler, aggregator, evaluators, or UI are prohibited. |
| DRV-022 | A reusable driver-contract conformance suite shall verify provider matching, lifecycle transitions, output/input descriptor stability, bounded acquisition and input application, malformed-response handling, timeout/NACK behavior, recovery, diagnostics, maintenance rejection when unsupported, and shutdown for every supported driver. |
| DRV-023 | Driver providers, instances, descriptors, capability views, and returned batches shall have explicit ownership and lifetime rules. Registry and instance capacities shall be finite; the interface shall not require recurring heap allocation or transfer ambiguous ownership. |
| DRV-024 | Driver lifecycle/health state and metric quality are separate contracts. A lifecycle transition shall not silently rewrite previously accepted metrics, and each newly emitted metric shall carry its own quality and reason according to section 7.2. An accepted usable metric whose stated manufacturer accuracy is not guaranteed shall not by itself count as an acquisition failure or cause recovery. |
| DRV-025 | Lifecycle, acquisition, recovery, and maintenance calls for one driver instance shall be serialized by common orchestration. A driver need not be re-entrant; concurrent access to the shared physical bus shall remain the responsibility of the common bus service. |
| DRV-026 | Every driver input descriptor shall identify a capability, purpose, optional/required status, accepted metric-quality policy, maximum input age, minimum application interval, and device-supported value domain. It shall not identify or prefer a concrete source driver. |
| DRV-027 | Common orchestration shall resolve an input from the current canonical or derived metric for the declared capability and shall supply its value, monotonic acquisition/evaluation time, quality, and complete provenance through a bounded project-owned update type. Source priority and fallback remain exclusively aggregator behavior. |
| DRV-028 | Driver input purposes shall distinguish ephemeral `runtime_compensation` from `calibration_reference`. A calibration reference shall not enter the ordinary polling dependency order or cause a calibration/configuration write without an accepted maintenance operation and its required authorization. |
| DRV-029 | All runtime-compensation inputs in the initial PoC profile shall be optional and non-blocking. A missing, stale, invalid, unavailable, out-of-domain, or otherwise ineligible input shall not prevent the sensor from measuring with its manufacturer-defined default, internal, or last safely applied behavior. |
| DRV-030 | Runtime compensation shall use only manufacturer-supported commands and value semantics. Applying an input shall not persist it to sensor non-volatile memory unless a separately authorized maintenance contract explicitly requires that write. |
| DRV-031 | A driver shall expose the current state of each declared input, including whether it is active, missing, stale, rejected, or failed to apply, plus the last successfully applied monotonic time and provenance where applicable. Input failure shall update diagnostics without being mislabeled as an environmental condition. |
| DRV-032 | The maintained input catalog shall support `atmospheric_pressure` as optional runtime compensation for SCD4x and SCD30, derived `absolute_humidity` for SGP30, and paired canonical temperature/relative humidity for SGP4x. The complete input profiles are fixed in `SCD41-007`, `SCD4X-002`, `SGP30-007`, `SCD30-007`, and `SGP4X-005`. |
| DRV-033 | An external ambient-temperature reference used to determine an SCD4x temperature offset is a `calibration_reference`, not a continuously scheduled temperature feed. Calculating or applying an offset remains a separately authorized calibration/configuration operation and is outside the completed walking skeleton. |
| DRV-034 | Changing, losing, rejecting, or applying a driver input shall not alter source preference, make a non-selected raw source canonical, or hide an accepted-inventory/device fault. |
| DRV-035 | Drivers that use the same accepted consecutive-error, bounded-recovery, and failed-reprobe policy shall reuse one project-owned fixed-capacity lifecycle controller. That controller shall not own sensor command phases, wire protocol, metric conversion, driver scheduling, or private recurring work; those cohesive device-specific responsibilities remain in the concrete driver. |
| DRV-036 | Every sensor-driver failure shall use the most specific applicable common status, operation context, and bounded numeric detail available without allocation. Known response-size, checksum, malformed-payload, non-finite/below-admissible-domain/above-admissible-domain/internally-inconsistent measurement, configuration, device-fault, transport, and lifecycle failures shall not be collapsed into a generic invalid-response category. A runtime transport failure that enters lifecycle policy shall retain the adapter-native numeric result, and a rejected complete measurement shall retain enough bounded evidence to identify the failed value without retaining the frame. `accuracy_not_guaranteed` is a non-failure quality observation and shall remain distinguishable from these rejection statuses. The lifecycle snapshot shall retain its typed failure independently of human-readable logging. |
| DRV-037 | For separate runtime configuration commands, a driver shall compare the encoded eligible value with the last successfully sent value in the current initialization. Equality returns `unchanged` without a command or changes to physical-application evidence; successful writes return `applied`. Reinitialization invalidates the comparison. Inputs embedded in every measurement command instead return `staged` when cached, then update physical-application time/provenance only when the command successfully carries them. Rejection, deferral, failure, and manufacturer-default fallback shall not invent successful canonical-input application evidence. Common orchestration paces and acknowledges dispatch while the driver owns command encoding, pairing, and physical application. |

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
was unresolved at that version and is later deferred beyond PoC by version 0.36/`DEC-088`.

Version 0.25 raised the fixed console-UART and serial-monitor diagnostic profile from 115200 to 576000
baud under revised `DEC-072`. At that revision the ordinary profile still used INFO; version 0.73 later
supersedes that threshold with WARN. The higher transport rate remains available for complete or focused
DEBUG builds and the optional UART0/CH343P path.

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

Version 0.33 accepts an external retained RTC for the final local PoC while preserving monotonic time as
the only runtime-ordering source. It also excludes user-initiated field/forced calibration and offset
tuning that cannot be performed against controlled reference conditions; algorithm-state continuity and
non-calibration maintenance remain separate decisions.

Version 0.34 requires wear-aware, sensor-specific algorithm-state persistence rather than using frequent
flash writes as a substitute for the post-PoC whole-station backup battery. It also requires bounded
maintenance diagnostics on a system-information surface and permits automatic service only for safe
manufacturer-documented procedures that need no controlled reference.

Version 0.35 removes sensor algorithm-state/baseline persistence and its generic support framework from
PoC iteration 1. The current SGP30 uses its normal cold-start behavior; SGP41 is the intended future
replacement but is not promoted into the PoC sensor matrix. If a later release demonstrates a material
need for retained algorithm state, it may checkpoint eligible dirty state once during controlled
low-battery shutdown and shall still obey the manufacturer's maximum restore age. Version 0.87 supersedes
that deferred checkpoint option: automatically changing sensor state is no longer a planned persistence item.

Version 0.36 closes the PoC maintenance surface as read-only. Current drivers expose diagnostics and
maintenance availability but no user-invokable operation. SPS30 retains its manufacturer-default internal
automatic fan cleaning; manual cleaning, self-tests, sensor reset, persistent ASC/configuration writes,
and other service commands are deferred.

### 6.4 SCD4x family operating profile

| ID | Requirement |
|---|---|
| SCD41-001 | The initial SCD41 driver shall use the sensor's standard periodic measurement mode. It shall check data readiness once per second and expect a new measurement at the mode's five-second update interval. A CRC-valid `not_ready` response is normal through 15 seconds after periodic mode starts or the most recent accepted frame; each later `not_ready` response shall be an acquisition `timeout` with `readiness` as the retained operation context. These cadences and the progress deadline shall not be user-configurable in PoC iteration 1. |
| SCD41-002 | After starting or restarting periodic measurement, the driver shall remain `initializing` until it receives the first CRC-valid, range-valid measurement frame, then enter `operational`. Metrics from that first frame and the following 120 seconds shall have quality `degraded` with reason `warming_up`; afterward new valid frames shall have quality `valid` unless another condition applies. |
| SCD41-003 | An accepted SCD41 metric shall be current through an age of 15 seconds and shall become `stale` when its age exceeds 15 seconds. |
| SCD41-004 | Three consecutive acquisition errors shall move the driver to `degraded` and start reinitialization. Recovery attempts shall use delays of 1 second, 5 seconds, and 30 seconds. If all three recovery cycles fail, the driver shall enter `failed` and perform a device-safe re-probe no more often than once every 300 seconds. The PoC shall not require or attempt a hardware power-cycle of the sensor. |
| SCD41-005 | A successful recovery or re-probe shall return the driver through `initializing` and the complete 120-second `warming_up` quality period before subsequent measurements become `valid`. |
| SCD41-006 | The initial SCD41 walking-skeleton implementation shall not perform forced recalibration, temperature-offset, altitude, ambient-pressure-compensation, ASC changes, or sensor-persistent/EEPROM writes. It shall leave the current ASC setting unchanged and expose its readable state through diagnostics; an explicit ASC setting and its fresh-air assumptions require a later accepted maintenance/configuration contract. |
| SCD41-007 | The post-walking-skeleton SCD41 driver shall declare optional `atmospheric_pressure` runtime compensation with canonical unit hPa, `valid` quality only, a maximum age of 3 seconds, and an inclusive device domain of 700 through 1200 hPa. Common orchestration shall coalesce newer eligible values and dispatch the latest value no more often than once every 60 seconds. The driver shall round hPa to the nearest supported whole-hPa command value and send the manufacturer's ephemeral ambient-pressure command during periodic measurement only when that word changed or after device reinitialization; it shall not persist the input. After a physical pressure command, the driver shall advance its existing non-blocking next-command deadline by the manufacturer's one-millisecond completion time. Missing, stale, rejected, or failed input application shall remain diagnostic and shall not block CO2 acquisition; the sensor continues with its manufacturer-defined default or last safely applied behavior. |

`SCD41-007` adds only runtime pressure compensation to the behavior tested under `SCD41-006`.
It excludes forced recalibration, temperature offset, altitude, ASC changes and persistent writes.

Only explicitly confirmed expert CO2 operations may use the `MAINT-012` / `DEC-178` exception.
Startup, acquisition and recovery never calibrate the sensor or write its persistent settings.

Hardware tests covered the SCD41 (`SCD41-*`). The following family requirements cover only
standard periodic measurement. They do not authorize variant-specific commands or establish that
other variants passed hardware tests.

| ID | Requirement |
|---|---|
| SCD4X-001 | The SCD4x provider shall probe only I2C address `0x62` and shall CRC-validate the official sensor-variant response, complete 48-bit serial, and readable ASC state before creating a driver. Variant field values `0x0000`, `0x1000`, `0x2000`, and `0x5000` shall positively identify SCD40, SCD41, SCD42, and SCD43 respectively after applying mask `0xF000`; any other variant shall be `no_match`. The common identity shall report `driver_type=scd4x`, the exact product model, and the complete manufacturer serial. |
| SCD4X-002 | SCD40, SCD42, and SCD43 shall use the same standard periodic acquisition, CRC/conversion, readiness, source-domain, freshness, warm-up, recovery/re-probe, pressure-input, read-only maintenance, and no-persistent-write behavior fixed by `SCD41-001` through `SCD41-007`. Failed-state re-probe shall require the same variant and serial. Commands restricted by the manufacturer to only part of the family, including single-shot modes, shall remain outside this common PoC contract. |
| SCD4X-003 | Each positively identified variant shall expose exact model-specific source/provenance IDs. For true CO2, the maintained product preference shall be SCD43 before SCD41 before SCD42 before SCD40, below SCD30. All four SCD4x temperature alternatives shall share one fallback tier, as shall all four relative-humidity alternatives. One provider owns the single fixed `0x62` endpoint, so at most one such variant can be instantiated in the maintained non-multiplexed profile. SCD42 protocol and performance evidence shall use its official legacy datasheet plus the current official SCD4x embedded implementation rather than pretending that the current SCD40/SCD41/SCD43 datasheet covers it. |

### 6.5 Initial BME280/BMP280 operating profile

| ID | Requirement |
|---|---|
| BOSCH-001 | The BME280/BMP280 provider shall probe only I2C addresses `0x76` and `0x77` and shall positively identify BME280 chip ID `0x60` or a documented BMP280 chip ID (`0x56`, `0x57`, or `0x58`). Other values are not a match. Because these devices expose no manufacturer serial number, the PoC fallback instance identity shall be derived deterministically from driver type, bus, address, and positive chip ID and shall be reported as fallback identity evidence. |
| BOSCH-002 | The runtime driver shall use forced mode at a fixed one-second cadence with temperature, pressure, and, for BME280 only, humidity oversampling set to `x1`; the IIR filter shall be disabled. It shall trigger one measurement and return a non-blocking deadline 12 scheduler milliseconds later. This profile includes a whole-millisecond guard above Bosch's calculated 9.3 ms maximum for x1/x1/x1 and guarantees at least 11 ms despite millisecond timestamp truncation. The cadence and oversampling shall not be user-configurable in PoC iteration 1. |
| BOSCH-003 | Initialization shall read and validate the device calibration coefficients before emitting a metric. A CRC facility is not provided by these devices; malformed chip identity, invalid calibration (including zero `dig_P1`), failed compensation, non-finite compensated values, and values outside the source descriptor domain shall be reported through their specific common protocol, configuration, or measurement-validation status. In the maintained forced profile all published channels are enabled; every full-width raw code, including pressure/temperature `0x80000` and humidity `0x8000`, shall therefore enter the manufacturer compensation path rather than be treated as an unavailable sentinel. The documented disabled-channel reset codes are not a valid unavailable indication for an enabled channel. BME280 shall emit temperature, pressure, and relative humidity; BMP280 shall emit temperature and pressure only. |
| BOSCH-004 | The BME280/BMP280 profile has no separate product warm-up interval. The first successfully compensated, range-valid forced measurement shall enter `operational` and may be emitted as `valid`. Each accepted BME280/BMP280 metric shall be current through an age of 3 seconds and shall become `stale` when its age exceeds 3 seconds. |
| BOSCH-005 | Three consecutive acquisition errors shall move the driver to `degraded` and begin soft-reset/reinitialization attempts after delays of 1 second, 5 seconds, and 30 seconds. If all three attempts fail, the driver shall enter `failed` and positively re-probe the same address no more often than once every 300 seconds. A successful recovery shall reload calibration and return through `initializing`. The PoC shall not require or attempt a hardware power-cycle. |
| BOSCH-006 | The initial BME280/BMP280 driver shall expose no maintenance operation and no driver input. Configuration writes used to establish the fixed measurement profile are runtime initialization, not persisted user settings. |
| BOSCH-007 | Reserved after version 0.119. The former raw-unavailable trace requirement was removed when captured evidence proved that its trigger code is a valid enabled-channel conversion input under `BOSCH-003`, not a distinct unavailable state. Historical evidence remains archived; production firmware shall not retain or expose the superseded trace. |

#### BMP58x operating profile

| ID | Requirement |
|---|---|
| BMP58X-001 | One BMP58x instance on the sensor bus shall be supported at `0x46` or `0x47`. Register `0x01` must identify chip ID `0x50`. BMP580 and BMP581 share that ID and are reported as BMP58x. The fallback identity shall include family, bus, address and chip ID. A shared probe address shall not displace a previously discovered device. |
| BMP58X-002 | Initialize with a soft reset and verify reset completion and NVM readiness before enabling pressure and temperature at x1 oversampling with default bypass filtering. Use forced conversions at a one-second cadence, bounded readiness polling, a single burst read, and scheduler deadlines. Only a fresh valid measurement ends initialization. |
| BMP58X-003 | Publish compensated atmospheric pressure in hPa and temperature in °C. Admit 300–1250 hPa and −40–85 °C. Pressure above 1100 hPa or measured outside −5–65 °C shall retain its numeric value with `accuracy_not_guaranteed`. Report range and transport failures separately. Report read-only NVM faults through device diagnostics. |
| BMP58X-004 | Use the common three-error recovery policy with reinitialization after 1, 5 and 30 seconds, then a 300-second identity reprobe interval. Provide no driver input or user maintenance. Sensor configuration writes shall be volatile. |
| BMP58X-005 | Prefer BMP58x for atmospheric pressure ahead of BMP280/BME280. Existing temperature preferences remain ahead of BMP58x. The existing compensation graph shall consume eligible canonical pressure without a BMP58x-specific path. |

### 6.6 Initial SGP30 operating profile

| ID | Requirement |
|---|---|
| SGP30-001 | The SGP30 provider shall probe only I2C address `0x58`. A positive match requires CRC-valid responses to `get serial ID` and `get feature set`, product type `0`, feature-set version at least `0x20`, and a non-zero 48-bit manufacturer serial number. Address ACK alone is not identity evidence. |
| SGP30-002 | The runtime driver shall issue `iaq_init` after start and every successful recovery, then issue `measure_iaq` at a fixed one-second cadence. Each measurement shall be split into a bounded command step and a read at least 16 scheduler milliseconds after the pre-command timestamp. This covers the documented 12 ms maximum processing duration, the complete two-byte command transfer at the maintained 10 kHz minimum bus speed, and whole-millisecond timestamp truncation. The cadence shall not be user-configurable in PoC iteration 1. |
| SGP30-003 | During the first 15 one-second measurements after `iaq_init`, the CRC-valid fixed `400 ppm` eCO2 and `0 ppb` TVOC responses shall be retained only as raw `degraded/warming_up` diagnostics. The driver shall remain `initializing`, making those values ineligible for canonical selection. The next CRC-valid, source-range-valid response shall enter `operational` and shall be emitted as `valid`. Recovery shall restart this complete warm-up sequence. |
| SGP30-004 | SGP30 TVOC output shall be validated from 0 through 60000 ppb inclusive and eCO2 from 400 through 60000 ppm inclusive. Both source descriptors shall use a four-second freshness deadline. This bound deliberately exceeds the complete interval containing two tolerated one-second acquisition misses and the next bounded command/read attempt; it prevents a recovered third attempt from creating a momentary unavailable/selected source flap without keeping data current through the third failure that starts recovery. eCO2 shall remain `equivalent_carbon_dioxide` and shall never be ingested or evaluated as measured `carbon_dioxide`. |
| SGP30-005 | Three consecutive command, read, CRC, or source-validation errors shall move the driver to `degraded` and begin `iaq_init` recovery attempts after delays of 1 second, 5 seconds, and 30 seconds. If all attempts fail, the driver shall enter `failed` and positively re-probe serial identity and feature set no more often than once every 300 seconds. It shall not issue the I2C General Call reset because that operation is not device-specific, and the PoC shall not require or attempt a hardware power-cycle. |
| SGP30-006 | `absolute_humidity_magnus_v1` shall derive vendor-neutral grams per cubic metre from current canonical temperature `T` in degrees Celsius and relative humidity `RH` in percent using `216.7 * ((RH / 100) * 6.112 * exp((17.62 * T) / (243.12 + T)) / (273.15 + T))`. Its timestamp shall be the older contributor timestamp, quality shall not improve either input, and provenance shall retain both source instance identities. Invalid, non-finite, non-current, future-dated, or otherwise incompatible contributors shall not produce a valid derived metric. The formula component shall not own a physical-driver lifecycle or wire encoding and shall be registered only when an enabled source graph declares a consumer. |
| SGP30-007 | The SGP30 driver shall declare optional `absolute_humidity` runtime compensation with `valid` quality only, a maximum age of three seconds, a device-command domain from `1/256` through `65535/256` g/m3 inclusive, and a minimum dispatch interval of 60 seconds. Common orchestration shall coalesce newer values. The driver shall round to the nearest unsigned 8.8 fixed-point word, append the required CRC, and apply the first eligible value at the first compatible command boundary after `iaq_init`; subsequent commands shall be sent only when that word changed or after `iaq_init` is repeated. After a physical humidity command, the driver shall advance its existing non-blocking next-command deadline by the manufacturer's ten-millisecond completion time before issuing any later command. Missing, stale, rejected, or failed input application shall remain diagnostic and shall not block IAQ acquisition; the sensor continues with its manufacturer-defined default or last safely applied value. |
| SGP30-008 | The PoC shall not read, persist, restore, or activate IAQ or inceptive baselines, run the production self-test, or expose an SGP30 maintenance operation. It shall use the sensor's normal cold-start behavior after every power-up or successful recovery. No generic sensor algorithm-state persistence framework shall be added for this device. |

### 6.7 Initial SPS30 operating profile

| ID | Requirement |
|---|---|
| SPS30-001 | The SPS30 provider shall probe only I2C address `0x69`. A positive match requires a CRC-valid product-type response equal to ASCII `00080000` and a CRC-valid, NUL-terminated, non-zero 16-hex-digit manufacturer serial number, with separator characters ignored only where the manufacturer representation uses them. Address ACK alone is not identity evidence. |
| SPS30-002 | The runtime driver shall start Measurement-Mode with big-endian IEEE 754 float output, then check the CRC-protected data-ready flag at a fixed one-second cadence. It shall read a measurement only when the flag reports new data. A CRC-valid `not_ready` response is normal through 15 seconds after Measurement-Mode starts or the most recent accepted frame; each later `not_ready` response shall be an acquisition `timeout` with `readiness` as the retained operation context. The cadence, progress deadline, and output format shall not be user-configurable in PoC iteration 1. |
| SPS30-003 | One accepted SPS30 measurement shall decode and emit all ten float outputs in the manufacturer-defined order: four mass concentrations, five number concentrations, and typical particle size. Every two-byte word shall pass the Sensirion CRC. All values shall be finite and non-negative. Within each of the mass and number groups, cumulative size-bin values shall not decrease as the upper particle-size bound increases. A non-finite, negative, or internally inconsistent value rejects the complete frame without overwriting the previous accepted metrics and shall retain the failing output index and exact raw float bits. The datasheet specifies mass concentration through 1000 micrograms per cubic metre and number concentration through 3000 particles per cubic centimetre. This conservative project profile shall classify a finite non-negative mass or number value at or above the corresponding boundary as `degraded/accuracy_not_guaranteed` and emit it unchanged; it shall not be rejected, clamped, or counted as an acquisition error. The datasheet states no comparable numeric precision interval for typical particle size, so this profile shall not invent the former 10-micrometre cutoff. |
| SPS30-004 | After starting or restarting Measurement-Mode, the driver shall remain `initializing` until it accepts a complete frame at least 30 seconds after the start command. Earlier complete frames may be exposed only as raw `degraded/warming_up` diagnostics and shall remain ineligible for canonical selection; `warming_up` takes reason precedence during this interval. The first accepted frame at or after 30 seconds shall enter `operational`; each metric within its guaranteed-accuracy interval shall be `valid`, while an accepted metric outside that interval shall remain `degraded/accuracy_not_guaranteed`. Each accepted SPS30 metric shall be current through an age of three seconds and shall become `stale` when its age exceeds three seconds. |
| SPS30-005 | Three consecutive command, read, CRC, or hard source-validation errors shall move the driver to `degraded` and begin device-specific stop/start reinitialization after delays of 1 second, 5 seconds, and 30 seconds. `accuracy_not_guaranteed` shall not increment this counter or change an operational lifecycle state. Each stop and start command shall honor its documented 20 ms completion bound. If all three recovery cycles fail, the driver shall enter `failed` and positively re-probe the same product and serial no more often than once every 300 seconds. A successful recovery shall restart the complete 30-second warm-up. The PoC shall not require a device reset or hardware power-cycle. |
| SPS30-006 | The firmware shall leave the sensor's automatic fan-cleaning interval unchanged and shall perform no persistent SPS30 write. The manufacturer's ten-second automatic cleaning interval fits within the 15-second progress allowance in `SPS30-002`: data-ready misses within that allowance shall not count as acquisition errors, and existing metrics shall age and become stale normally until a new complete frame arrives. A longer absence shall use the ordinary readiness-timeout and recovery policy. The explicit manual operation defined by `SPS30-008` and `MAINT-011` shall not configure or duplicate the automatic schedule. |
| SPS30-007 | While SPS30 remains in Measurement-Mode, the driver shall read the CRC-protected Device Status Register without clearing it at a fixed 60-second background cadence and once when bounded recovery starts before stop/start reinitialization. The background transaction shall remain independent of the one-second acquisition cadence: its failure shall update only device-status diagnostics, shall not replace an acquisition result, increment acquisition/consecutive errors, change lifecycle state, age or replace metrics, or initiate recovery. A reported fan, laser, or fan-speed fault shall be retained as device-status evidence and emitted at ERROR level only when a non-zero known fault mask is newly observed, changes, or recurs after a successful zero-fault read; identical contiguous fault observations shall not create repeated events. Failure to read or decode this diagnostic register shall be reported specifically on its first background occurrence and when recovery explicitly attempts the read, but shall not replace the triggering acquisition error or delay the required recovery sequence. |
| SPS30-008 | An operational SPS30 already in Measurement-Mode shall advertise one typed `fan_cleaning` operation. Starting it shall issue manufacturer command `0x5607` once, without blind transport retry, then exclude ordinary acquisition for the documented ten-second cleaning interval while last accepted metrics age and become stale normally. Cleaning shall not change the driver lifecycle state, increment acquisition errors, restart the 30-second measurement warm-up, or trigger RGB/OLED recovery/fault indication. At ten seconds the driver shall resume one-second data-ready polling and shall report success only after accepting a new complete validated frame. If no such frame is accepted within 15 seconds of command acceptance, the operation shall fail and begin the ordinary bounded SPS30 recovery sequence. A command failure shall report the exact common transport status, shall not be reissued automatically, and shall resume ordinary acquisition. |

### 6.8 Initial SCD30 operating profile

| ID | Requirement |
|---|---|
| SCD30-001 | The SCD30 provider shall probe only I2C address `0x61`. A positive match requires CRC-valid firmware-version evidence and a CRC-valid, non-empty manufacturer serial containing at most 32 printable ASCII bytes. Address ACK alone is not identity evidence. The complete manufacturer serial shall be retained under `DISC-014`; a deterministic hash may be used only as the bounded runtime `instance_id`. |
| SCD30-002 | Only the SCD30 endpoint shall use a 50 kHz I2C device clock, a 200 ms SCL clock-stretch wait bound, and a 250 ms complete-transaction timeout. Every SCD30 command/read exchange shall use `write -> STOP -> documented command delay -> read`; repeated START shall not be used. Other endpoints retain their independently configured timing. This endpoint exception does not close the common electrical, default timing, or software bus-recovery questions in `Q-HW-005` and `Q-HW-008`. |
| SCD30-003 | Before starting periodic measurement, the driver shall read and CRC-validate the existing non-volatile measurement interval and require it to equal two seconds. It shall not write the interval or silently repair a different value. A mismatch shall prevent measurement startup and shall be reported as a configuration mismatch through lifecycle diagnostics. The cadence shall not be user-configurable in PoC iteration 1. |
| SCD30-004 | The runtime driver shall start continuous measurement with pressure argument zero, then poll the CRC-protected data-ready flag at a fixed one-second cadence. It shall read and atomically publish one complete 18-byte CRC-valid big-endian IEEE 754 frame only when data is ready. A CRC-valid `not_ready` response is normal through six seconds after continuous measurement starts or the most recent accepted frame; each later `not_ready` response shall be an acquisition `timeout` with `readiness` as the retained operation context. After start or recovery, the driver shall remain `initializing`; complete frames before 120 seconds have elapsed may be emitted only as raw `degraded/warming_up` diagnostics and are ineligible for canonical selection. The first complete source-valid frame at or after 120 seconds shall enter `operational` and may be emitted as `valid`. |
| SCD30-005 | Source validation shall accept finite CO2 from 0 through 40000 ppm, temperature from -40 through 70 degrees Celsius, and relative humidity from 0 through 100 percent inclusive. After warm-up, CO2 from 400 through 10000 ppm shall be `valid`; an accepted CO2 value outside that manufacturer-guaranteed interval, including zero, shall remain numeric but be `degraded/accuracy_not_guaranteed`. This CO2 caveat shall not degrade the same frame's otherwise valid temperature or relative humidity. During warm-up, `warming_up` remains the reason for all three metrics. Each accepted metric shall be current through an age of six seconds and shall become `stale` when its age exceeds six seconds. Any CRC, framing, non-finite, or source-domain violation rejects the complete frame without overwriting previous accepted metrics. Product preference for these three sources is defined only by section 7.4. |
| SCD30-006 | Three consecutive command, read, CRC, or source-validation errors shall move the driver to `degraded` and begin device-specific soft-reset/restart recovery after delays of 1 second, 5 seconds, and 30 seconds. The driver shall wait at least two seconds after soft reset, revalidate the stored interval, and restart the complete 120-second warm-up. If all three recovery cycles fail, the driver shall enter `failed` and positively re-probe the same complete serial and firmware evidence no more often than once every 300 seconds. The PoC shall not require or attempt a hardware power-cycle. |
| SCD30-007 | The SCD30 driver shall declare optional `atmospheric_pressure` runtime compensation with canonical unit hPa, `valid` quality only, a maximum age of three seconds, and an inclusive device domain of 700 through 1400 hPa. Common orchestration shall coalesce newer eligible values and dispatch the latest value no more often than once every 60 seconds. The driver shall round hPa to the nearest whole-hPa command value and use the manufacturer's documented in-band start-continuous-measurement update only when that word changed or after measurement reinitialization. It shall not stop/restart measurement or restart the 120-second warm-up merely to update pressure. If target evidence later rejects this behavior, the first fallback to evaluate shall be a substantially less frequent scheduled refresh, not per-sample stop/restart. Missing, stale, rejected, or failed input application shall remain diagnostic and shall not block acquisition; the sensor continues with pressure argument zero or its last safely applied runtime value. |
| SCD30-008 | The initial driver shall leave ASC, forced recalibration, temperature offset, altitude compensation, stored measurement interval, and all other persistent settings unchanged. It shall expose no maintenance operation and shall perform no implicit calibration or non-volatile write. |

### 6.9 SHT4x operating profile

| ID | Requirement |
|---|---|
| SHT4X-001 | The SHT4x provider shall probe only the manufacturer-defined I2C addresses `0x44`, `0x45`, and `0x46`. A positive match requires a CRC-valid, non-zero 32-bit response to the family `read serial number` command; address ACK alone is not identity evidence. The common identity shall report `driver_type=sht4x`, `model=SHT4x`, and the complete manufacturer serial. The protocol exposes no product ID and the serial has no documented model encoding, so firmware shall not infer or require a configured SHT40/SHT41/SHT43/SHT45 accuracy variant. The supported family members share the maintained output capabilities and source domain. |
| SHT4X-002 | The maintained family profile shall use the single-shot high-precision command at a fixed two-second cadence. Acquisition shall be split into one bounded command step and a six-byte read no earlier than 11 scheduler milliseconds after the pre-command timestamp, covering the manufacturer's high-precision duration and whole-millisecond timestamp truncation. The cadence and precision mode shall not be user-configurable in the current iteration. |
| SHT4X-003 | Each complete response shall contain two CRC-protected words. Temperature shall use `-45 + 175 * raw / 65535` degrees Celsius and relative humidity shall use `-6 + 125 * raw / 65535` percent. Temperature within the specified `-40` through `125` degree range shall be `valid`; a finite decoded value in the protocol's wider `-45` through `130` degree conversion domain shall remain usable as `degraded/accuracy_not_guaranteed`. Relative humidity shall be cropped to `0` through `100` percent as directed by the manufacturer; a frame requiring that crop shall remain usable as `degraded/accuracy_not_guaranteed`. CRC or framing failure rejects the complete observation without replacing the previous accepted metrics. |
| SHT4X-004 | The profile has no separate warm-up interval. The first CRC-valid converted observation shall enter `operational`. Each accepted temperature and relative-humidity metric shall remain current through an age of five seconds and become `stale` afterward. Product preference for both sources is defined only by section 7.4. |
| SHT4X-005 | Three consecutive command, read, CRC, or conversion failures shall move the driver to `degraded` and begin device-specific soft-reset/reinitialization after delays of 1 second, 5 seconds, and 30 seconds. A reset attempt shall honor the manufacturer's ten-millisecond completion delay and revalidate the same complete serial before resuming acquisition. If all three cycles fail, the driver shall enter `failed` and positively re-probe the same serial no more often than once every 300 seconds. The product shall not require a sensor power-cycle. |
| SHT4X-006 | The maintained profile shall not invoke the integrated heater automatically or expose it as maintenance. Heater operation deliberately disturbs ambient temperature/humidity, has a manufacturer duty-cycle limit, and has no accepted product need. The driver shall expose no input, persistent operation, calibration, or self-test operation. |
| SHT4X-007 | The maintained product shall rank the family-level SHT4x source before BME280 for both temperature and relative humidity. Accuracy-class differences among supported SHT4x variants are not represented in runtime quality or preference because every supported variant retains the same product position. This is a product-composition choice, not a station-level accuracy guarantee and not driver-owned metadata. |

### 6.10 SGP4x operating profile

| ID | Requirement |
|---|---|
| SGP4X-001 | One SGP4x provider shall probe `0x59`. A positive match requires CRC-valid non-zero 48-bit serial evidence and a CRC-valid response to a model-specific command: SGP41 conditioning or SGP40 raw measurement. Neither the shared serial nor address ACK identifies the model. Probe shall leave the hotplate off; unsupported model evidence shall not become a generic SGP41 claim. SGP40 exposes VOC Index only; SGP41 exposes VOC and NOx Index. |
| SGP4X-002 | The driver shall use the pinned official Sensirion Gas Index Algorithm without reimplementing its adaptive signal processing. It shall schedule raw measurements on an absolute one-second monotonic phase so command/response execution time does not accumulate as cadence drift. A complete overrun shall skip expired slots without replaying commands or advancing the algorithm with catch-up or synthetic samples. The driver shall process each accepted raw sample once, never feed a missing/invalid sample as a synthetic zero, and publish integer indices from 1 through 500. Raw signal ticks are not gas concentrations. Vendor-defined signal processing belongs inside this driver adapter and is not general filtering of canonical measurements. |
| SGP4X-003 | SGP41 startup shall dispatch the transition from conditioning to normal VOC/NOx measurement after nominally nine seconds, reserving scheduler/bus headroom below the manufacturer's ten-second maximum. Late servicing and failed transition commands shall attempt immediate heater shutdown and enter recovery; software shall not claim a hardware deadline guarantee during bus failure or MCU stalls. SGP40 has no separate conditioning command. The driver shall remain `initializing` through conditioning and the algorithm's approximately 45-second blackout; index zero shall not be published as clean air. The first non-zero index permits `operational`. |
| SGP4X-004 | After blackout, VOC Index shall remain `degraded/accuracy_not_guaranteed` through the first 1.5 hours of learning and NOx Index independently through the first six hours, then become `valid`. These intervals are metric accuracy caveats, not a prolonged failed/warming-up driver lifecycle. One missed measurement shall not restart them. Full hotplate/algorithm recovery shall reset both estimators and their learning intervals. Algorithm state shall remain volatile under `DEC-087`. |
| SGP4X-005 | Optional runtime inputs are canonical temperature in degrees Celsius and relative humidity in percent, valid-only and at most five seconds old. Both must be current and within the command domains (-45 through 130 C; 0 through 100 percent) at measurement dispatch. Otherwise both manufacturer defaults (25 C, 50 percent RH) shall be sent. Input preparation shall not be reported as physical application; diagnostics shall retain when the command actually carried each encoded input and its provenance. Every measurement carries the pair; this is not a separate changed-only configuration write. |
| SGP4X-006 | Acquisition shall be split into bounded command and delayed-read steps, allowing maximum sensor processing plus the command transfer at the supported minimum bus speed. Sources shall have four-second freshness. Three consecutive command/read/CRC/raw-domain errors shall initiate device-local hotplate-off/reinitialization recovery with the common 1/5/30-second retry policy and 300-second failed reprobe. No I2C General Call reset, per-driver task, runtime allocation, or automatic persistence is permitted. |
| SGP4X-007 | Automatic status reads or user maintenance shall not be invented for this family. The documented production self-test is disruptive and is not a periodic health register. Ordinary diagnostics shall expose common lifecycle, acquisition, applied-input, and metric-quality evidence; unsupported maintenance remains an empty operation set. |
| SGP4X-008 | The same compiled firmware shall support SGP30 alone, SGP40/41 alone, or coexistence. Room condition shall prefer current VOC Index, including accuracy-limited Index, over tVOC; tVOC is the fallback only when Index is not current. These remain separate capabilities and shall not be converted, averaged, or counted twice. NOx Index contributes its own independent condition only when supported by the accepted topology. The manufacturer event-control cutoffs are 150/250/400 for VOC Index and 20/150/300 for NOx Index; they are not health, AQI, exposure, or GO IAQS thresholds. |

### 6.11 SFA40 formaldehyde observation profile

| ID | Requirement |
|---|---|
| SFA4X-001 | One optional SFA4x-family provider shall discover the connected SFA40 at sensor-bus address `0x5D` by the idle-only `0x02CE` command and an exact CRC-valid, non-zero 48-bit serial response. Address ACK or a concentration reading alone is insufficient identity. The product currently supports SFA40 only; no other SFA4x model is claimed. The driver shall not issue the shared-bus I2C General Call reset. |
| SFA4X-002 | The driver shall start the device's autonomous continuous mode once, read one complete CRC-checked four-word frame at a one-second monotonic cadence after at least 700 ms, and publish only formaldehyde in ppb as `formaldehyde`. The device's local temperature/RH words serve its internal compensation and shall not become ambient sources. A complete read frame contains HCHO, RH, temperature, and status; the reserved status byte must be zero. The accepted HCHO output domain is 0 through 2000 ppb. |
| SFA4X-003 | The sensor's not-ready status bit shall suppress the first-minute zero from publication without counting it as an acquisition error. If not-ready persists beyond 120 seconds after continuous-mode start, each overdue read is a readiness failure subject to the common three-error recovery threshold. Once ready, the driver may become operational; while the manufacturer's within-specification bit is set, or when HCHO exceeds the 0–200 ppb guaranteed-accuracy interval, the usable HCHO metric shall be `degraded/accuracy_not_guaranteed`. It shall become `valid` only when both caveats are absent. A raw value above the device's 2000 ppb output domain, invalid status framing, or CRC failure rejects the complete observation without overwriting the last accepted metric. |
| SFA4X-004 | The source shall remain current through four seconds. Three consecutive acquisition/readiness failures shall enter device-local stop/idle/serial-verify/start recovery with 1/5/30-second delays and 300-second failed reprobe. Idle-only commands shall follow a conservative 700 ms stop settling bound. The same serial must be reverified after recovery. The driver shall advertise no runtime input, automatic self-test, user maintenance, calibration, or persistence in this profile. Self-test is a disruptive multi-minute manufacturing operation, not a routine health-register read. |
| SFA4X-005 | Formaldehyde shall remain an independent current measurement, bounded volatile trend, diagnostic, and Room-condition domain under `AQI-021`; it shall not be treated as a generic VOC proxy or merged with VOC Index/tVOC. The connected observation shall verify live reading/quality/status and continued BME280 first-fault evidence after controlled inventory reconciliation, without claiming an assembled-device accuracy guarantee. |

## 7. Measurement and data model

### 7.1 Capability registry

| ID | Requirement |
|---|---|
| DATA-001 | Every measurable or derived quantity shall have one unique canonical capability ID. |
| DATA-002 | The capability registry shall define value type, canonical unit, capability-wide semantic validation rule, and presentation metadata for each capability. Device-specific admissible output validation and initial quality classification shall remain producer-owned and shall not redefine the canonical capability. |
| DATA-003 | Canonical units and conversions shall be applied before aggregation. |
| DATA-004 | Capability IDs and their meanings shall be versioned data-contract elements. |
| DATA-005 | The measured capability catalog for PoC iteration 1 shall contain the identifiers, logical value types, units, and capability-wide validation rules in the table below. |
| DATA-006 | Every source capability descriptor shall identify its driver source and canonical capability and shall declare the logical value type, freshness deadline, and a versioned manufacturer evidence reference. Source preference shall be a separate product-composition policy. The corresponding driver profile shall distinguish the technically admissible device output domain from any nested manufacturer-guaranteed accuracy/performance interval. The aggregator shall not reapply a source-specific range or improve the producer's initial quality. Neither contract shall claim assembled-product accuracy. |
| DATA-007 | `float32` values shall be finite IEEE 754 binary32 values; NaN and infinities are invalid. `uint32` values shall be unsigned 32-bit integers. Runtime metric payloads shall use the logical type declared by the capability. |
| DATA-008 | A new sensor providing an existing quantity shall reuse the existing capability ID, type, and canonical unit. Adding or changing a quantity's meaning shall require a versioned capability-catalog change rather than a driver-local alias. |
| DATA-009 | Derived enum-like values shall use bounded, closed identifiers defined by their versioned profile. `condition_level`, `factor_id`, and `action_id` values outside the active profile shall be rejected rather than passed through as arbitrary strings. |

| Capability ID | Logical type | Canonical unit | Capability-wide validation rule |
|---|---|---|---|
| `carbon_dioxide` | `float32` | ppm | Finite and non-negative; the producer profile supplies the supported upper range. |
| `temperature` | `float32` | degrees Celsius | Finite; the producer profile supplies the supported range. |
| `relative_humidity` | `float32` | %RH | Finite and from 0 through 100 inclusive. |
| `atmospheric_pressure` | `float32` | hPa | Finite and greater than zero; the producer profile supplies the supported range. |
| `pm_mass_concentration_1_0` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_mass_concentration_2_5` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_mass_concentration_4_0` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_mass_concentration_10` | `float32` | micrograms per cubic metre | Finite and non-negative. |
| `pm_number_concentration_0_5` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_1_0` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_2_5` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_4_0` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `pm_number_concentration_10` | `float32` | particles per cubic centimetre | Finite and non-negative. |
| `typical_particle_size` | `float32` | micrometres | Finite and non-negative; the producer profile supplies any stricter supported range. |
| `total_volatile_organic_compounds` | `uint32` | ppb | Non-negative; this is the SGP30 TVOC signal, not a VOC index. |
| `equivalent_carbon_dioxide` | `uint32` | ppm | Non-negative; this is an estimated equivalent value and is distinct from `carbon_dioxide`. |
| `formaldehyde` | `float32` | ppb | Finite and non-negative; the SFA40 producer enforces its 0–2000 ppb output domain and nested accuracy interval. |

The catalog's broad validation rules protect semantic compatibility across alternative and future sensors. Each driver shall additionally reject values outside the technically admissible domain of its positively identified device and operating mode. A narrower manufacturer accuracy/performance interval instead degrades the accepted metric with a specific reason unless that source's protocol explicitly defines saturation or invalid output. Manufacturer evidence is source-specific and supports the preference table below; PoC makes no assembled-station accuracy guarantee under `NFR-006`.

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
| DATA-018 | `valid` means that the value passed its producer's validation, is within its freshness limit, and has no known usability caveat. `degraded` means that the value remains usable but a known condition such as warm-up, reduced source health, or operation outside a manufacturer-guaranteed accuracy interval applies and is identified by the quality reason. `accuracy_not_guaranteed` does not assert that the value is false; it asserts only that the referenced manufacturer accuracy/performance claim no longer applies. |
| DATA-019 | `stale` means that a previously accepted value exceeded its freshness limit. Its value, provenance, acquisition time, and age shall remain available for explanation and diagnostics, but it shall not be presented or selected as a valid current measurement. |
| DATA-020 | `invalid` means that a produced observation or derived result failed validation and is not eligible as a current value. `unavailable` means that no usable value can currently be produced for that source or capability. Neither state shall be presented as poor environmental quality. |
| DATA-021 | Numeric confidence is not part of the PoC iteration 1 metric contract. Consumers shall use the quality state, machine-readable reason, source health, and provenance rather than inventing a confidence percentage. |
| DATA-022 | A producer owns validation and the initial `valid`, `degraded`, or `invalid` classification. The common freshness stage owns transition of an accepted metric to `stale`. Aggregators and evaluators may preserve or worsen input quality according to their contract but shall not improve it without new valid evidence. |
| DATA-023 | A failed acquisition that yields no validated metric, including an I2C or CRC error, shall not overwrite the last accepted metric. The failure shall update driver health/diagnostics while the last accepted metric continues to age and becomes `stale` normally. |
| DATA-024 | `absolute_humidity` shall be derived from current canonical temperature and relative humidity according to `absolute_humidity_magnus_v1` in `SGP30-006`, shall retain the complete provenance of both inputs, and shall not be presented as a direct sensor measurement. A different formula or coefficient set requires a new versioned derivation identifier. |
| DATA-025 | Supplying a metric as a driver input shall not mutate the metric, change its canonical source, or create a new environmental measurement. The driver-input application result is diagnostic state rather than a replacement metric. |
| DATA-026 | The monotonic timestamp representation and deadline arithmetic shall not wrap a future deadline into an earlier value. Duration addition shall saturate or use an equivalently safe bounded operation; an observed backward time discontinuity shall be treated as invalid/stale timing evidence rather than as a young metric. |
| DATA-027 | A validated raw metric shall enter source selection with the value emitted by its producer. The current iteration shall not apply a generic project-owned transient rejection, arithmetic smoothing, averaging, or value substitution stage before aggregation. A plausible producer-accepted change shall not be discarded merely because it differs sharply from the preceding observation. |
| DATA-028 | A producer shall emit each newly completed physical observation at most once. Common orchestration shall process that emission at most once; scheduler iterations, readiness polls, or repeated reads that yield no new physical observation shall not create duplicate metrics or additional statistical weight. |
| DATA-029 | Holding the last accepted observation until a later observation arrives shall preserve its value, acquisition time, provenance, quality, and monotonically increasing age. Publication, display refresh, or reuse by a consumer shall not refresh its evidence time or fabricate another sample. |
| DATA-030 | Project-owned source conditioning is not part of the current iteration. Adding it later requires a separately accepted source-specific need, evidence, algorithm, latency and quality contract, bounded resource estimate, and verification plan; the existence of a generic extension seam is not sufficient justification. |
| DATA-031 | Sensor-internal filtering explicitly configured through a manufacturer's operating profile remains producer/device behavior and shall be documented there. Evaluator windows and hysteresis, volatile trend reduction, and presentation rate limiting or formatting remain distinct consumers of unsmoothed canonical measurements and shall not feed hidden filtered state back into aggregation or driver inputs. |

### 7.3 Scheduling and acquisition

| ID | Requirement |
|---|---|
| MEAS-001 | The measurement scheduler shall honor driver-specific minimum intervals, warm-up, and readiness constraints. |
| MEAS-002 | One slow or failed sensor shall not indefinitely delay unrelated sensors. |
| MEAS-003 | Scheduling and I2C access shall be deterministic for the configured sensor set. |
| MEAS-004 | Sensor polling, canonical publication, and UI refresh shall be independently scheduled within safe bounds. A cadence shall be user-configurable only when its sensor or product-profile contract explicitly permits it. |
| MEAS-005 | Source-specific cadence, readiness, and freshness remain owned by source and driver contracts rather than one global sensor-poll jitter or missed-sample quota. After a scheduled processing cycle has completed aggregation and evaluation, any changed current state shall be assembled and atomically published as one complete `StationModel` generation within 250 ms. A late recurring step shall resume from current monotonic time and shall not perform an unbounded catch-up burst. |
| MEAS-006 | After startup discovery, and again only after an explicit controlled rescan changes the instantiated topology, common orchestration shall build a fixed-capacity dependency graph from driver output capabilities, canonical/derived producers, and declared driver inputs. The graph shall not contain sensor-model-specific branches. |
| MEAS-007 | Graph construction shall reject a direct or transitive self-dependency and every cycle. A rejected optional input path shall produce a profile/configuration diagnostic and remain disabled without preventing unrelated sensor acquisition. |
| MEAS-008 | Driver readiness and monotonic deadlines shall remain the primary scheduling constraints. Dependency order shall sequence simultaneously ready producer, derivation, and input-application work, but shall not force all sensors into one synchronous polling round. |
| MEAS-009 | A new eligible canonical or derived metric shall mark dependent runtime inputs pending. Common orchestration shall coalesce updates, honor each input's minimum dispatch interval and freshness/domain policy, and attempt the update before the next compatible driver step where the device contract permits; it shall not claim a physical device command when the driver reports the encoded input unchanged or claim same-sample causality unless the device protocol guarantees it. |
| MEAS-010 | Waiting for, rejecting, or failing to apply an optional driver input shall not delay an otherwise ready acquisition or unrelated driver work. |
| MEAS-011 | After a driver emits a newly completed validated raw observation, common orchestration shall pass it to aggregation exactly once. Driver servicing and readiness polling may run more frequently than the sensor measurement cadence, but shall neither re-emit the preceding observation nor create an independent measurement cadence. |

### 7.4 Aggregation and source selection

| ID | Requirement |
|---|---|
| AGG-001 | The aggregator shall group validated raw source metrics by canonical capability ID without changing their observed values. |
| AGG-002 | For each available capability, the aggregator shall select at most one current canonical value. |
| AGG-003 | One compile-time product-composition catalogue shall declare the ordered source tiers for every enabled source-capability pair. A source is eligible while it has a current `valid` or `degraded` metric and its driver is `operational` or `degraded`; among eligible sources, the aggregator shall select the source in the earliest declared tier. Drivers shall not own this product preference. |
| AGG-004 | The aggregator shall not contain hard-coded branches for individual sensor models. |
| AGG-005 | The canonical metric shall retain provenance identifying the selected source. |
| AGG-006 | When the selected source becomes ineligible, the aggregator shall select the next eligible preference tier and emit a source-change diagnostic/event. When an earlier-tier source later produces a new eligible metric after its own recovery, the next aggregation shall select it again and emit the corresponding source-change event; no additional failback delay or sample-count hysteresis applies. |
| AGG-007 | PoC iteration 1 shall not average, vote, fuse, or dynamically score competing sources. Non-selected raw metrics shall remain available only through bounded diagnostics/debugging. |
| AGG-008 | Metric quality and driver health determine source eligibility but shall not reorder eligible sources. In particular, an earlier-tier current `degraded` metric remains preferred over a later-tier `valid` metric; its caveat shall propagate through the canonical metric. |
| AGG-009 | Simultaneously instantiated sources shall form a strict total order for each capability. A duplicate resolved tier for coexisting sources shall be rejected as a pipeline/profile configuration error during startup rather than resolved by a runtime sensor-specific tie-breaker. Positively identified alternatives that share one non-multiplexed fixed endpoint and therefore cannot coexist as runtime instances may be declared explicitly equivalent. |
| AGG-010 | Product preference shall be authored only by order and explicit tier equivalence in the composition catalogue. Composition may resolve that policy once to a compact unsigned ordinal for fixed-capacity runtime comparison; the ordinal has no stable product meaning and shall not be persisted, published, or supplied by a driver. |
| AGG-011 | The maintained profile shall use the high-to-low source order below. Enabling only a subset of drivers shall preserve relative order while omitting disabled sources; no authored numeric value shall be retained or renumbered. |
| AGG-012 | Adding a sensor source shall insert every source-capability pair at its explicit engineering preference in the single composition catalogue. Driver registration order, discovery order, I2C address, and model name shall not affect selection. A missing, duplicate, split capability group, or invalid equivalence declaration shall fail compile-time/profile validation or startup composition. |

| Capability | Source preference, highest to lowest |
|---|---|
| `temperature` | SHT4x > BME280 > SCD30 > BMP280 > SCD4x equivalent tier (SCD40/SCD41/SCD42/SCD43) > BMP58x |
| `relative_humidity` | SHT4x > BME280 > SCD30 > SCD4x equivalent tier (SCD40/SCD41/SCD42/SCD43) |
| `carbon_dioxide` | SCD30 > SCD43 > SCD41 > SCD42 > SCD40 |
| `atmospheric_pressure` | BMP58x > BMP280 > BME280 |
| `total_volatile_organic_compounds` | SGP30 |
| `equivalent_carbon_dioxide` | SGP30 |
| `formaldehyde` | SFA40 |
| SPS30 particulate capabilities | SPS30 for every supported mass/number bin and typical particle size |

The table expresses an engineering product preference per metric, not a claim that one module is universally more
accurate in every mechanical arrangement or environmental condition. A future sensor is inserted directly at the
appropriate position; no artificial numeric gap or cross-capability comparison is required.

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
| EVAL-011 | The product shall retain the immutable versioned factory evaluator profile `indoor_attention_v1`. An active expert-configured generation may override only the validated fields permitted by `AQI-019`; the factory generation itself shall remain unchanged and exactly restorable. |
| EVAL-012 | Evaluator-specific smoothing or dwell state shall not replace or modify canonical measurements. Current unsmoothed canonical values and their quality/provenance shall remain available independently of assessment outputs. |
| EVAL-013 | Evaluator state shall be bounded, shall use monotonic time, and shall not persist across reboot in PoC iteration 1. A reboot shall restart every evaluator window and transition candidate without changing sensor-persistent state. |
| EVAL-014 | A new canonical environmental capability with human exposure, pollution, ventilation, or comfort meaning shall receive an explicit assessment disposition before its integration is complete. The default disposition is inclusion in the versioned Room-condition model with documented input selection, bands/time basis, quality/freshness behavior, hysteresis or windowing, factor/action, tie order, configuration/profile representation, presentation, and deterministic tests. It may remain informational or observation-only only through an explicit owner-accepted requirement and rationale; a temporary exception shall identify the missing evidence and a tracked blocking question/task. Driver registration, canonical publication, history, or UI visibility alone shall never silently imply either assessment participation or permanent exclusion. Auxiliary/diagnostic quantities and alternate representations of an already assessed capability may remain non-participating only when the SRS says so explicitly. |

### 7.6 Indoor-environment attention model

The `AQI-*` requirement IDs below are retained as stable historical identifiers and shall not be
interpreted as the name of a product output or a claim that the station implements an AQI. The normative
human-facing concept is **Room condition**; its technical capability remains `overall_attention`.

| ID | Requirement |
|---|---|
| AQI-001 | The maintained profile shall provide independent CO2, particulate, formaldehyde, VOC-signal, NOx-index, and temperature/humidity comfort assessments when their required canonical inputs are enabled. |
| AQI-002 | The product shall not calculate or label its station-owned result as AQI, IAQI, GO IAQS, a WHO guideline result, an exposure limit, a safety score, or a regulatory-compliance result. It shall provide an ordinal `overall_attention`, presented to people as Room condition, derived from independent domain assessments. |
| AQI-003 | The profile shall use exactly the ordered condition levels `good`, `fair`, `poor`, and `very_poor`, where `good < fair < poor < very_poor` for deterministic comparison. These labels describe only the station-owned Room condition and domain attention states, not categories from a formal named index, external guideline, or certified health classification. |
| AQI-004 | The initial derived catalog shall contain the outputs in the table below. Each output shall retain its evaluator profile version, evaluation time, quality/reason, and contributing metric provenance according to section 7.2. |
| AQI-005 | `overall_attention` shall be the worst current level among the topology-enabled domain assessments after applying expert factor participation under `AQI-019`. It shall not average levels or hide a poor participating factor behind good factors. |
| AQI-006 | `dominant_factor` shall identify the factor responsible for `overall_attention`. The factory profile shall resolve equal-level ties in this order: `pm2_5`, `pm10`, `formaldehyde`, `carbon_dioxide`, `nox_index`, `voc_index`, `tvoc`, `humidity_high`, `humidity_low`, `temperature_high`, `temperature_low`; one active profile may replace it only with the complete validated permutation defined by `AQI-019`. If all current domain assessments are `good`, the factor shall be `none`. |
| AQI-007 | `equivalent_carbon_dioxide`, atmospheric pressure, PM1.0, PM4.0, particle-number concentrations, and typical particle size shall remain informational and shall not determine `indoor_attention_v1`. Equivalent CO2 shall never substitute for measured `carbon_dioxide`. |
| AQI-008 | Input quality and freshness shall propagate as defined below. Loss or degradation of data shall never be converted into a worse environmental condition level merely to attract attention. |
| AQI-009 | Environmental attention and accepted-inventory/device health shall remain separate outputs. A hardware fault may coexist with `overall_attention=good`; the presentation layer shall expose both and apply its separately defined display priority. |

| Derived capability ID | Logical type | Unit | Meaning |
|---|---|---|---|
| `co2_condition` | `condition_level` | none | Ventilation-oriented condition derived only from measured `carbon_dioxide`. |
| `particulate_condition` | `condition_level` | none | Worse of the PM2.5 and PM10 mass-concentration conditions available. |
| `voc_condition` | `condition_level` | none | Engineering signal band for current VOC Index, otherwise current tVOC; only the selected capability contributes, never both. Not a health-risk classification. |
| `comfort_condition` | `condition_level` | none | Worse of the available temperature and relative-humidity comfort conditions. |
| `nox_condition` | `condition_level` | none | Independent NOx Index event-control band, enabled only by accepted topology; not an exposure classification. |
| `formaldehyde_condition` | `condition_level` | none | Independent 30-minute HCHO Room-condition band derived only from canonical `formaldehyde`; not a guideline-compliance or safety result. |
| `overall_attention` | `condition_level` | none | Station-owned Room condition: the worst current enabled domain condition, not a named AQI/IAQI or guideline result. |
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

VOC/NOx use the independent event-control bands specified by `SGP4X-008`, in index points, not ppb.
An expert override uses whole upper boundaries from 1 through 499 so all four levels remain reachable
within 1-500. Each index recovery margin must keep `good_upper - margin >= 1`, in addition to the
common strictly-smaller-than-adjacent-band-width constraint. Index and tVOC transition state shall not
carry across a change of the selected VOC input capability (`DEC-173`).

| Level | PM2.5 mass concentration, micrograms per cubic metre | PM10 mass concentration, micrograms per cubic metre |
|---|---:|---:|
| `good` | 0 through 15 | 0 through 45 |
| `fair` | greater than 15 through 37.5 | greater than 45 through 75 |
| `poor` | greater than 37.5 through 50 | greater than 75 through 100 |
| `very_poor` | greater than 50 | greater than 100 |

| Level | 30-minute formaldehyde mean, ppb |
|---|---:|
| `good` | 0 through 40 |
| `fair` | greater than 40 through 80 |
| `poor` | greater than 80 through 100 |
| `very_poor` | greater than 100 |

| Level | Temperature, degrees Celsius | Relative humidity, %RH |
|---|---|---|
| `good` | 18 through 24 | 30 through 50 |
| `fair` | 16 through less than 18, or greater than 24 through 27 | 25 through less than 30, or greater than 50 through 60 |
| `poor` | 12 through less than 16, or greater than 27 through 30 | 20 through less than 25, or greater than 60 through 70 |
| `very_poor` | less than 12, or greater than 30 | less than 20, or greater than 70 |

The CO2 bands are a ventilation-oriented product profile: 1000 ppm is used as the nominal adequate-ventilation boundary and sustained values above 1500 ppm as poor ventilation, while 800 ppm is a conservative product target. The PM values reuse WHO 2021 24-hour AQG/interim-target numbers only as early-attention anchors; the five-minute product assessment is not a WHO 24-hour result or compliance statement. The TVOC values are explicit engineering signal bands because an SGP30 ppb value for an unknown gas mixture has no universal health conversion. The comfort bands use the WHO 18 degrees Celsius cold-season minimum and the EPA recommendation to keep indoor RH below 60%, ideally 30-50%, together with explicit product comfort subdivisions. The formaldehyde product bands use the [Health Canada residential 40 ppb eight-hour and 100 ppb one-hour limits](https://www.canada.ca/en/health-canada/services/publications/healthy-living/residential-indoor-air-quality-guideline-formaldehyde.html) together with the [WHO 0.1 mg/m3 30-minute guideline](https://www.afro.who.int/sites/default/files/2017-06/e94535.pdf), also summarized by the [German Environment Agency as approximately 0.08 ppm](https://www.umweltbundesamt.de/en/formaldehyde), as evidence anchors. Their 30-minute mean and four ordinal bands are Enenra product semantics, not a reproduction of any publisher's compliance method.

The tables in section 7.6 define the immutable factory profile `indoor_attention_v1`. The connected
product may activate one validated persisted profile derived from that factory generation as specified by
`AQI-019`; resetting the evaluator profile restores the exact factory values below.

#### 7.6.2 Windows, hysteresis, and transitions

| ID | Requirement |
|---|---|
| AQI-010 | The factory profile shall use a trailing five-minute arithmetic mean of one-second monotonic buckets for PM2.5 and PM10, with at most 300 buckets per capability. Multiple samples in one bucket shall be averaged into that bucket. The active profile may select only a registry-validated bounded window/bucket configuration. The window shall be reset after reboot or an input discontinuity longer than that source's freshness deadline. |
| AQI-011 | A provisional particulate condition may be emitted after the first current input, but it shall have quality `degraded` and reason `warming_window` until 300 seconds of continuous window coverage are available. Raw/canonical PM values shall remain current independently of this window. |
| AQI-012 | CO2, TVOC, VOC/NOx Index, temperature, and humidity condition inputs shall use the latest current canonical value without arithmetic smoothing or evaluator outlier rejection. Formaldehyde uses only the fixed window in `AQI-021`; producer validation remains authoritative and the transition hysteresis below prevents category flicker. No short-term trend metric is part of PoC iteration 1. |
| AQI-013 | The first condition after startup or recovery from a non-current input state shall be classified immediately. The factory profile shall then require a worse candidate for 30 seconds and a better candidate for 120 seconds plus the recovery margin below. The active profile may replace only the registry-validated dwell and recovery-margin values. A candidate timer shall reset whenever its condition stops being satisfied, and a multi-level transition shall commit directly to the sustained candidate level. |
| AQI-014 | Loss of current input, transition to stale/invalid/unavailable, and propagation of a degraded reason shall take effect immediately and shall not wait for environmental dwell timers. Hysteresis state shall not delay or conceal a data-quality or device-health change. |
| AQI-021 | The formaldehyde domain shall use a fixed trailing 30-minute arithmetic mean formed from exactly 30 one-minute monotonic buckets. Multiple observations in one bucket shall be averaged before the 30 bucket means are averaged. A provisional condition shall be emitted after the first current input with `degraded/warming_window`; it becomes window-ready only after 30 minutes of continuous coverage. A single tolerated acquisition miss shall not reset the window, while a discontinuity longer than the source's four-second freshness deadline, reboot, topology change, or profile application shall reset it. Missing observations shall never be inserted as zero. Current producer quality, including SFA40 `accuracy_not_guaranteed` during startup or above its 0–200 ppb guaranteed-accuracy interval, shall propagate without making the concentration unusable for classification. The 30-minute window is fixed product semantics and is not an expert setting. |

| Quantity | Recovery margin into the better band |
|---|---:|
| CO2 | 50 ppm |
| PM2.5 mass concentration | 2 micrograms per cubic metre |
| PM10 mass concentration | 5 micrograms per cubic metre |
| Formaldehyde | 10 ppb |
| TVOC signal | 50 ppb |
| VOC Index / NOx Index | 0 index points by default; expert-configurable |
| Temperature | 0.5 degrees Celsius |
| Relative humidity | 3 percentage points |

#### 7.6.3 Missing/degraded inputs and actions

| ID | Requirement |
|---|---|
| AQI-015 | A `valid` input shall produce a `valid` condition after any applicable PM or formaldehyde window warm-up. A `degraded` input shall produce the same computed level with quality `degraded` and a chained reason. A stale input shall leave the last result explainable but `stale`; an invalid input shall produce `invalid`; and an unavailable or absent required input shall produce `unavailable`. |
| AQI-016 | `particulate_condition` may use either PM2.5 or PM10 when only one is current, and `comfort_condition` may use either temperature or relative humidity when only one is current. Such a partial domain result shall have quality `degraded` with reason `partial_inputs`; if no domain input is current, that domain shall be unavailable. |
| AQI-017 | `overall_attention` shall be current when at least one enabled domain condition is current. If another domain required by the active product profile is unavailable/stale/invalid, or any contributing current domain is degraded, the overall output shall be `degraded` with an appropriate coverage/input reason while retaining the worst level from current domains. A domain intentionally disabled by the build profile shall not count as missing. If no domain is current, overall attention shall be unavailable. |
| AQI-018 | The factory profile shall use the mapping below whenever `overall_attention` is `fair`, `poor`, or `very_poor`; `good` shall map to `none`. An active profile override shall map only to registered typed action IDs and shall preserve mandatory outdoor-air caveats and non-reliance constraints. The level conveys urgency, while the selected action ID remains stable for the published generation. Presentation shall not add emergency, medical, or regulatory claims. |
| AQI-019 | One active evaluator-profile generation may override factory thresholds, the bounded PM window, dwell/hysteresis/recovery values, deterministic factor order, and factor participation through expert configuration. The complete candidate shall be coherently validated and transactionally committed or rejected as one generation. Thresholds shall be finite and inside the canonical capability's physical domain, strictly ordered within each band family, and compatible with the configured recovery margin. PM window selection is limited to 60, 180, or 300 one-second buckets inside the fixed 300-bucket capacity; the formaldehyde window remains fixed by `AQI-021`. Worsening and recovery dwell are whole seconds from 0 through 3600. Factor order is one complete permutation of the eleven non-`none` factors. The fixed factor-action table permits only `none` (exclude that factor from assessment and advice) or its registered factory-compatible action (include both), preserving mandatory caveats. It shall not change capability units/identity, sensor-domain validation, metric quality/device health semantics, build-time source preference, or product non-reliance constraints. Applying or restoring a profile is live and clears only evaluator windows and transition candidates; it neither restarts the device nor persists transient evaluator state. The current active profile identity, base factory version, configuration generation, modified/default state, and excluded factors shall be diagnostic and restorable to the exact factory profile. |
| AQI-020 | Support for a new pollutant or comfort capability shall include participation in `overall_attention` unless the temporary or permanent non-participation satisfies `EVAL-014`. Participation shall be an independent semantic domain/factor or an explicitly defined fallback between equivalent meanings; unrelated quantities shall not be merged merely because one sensor supplies both. Adding a factor requires a new versioned factory-profile generation and complete updates to profile encoding/validation, quality and coverage propagation, factor participation/order, typed action mapping, presentation labels, configuration disclosure, and boundary/order/recovery tests. |

Factor exclusion is not a missing measurement: a deliberately excluded PM or comfort input does not
make its remaining domain partial. High and low temperature/humidity factors are independent; an excluded
side contributes no elevated condition, while the enabled side retains its bands and hysteresis. A fully
excluded domain is omitted from overall coverage. If every domain is excluded, no overall level is available;
the result shall not claim `good`. VOC selection prefers an enabled current VOC Index, then enabled current
tVOC, without double counting; accepted-topology availability remains distinct from these preferences.
Canonical readings, compensation, history, and hardware-health reporting are unaffected. Profile identity,
modification state, and excluded factors remain diagnostic/configuration metadata; the Web Status page
shall not display a custom-profile notice. When an assessment is available and its action is `none`,
Status shall omit the recommendation panel instead of displaying `No action needed`. Loading,
unavailable-assessment feedback, and independent system-health warnings shall remain visible.

| Dominant factor | Action ID | Default English presentation text |
|---|---|---|
| `none` | `none` | No action needed. |
| `carbon_dioxide` | `improve_ventilation_if_outdoor_air_allows` | Increase ventilation if outdoor conditions allow. |
| `pm2_5`, `pm10` | `reduce_particle_sources` | Reduce particle sources; check cooking, smoke, candles, and dust. |
| `formaldehyde` | `reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows` | Reduce formaldehyde sources; check newly installed furniture, pressed wood, adhesives, coatings, smoke, and combustion; ventilate if outdoor conditions allow. |
| `tvoc` | `reduce_voc_sources_and_ventilate_if_outdoor_air_allows` | Reduce solvent, fragrance, and cleaner sources; ventilate if outdoor conditions allow. |
| `voc_index` | `reduce_voc_sources_and_ventilate_if_outdoor_air_allows` | Reduce solvent, fragrance, and cleaner sources; ventilate if outdoor conditions allow. |
| `nox_index` | `reduce_combustion_sources_and_ventilate_if_outdoor_air_allows` | Reduce combustion sources; ventilate if outdoor conditions allow. |
| `temperature_low` | `warm_room` | Increase the room temperature. |
| `temperature_high` | `cool_room` | Reduce heat or cool the room. |
| `humidity_low` | `increase_humidity_cautiously` | Increase humidity cautiously and avoid condensation. |
| `humidity_high` | `reduce_humidity` | Reduce humidity and check moisture sources. |

#### 7.6.4 External reference projections

| ID | Requirement |
|---|---|
| REF-001 | An external reference projection shall be a separate derived output from Room condition and shall identify its publisher/scheme, exact document revision, tier or guideline scope, time basis, and result type. It shall not replace canonical measurements, independent domain assessments, `overall_attention`, metric quality, provenance, or device health. |
| REF-002 | Firmware or presentation shall label a result with a named index or guideline only when the implementation satisfies the selected method's required pollutant coverage, units, preprocessing, averaging/completeness windows, breakpoints or limits, aggregation, categories, and quality behavior. Approximate threshold similarity, a partial sensor subset, or reuse of colors/labels shall not be presented as conformance. |
| REF-003 | If a required input or method condition for an external reference is not satisfied, that result shall be unavailable or omitted according to its explicit contract; firmware shall not fabricate a partial score or guideline comparison under the publisher's name. The station-owned Room condition may remain available independently. |
| REF-004 | GO IAQS and WHO AQG shall be treated only as auxiliary compatibility/reference candidates. Neither shall constrain canonical source selection, required product hardware, the `indoor_attention_v1` profile, Room condition, device health, or ordinary local operation. The current release shall not expose a result labelled GO IAQS or WHO AQG until `Q-REF-001` is resolved and a later SRS revision defines and verifies the exact contract. |
| REF-005 | A future WHO AQG projection shall remain pollutant-specific and shall identify the exact guideline or interim target and averaging period. It shall not invent a composite WHO AQI or imply that the station-owned Room condition is a WHO result. |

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
| UI-009 | Resolution-specific layout and exact artwork remain `Q-UI-001` and `Q-UI-003`; brightness defaults/ranges and optional screen-off remain `Q-UI-006`. Screen groups, navigation, timeout, state behavior, physical readability, progressive disclosure, and cross-output semantic consistency are defined by `UI-021` through `UI-033`. Runtime localization is post-PoC. |
| UI-010 | The initial UI language shall be English and shall prefer familiar pictograms and compact status cues over explanatory text where meaning remains unambiguous. |
| UI-011 | The UI shall map evaluator-produced status/severity metrics to presentation metadata; it shall not calculate environmental thresholds or recommendations. |
| UI-013 | The PoC main screen shall show a compact overall attention state, a dominant adverse factor when determinable, and separate available-domain cards for CO2, particulate matter, VOC, and comfort. |
| UI-014 | Environmental attention and sensor/data health shall remain distinguishable; a failed or unavailable sensor shall not be presented as poor air quality. |
| UI-015 | Raw competing measurements and detailed diagnostics shall be available outside the main screen. An action card, if present, shall identify its triggering evaluator result. |
| UI-016 | A missing, failed, replaced, or unavailable accepted sensor shall produce a persistent visible device-health indication with the affected identity and reason until the fault is resolved or the accepted inventory is explicitly changed. Successful fallback to another source shall not clear or hide that hardware indication. |
| UI-017 | When no eligible source exists for an expected capability, the UI shall present that capability as unavailable and shall not present an older numeric value or an environmental status as if it were current. Expected initialization and recovery states shall remain distinguishable from a missing or failed sensor by their machine-readable reason. |
| UI-018 | The local presentation shall become available and show startup, initialization, or absence of a current `StationModel` generation within five seconds of power-on. It shall not wait for every metric to become valid before becoming usable. |
| UI-019 | Except for the bounded first-startup cue explicitly defined by `UI-025`, the local presentation shall render a newly published `StationModel` generation, or an equivalent indication that no current generation exists, no later than one second after publication. Display-adapter rendering and input handling shall not become an alternate current-state source. |
| UI-020 | The maintained local product profile shall support the on-board RGB LED as one mandatory local product current-state output. Its subscriber shall consume only the latest complete `StationModel` generation and shall not independently read or reconstruct driver, raw, canonical, or evaluator state. Its semantic projection is defined by `UI-025` and its physical board mapping by `HW-025`. |
| UI-021 | The required local screen groups shall include a main summary and system/diagnostics with device readings. Inventory rescan/replacement acceptance, local network bootstrap/recovery when networking is later enabled, and the minimal PoC display controls shall be reached through system/diagnostics or a bounded quick panel. Factory reset shall be explained there as the dedicated boot-time physical procedure in `CFG-006`/`HW-028`, not completed by an ordinary UI action. PoC shall not require a separate general-purpose settings screen, and configuration ownership shall remain independent of any presentation client. |
| UI-022 | The visible expected-domain set and its layout shall derive from the accepted inventory and its declared capabilities at initial enrollment or accepted inventory replacement, not directly from all compiled driver flags. Reboot, ordinary driver initialization, recovery, and re-probe of the same accepted inventory shall not reflow that set. A newly detected but unaccepted device shall not alter it; an accepted but missing/failed device or capability shall retain its place and explicit health/unavailable indication. The bounded five-row impact-ranked window of the temporary diagnostic OLED is the only PoC exception and is defined by `UI-035`; its separate hardware message prevents an omitted low-priority row from hiding a device fault. |
| UI-023 | Primary local navigation shall use native horizontal swipes through a circular Status/System/Network/Devices root carousel in both directions. Each recognized root swipe shall switch directly to the next or previous fixed screen. A compact non-interactive position cue shall replace Home and bottom navigation menus. Each screen shall fit the physical display viewport without scrolling. When content exceeds one screen, explicit page or detail navigation shall keep required information reachable. Nested read-only details shall retain a visible Back route. Non-status read-only surfaces shall return to Status after 60 seconds without actual input; background data updates shall not reset inactivity. A timeout shall not interrupt an active touch or a separately approved operational confirmation/transaction. |
| UI-024 | Display brightness and night-mode settings shall be configured through Web, not edited on the physical display. Automatic ambient-light adjustment is outside the profile unless a light sensor is explicitly selected. Scheduled night-mode transitions shall run only while wall time and the applicable local time-zone configuration are valid; defaults, ranges and optional screen-off behavior remain open with `Q-UI-006` and `Q-CFG-002`. |
| UI-025 | The RGB subscriber shall start a slow bounded dim-blue breathing pattern while no complete current `StationModel` generation exists and shall keep the first startup cue visible for two complete approximately 3.2-second cycles even if a model becomes available sooner. Each startup cycle shall begin and end at zero channel output and shall use a fixed perceptually shaped physical 8-bit table with one direct sample per 10 ms service step; zero samples shall remain physical zero without temporal dithering to level one. Startup processing shall continue servicing those animation deadlines while it waits for sensor discovery. The subscriber shall then use an approximately 1.2-second eased direct cross-fade from the startup endpoint or current environmental-attention base to the next base without an intermediate off state; later base-state changes shall use the same bounded transition, while publication of another same-state generation shall not restart it. Startup breathing and its first base transition shall be exclusive: recovery/fault overlays discovered during that interval shall wait and then begin at phase zero rather than interleave with startup or enter mid-pattern. Local recovery shall use one cyan pulse in an approximately 30-second cycle, and device/inventory/storage fault shall use a double magenta pulse in an approximately 60-second cycle, both interleaved with the environmental base. Every overlay edge shall use an approximately 400 ms eased direct cross-fade to/from the current base. A newly entered recovery/fault state after startup shall begin its first fade immediately, but a persistent maintenance fault shall leave the base visible for most of each cycle rather than resemble an urgent alarm. Night mode shall bound LED brightness. Outside the zero endpoints of bounded startup animation, steady LED off shall represent an explicit user choice rather than a fault. |
| UI-026 | Environmental attention and device/data health shall never be distinguished by color alone. Required states shall add a suitable icon, pattern, or short text; exact artwork remains `Q-UI-003`, while state behavior and physical readability are defined by `UI-027` and `UI-028`. |
| UI-027 | The main screen shall support glance reading from approximately 1.5 m, while detail screens shall support ordinary arm's-length use. Primary-value glyph x-height shall be at least 4 mm, secondary-text x-height at least 2.5 mm, and required touch targets at least 9 mm by 9 mm. Maintained ordinary text shall provide at least 4.5:1 contrast and maintained large text at least 3:1 contrast. Physical measurements shall be verified on the selected display rather than inferred only from nominal pixels. |
| UI-028 | A numeric warm-up value may be shown when supplied, but shall carry a clock/progress cue and explicit degraded warm-up state. During recovery, the last accepted value may remain visible only while its metric has not become stale and shall carry a recovery cue. Once stale, the main screen shall show no numeric current value, shall show a dash plus age/time cue, and details may show the last accepted value only together with its age. An accepted missing/failed device shall retain its expected domain and persistent health indication; when an eligible fallback exists the card may show the current fallback canonical value without clearing that device fault, otherwise it shall show unavailable/dash and the reason. A pending inventory replacement shall remain diagnostic-only and shall not reflow the main screen until accepted. |
| UI-029 | The system/diagnostics surface shall remain usable when startup cannot publish a `StationModel` because project-owned persistent storage is corrupt, incompatible, or unreadable. It shall identify the blocking storage/inventory state, shall not present sensor values as current, and shall offer bounded retry plus clear instructions for the dedicated boot-time physical factory-reset procedure owned by the persistence service. It shall not complete that reset remotely or require readable project storage to authorize it. This recovery surface consumes bounded startup/system diagnostic state independently from the normal `StationModel` current-state subscription; it shall not become an alternate sensor, metric, aggregation, or evaluator data path. |
| UI-030 | Time-varying local presentation intended for people shall use bounded human-perception-oriented timing rather than merely producing technically distinct frames. A transient required state shall remain distinguishable for its intended viewing context; brightness animation shall use a perceptually shaped response where linear channel values would appear uneven, and ordinary state changes shall use bounded easing/transition where it improves legibility without delaying urgent fault indication or violating an explicit response deadline. Exact curves and durations remain output-specific and shall be verified on the physical output. |
| UI-031 | The RGB output shall expose one physical master-brightness level for the complete indicator-light chain so changing it does not alter state meaning or timing. The setting shall use the semantic values `off`, `dim`, `normal`, and `bright`; the maintained undiffused open-bench profile shall default to `bright`. Each non-off level shall select a product-profile-calibrated physical palette/curve before animation interpolation and each emitted 8-bit channel shall be quantized once; it shall not percentage-scale an already quantized frame. `off` is an explicit user choice rather than a device fault. |
| UI-032 | Human-facing local presentation shall use progressive disclosure. The main summary shall answer what the current condition is, whether action is needed, and the dominant reason without requiring sensor-specific knowledge. On the physical display, Status group cards shall be non-interactive. Devices → Readings shall expose the applicable measurements, age and quality for the selected source device. System/diagnostics shall own device identity, protocol/driver detail, inventory, configuration, maintenance, and recovery workflows. Diagnostic complexity shall not be duplicated on the main screen, but a device/data fault shall remain visible there at the level required by `UI-014` through `UI-017`. |
| UI-033 | When two human-facing outputs represent the same environmental condition, device/data-health state, urgency, factor, or action, they shall preserve one project-owned semantic meaning. An adapter may omit information that its modality cannot express and may use output-specific color, icon, pattern, text, or timing, but shall not redefine evaluator thresholds, severity, action meaning, or fault meaning. Exact display artwork remains `Q-UI-003`. |
| UI-034 | The temporary 128 by 64 development display shall consume only the latest complete `StationModel` generation and shall own every display-specific abbreviation, rounding rule, row selection, fixed ASCII layout, and bounded text timing inside its presentation adapter. It shall not add display-oriented fields, conversions, cached display state, or controller types to `StationModel`, evaluator, metric, or driver contracts. While no complete model exists it shall remain blank; afterward it shall present overall attention/action, an available evaluator-ranked subset of canonical CO2/PM/VOC/temperature/humidity/pressure context, metric quality, and a separate hardware-health cue. It shall create no navigation, input path, private task, or environmental assessment rule. |
| UI-035 | Every visible temporary-OLED row shall contain exactly 25 ASCII columns. The pinned fixed-width `5x7` font advances five pixels, so 25 complete cells use 125 of the 128 horizontal pixels; the target adapter shall verify this font metric during initialization. Row 1 shall alternate the overall condition token and a compact display-specific token for a non-`none` `primary_action`, while keeping the operational/accepted device count and worst device symbol right-aligned. Its device symbols `+`, `.`, `^`, and `!` shall mean all accepted devices operational, ordinary detection/wait, initialization/warm-up, and a degraded/failed/unavailable/manufacturer-fault device respectively. Row 2 shall show the complete default English action text from `AQI-018`, except that such a faulty device shall replace it with that device's model and reason. Row 3 shall remain blank. Rows 4 through 8 shall show up to five expected metrics as fixed-position `attention`, label, right-aligned `IIIIIIII.FF` value, unit, and quality symbol. The attention and label columns shall retain their original positions; the recovered width shall expand the numeric field from seven to eleven characters and shift its decimal anchor, unit, and quality symbol four columns right. `>` means the evaluator reports a non-good current condition for that metric/domain; the final metric symbols `+`, `.`, `^`, and `-` mean valid, temporarily pending/degraded, required warm-up/window, and invalid/stale/unavailable/error respectively. Device, environmental-attention, and metric-quality meanings shall remain independent. Metric rows shall rank by current evaluator severity, then dominant factor, then the stable tie order PM, CO2, TVOC, relative humidity, temperature, pressure; presentation shall not recreate evaluator thresholds. The PM row shall show PM10 when `particulate_condition.factor=pm10`, otherwise PM2.5, falling back to the one present input. |
| UI-036 | The temporary OLED shall show the overall header phase first and alternate overall/action phases every four seconds only while `primary_action` is non-`none`. A row-2 message of at most 25 characters shall remain static; a longer message shall hold each endpoint for 1.5 seconds and advance by one character every 500 ms. Ordinary metric-value publication shall not restart either phase. The adapter shall retain only bounded display-local value state, service deadlines through the existing station loop, skip unchanged physical frames, and create no private task, queue, dynamically allocated storage, or upstream timing state. |
| UI-037 | The local system/diagnostics screen shall include a secret-free network-status projection. It shall distinguish no configured station profile with captive access available, captive-only operation, station connection trial, connected station operation, temporary reconnect/degraded operation, AP+STA handover, and a typed network failure. When applicable it shall show bounded non-secret identity/address context such as the configured SSID, `enenra-XXXXXX.local` hostname, and current IPv4 address, plus a suitable recovery/configuration action. It shall never show a station passphrase, owner credential/verifier, or captive passphrase on the ordinary status surface; the volatile captive passphrase remains owned only by the dedicated bootstrap/recovery presentation required by `NET-007`. Exact layout, icons, abbreviations, and signal-strength presentation remain display-specific work under `Q-UI-001`/`Q-UI-003`. |
| UI-038 | The portrait primary summary shall omit persistent product/station branding and other normal-state labels that do not help a glance decision. It shall retain overall Room condition, a non-`none` dominant factor/action, persistent hardware fault, and four compact semantic groups: measured CO2 with honestly labelled eCO2 fallback; paired PM2.5/PM10; preferred current VOC Index with honestly labelled tVOC fallback plus independent NOx Index; and paired temperature/relative humidity comfort. Normal `GOOD`/`LIVE`, absent action, and healthy hardware need not consume visible space. Each available CO2, PM, or gas series supported by the volatile history shall use only a bounded recent suffix of existing five-minute aggregates, preserving gaps and limited-accuracy evidence without creating another history, conversion, threshold, or persistence path. Independent new pollutants shall be added explicitly rather than hidden inside an unrelated fallback chain. |
| UI-039 | Web and the primary display shall use one presentation-owned icon catalogue backed by selected pinned MDI SVGs and Erik Flowers Weather Icons SVGs. Prefer available outline variants. The catalogue shall associate semantic names with source artwork and required display sizes, permit separately retained custom SVG variants, preserve source/license provenance, and reproducibly generate Web and LVGL resources at build time. Generated resources shall remain build output. Icon meaning shall follow existing environmental/data/device semantics and retain accompanying text wherever the pictogram alone is ambiguous. |

`UI-040`: Every known capability shall have one static presentation-owned classification (`gases`,
`particles`, `microclimate`, or `auxiliary`) and one `show_in_summary` flag shared by Web Status and
the primary physical display. The flag grants eligibility in the existing primary-summary selection;
it shall be applied before equivalent-metric fallback. Both primary UIs shall iterate the shared selected
collection and organize it by catalogue group, superseding `UI-038`'s four-card arrangement. Gases include
CO2/eCO2, preferred VOC Index/tVOC, independent NOx and formaldehyde; particles include eligible PM
readings; microclimate includes eligible temperature/humidity. Empty groups shall be omitted and expected
unavailable readings shall retain their identity. Readings beyond the current physical display screen
shall be reachable through Devices → Readings using the navigation in `UI-023`. Ordering shall follow the catalogue.
Grouping shall preserve alternatives and assessment. Initial eligibility shall preserve the current
CO2/eCO2, PM2.5/PM10, VOC Index/tVOC, NOx, formaldehyde, temperature and relative-humidity choices. Other
capabilities remain ineligible for shared selection. Neither classification nor visibility shall change acquisition,
canonical selection, assessment, diagnostics, history or MQTT. Metadata shall be held once per capability,
not copied into every measurement/history point, and shall not create a runtime setting or NVS write.
Unknown capability IDs shall be ineligible. Factual absence and expected-device failure remain separate
from eligibility; allowing a capability shall not fabricate a reading or hide an accepted-device fault.

On physical Status, each Gases trend belongs to its own reading cell. The current value, unit and
quality remain legible above the subdued trace. Reuse up to three hours of existing five-minute
aggregates per trace, including gaps and a distinct limited-accuracy line treatment.

Under `UI-023`, Devices shows up to four accepted devices per list page. Previous and Next move between
list pages without wrapping. Only root screens respond to carousel swipes, and a new entry to Devices opens
page one. The list exposes a visible fault summary and direct access to the first affected device.
Device details have separate Readings and Diagnostics views. Reading overflow has its own Previous
and Next controls. Back restores the list page from which the device was opened.

`UI-041`: The physical display shall expose read-only measurements, system/network/device state and
diagnostic context rather than editable configuration forms. Web remains the full configuration client.
This supersedes the display-settings controls in `UI-021`/`UI-024`; it does not introduce an on-screen
factory-reset operation or change the existing physical reset procedure. Operational actions such as
maintenance or network recovery remain subject to their separately accepted contracts and shall not be
inferred merely from the presence of a diagnostic page. Navigation shall follow the root carousel and
nested Back contract in `UI-023`. A host-only mock-up with synthetic data
is design evidence, not implementation or target acceptance of live diagnostic/recovery workflows.

On the primary physical display, optional animation under `UI-030` may affect individual elements
within a fixed screen. The selected panel shall show any such effect smoothly during ordinary operation.
Whole-screen transitions use the direct switch in `UI-023`.

## 9. Configuration and persistence

### 9.1 Configuration

| ID | Requirement |
|---|---|
| CFG-001 | Effective configuration precedence shall be runtime stored values, then board/product profile defaults, then firmware defaults. |
| CFG-002 | Every setting shall define type, allowed range/values, default, mutability, sensitivity, and whether restart is required. |
| CFG-003 | Invalid stored configuration shall be reported and shall fall back to a documented safe value or recovery mode. |
| CFG-004 | Multi-setting updates that must remain consistent shall be validated and applied transactionally. |
| CFG-005 | Each persisted schema shall be versioned and shall reject corrupted or unsupported versions without reinterpreting their bytes. During active development, an intentional schema change shall use an explicit project-data reset/reinitialization and shall not retain migration code, fallback readers, legacy setting aliases, or compatibility branches solely for development data. Release compatibility and migration policy shall be accepted explicitly before a public compatibility baseline exists. |
| CFG-006 | Factory reset shall be a physically confirmed operation owned by the pinned ESP-IDF bootloader through the dedicated active-low input in `HW-028`. On ordinary power-on or reset, before project application storage can open, the bootloader shall require GPIO8 to remain low continuously for three seconds. Early release shall preserve project data and continue ordinary boot. A confirmed hold shall erase the complete `enenra_data` partition, including accepted inventory, user configuration, owner verifier, and concrete component-owned state stored there, then continue booting the selected application into automatic initial enrollment under `DISC-015`. It shall not perform a whole-flash erase or erase/rewrite application images, the bootloader, OTA selection data, coredump reservation, external RTC hardware state, ESP-IDF/system NVS, or manufacturer-owned non-volatile/factory calibration data inside sensors. Web, application runtime, and local diagnostics may explain the procedure but shall not stage or complete the reset remotely. |
| CFG-009 | Every enabled user-configurable value shall be stored in project-owned persistent application storage and shall define its own type, validation, default, mutability, sensitivity, disclosure level, and restart semantics. Configuration validity shall not depend on RTC wall time. Build-time source preference, GPIO/bus/board mappings, compiled component selection, fixed-capacity limits, and hardware/protocol safety bounds are not runtime settings. Evaluator-profile parameters are expert runtime settings under `AQI-019`. |
| CFG-010 | A live-applicable configuration transaction shall be fully validated before it changes active or persisted state. If validation, application, or persistence fails, both the previous active configuration and its committed persistent generation shall remain authoritative and the failure shall be diagnostic. |
| CFG-011 | A validated transaction containing a restart-required setting shall be stored as a separate pending generation while the current generation remains active. Startup shall promote it only after complete validation and successful application; otherwise it shall retain or restore the previous committed generation and report the rejected pending update. |
| CFG-012 | The registry shall classify each setting as ordinary or expert presentation disclosure without creating separate authorization roles. Ordinary mode shall hide expert settings by default; expert mode shall reveal them explicitly. Both modes shall use the same validation, transaction, persistence, and authorization contracts. |
| CFG-013 | Secret settings shall be write-only at every configuration-client boundary. Reads shall return only bounded non-secret state such as configured/not-configured and replacement eligibility; a client shall supply a complete new secret to replace the old value. Secret values shall be excluded from configuration export, diagnostics, logs, status models, crash/support bundles, and Web page source or responses. |
| CFG-014 | When RGB output is enabled, the registry shall contain the ordinary, non-secret, live-applicable enum setting `indicator.brightness_level` with exactly `off`, `dim`, `normal`, and `bright`. Its product-profile and firmware default shall be `bright`; a stored value shall override that default under `CFG-001`. The value applies to the complete indicator-light chain. Disabling RGB shall remove the descriptor and its fixed-capacity contribution from the configured source graph. |

### 9.2 Persistent state

| ID | Requirement |
|---|---|
| STORE-001 | Persistent storage shall support user configuration, accepted device identity/associations, and component-owned internal state required by an explicitly enabled feature. Sensor algorithm-state/baseline persistence is outside PoC iteration 1. |
| STORE-002 | Critical updates shall be power-loss tolerant and shall detect corrupted or incompatible records. |
| STORE-003 | Persistent writes shall occur only for an explicit state-changing transaction such as first inventory enrollment, accepted inventory/configuration replacement, or factory reset. PoC iteration 1 shall not perform periodic persistence or power-fail checkpoints for measurements, trends, logs, diagnostic events, or sensor algorithm state. |
| STORE-004 | Environmental measurement history and trends shall not be stored in non-volatile memory. Any later local trend view shall use explicitly bounded volatile storage and may be lost completely on reset or power loss. |
| STORE-005 | The core shall not maintain a shared short-term history. Evaluator-local window and transition state shall be bounded as defined in section 7.6 and shall not persist across reboot in PoC iteration 1. |
| STORE-006 | Storage usage, unsupported-format detection, corruption, and write failures shall be available to diagnostics. |
| STORE-007 | The accepted hardware inventory shall be a versioned, bounded, power-loss-tolerant persistent record. Reconciliation shall preserve the accepted record until an explicit acceptance operation atomically replaces it. |
| STORE-008 | User configuration, accepted inventory, and component-owned internal records shall use distinguishable versioned ownership domains so one subsystem cannot reinterpret another subsystem's data. A domain shall be implemented only when an enabled feature owns concrete data; PoC shall not add empty calibration, diagnostic-log, or generic sensor-state persistence frameworks. |
| STORE-009 | Persistent application records shall remain readable and semantically valid without valid wall time unless the record's own accepted contract explicitly defines a civil-time age limit. No current PoC sensor algorithm-state record has such a contract. |
| STORE-010 | Raw, canonical, derived, and diagnostic metrics; environmental history/trends; text logs; and the diagnostic event ring shall remain volatile and may be lost completely on reset or power loss. The firmware shall not periodically copy them to non-volatile memory. |
| STORE-011 | The maintained ESP32-S3-WROOM-1-N16R8 partition profile shall keep ESP-IDF/system NVS and project-owned application/settings NVS separate. It shall reserve 32 KiB for each NVS partition, 8 KiB for OTA selection metadata, 128 KiB for a future coredump facility, and two independent 4 MiB OTA application slots without a factory application slot. Remaining flash shall stay unallocated for later explicitly accepted data needs. This layout shall not itself enable OTA transport/distribution or periodic persistence. |
| STORE-012 | Sensor-component persistence may contain only explicitly enabled, slowly changed fixed configuration with a concrete product purpose, such as an accepted installation/integration offset, and shall use the same versioned transactional project-storage rules as other configuration. Measurements, evaluator or presentation filter state, learned or adaptive baselines, sensor algorithm state, maintenance progress, and automatically changing values shall not be persisted. A project-stored setting should be reapplied at initialization rather than written into sensor NVM unless an explicit reviewed device contract requires the sensor-NVM write and defines endurance, verification, reset, and failure behavior. |

### 9.3 Volatile trend history

| ID | Requirement |
|---|---|
| HIST-001 | The connected profile shall provide a mandatory fixed-capacity volatile trend-history service over complete published `StationModel` generations. The service shall remain isolated from acquisition, aggregation, evaluation, and current-model publication so its loss or internal failure cannot change ordinary local monitoring behavior. |
| HIST-002 | The maintained initial profile shall cover the latest 24 hours as exactly 288 five-minute monotonic buckets. Reset or power loss may discard the complete ring. Bucket expiration shall overwrite the oldest bucket and shall not trigger a persistent write, unbounded copy, catch-up burst, or overflow failure. |
| HIST-003 | The fixed connected metric set shall be `carbon_dioxide`, `pm_mass_concentration_2_5`, `pm_mass_concentration_10`, `total_volatile_organic_compounds`, `temperature`, `relative_humidity`, `atmospheric_pressure`, `voc_index`, `nox_index`, and `formaldehyde`. A capability absent from the current complete model shall produce an explicit gap rather than a fabricated zero or retained stale value. Raw competing sensor records, diagnostic metrics, weather, external-reference results, and evaluator-local samples shall not enter this ring. |
| HIST-004 | Each bucket/capability aggregate shall retain bounded mean, minimum, maximum, accepted-sample count, and worst accepted metric quality/reason summary. Only usable canonical values shall contribute numerically. Repeated publication of the same canonical observation shall not count as another sensor sample; provenance/source changes and quality degradation shall remain representable without duplicating source-specific histories. |
| HIST-005 | Project-owned storage for the 288-bucket ten-metric connected profile shall not exceed 48 KiB by construction and shall use fixed storage with no project-owned dynamic allocation. On the maintained PSRAM-capable connected target, the bulk bucket backing store shall be statically placed in PSRAM while small hot synchronization/control metadata and caller-owned transfer copies remain in internal RAM. A profile that declares external history storage shall fail initialization explicitly if that storage is unavailable and shall not silently fall back to internal heap. A future no-PSRAM profile may select fixed internal placement only after separately proving `NFR-009`; host tests may use ordinary static storage without changing the public history contract. The connected target profile shall still satisfy `NFR-009` after Wi-Fi, HTTP, Web, history, MQTT, weather, and authentication concurrency are enabled. |
| HIST-006 | Bucket ordering, rollover, duplicate-observation detection, retention, and gap decisions shall use monotonic time. Trusted wall time may annotate a response or chart axis, but an SNTP/RTC correction shall not reorder, merge, split, or invalidate already accumulated monotonic buckets. When wall time is unavailable, clients shall present a relative time axis or explicit unknown civil time. |
| HIST-007 | Web and any later selected display adapter may read a bounded immutable snapshot or range from the history service and own their chart projection. A slow or disconnected client shall not block station publication or cause the service to retain per-client backlog; it may receive the current available range after reconnect. Long-term retention and external time-series storage remain responsibilities of an enabled external publisher/consumer. |
| HIST-008 | The initial Web history route shall expose the fixed bucket cadence, monotonic range, optional trusted wall-time anchor, metric/unit identity, aggregates, quality summary, and gaps without exposing driver-private or raw-source state. Its encoded response shall use the bounded streaming/chunking rule in `WEB-009`; browser chart code shall not reinterpret metric quality or invent missing samples. A request without query parameters shall return the fixed metric catalogue and per-metric retained-sample availability without bucket values. A request with exactly one known `metric=<stable-id>` shall return only that metric's complete retained series; it may additionally use `buckets=1..288` to select the newest suffix. Unknown, duplicate, empty, or range-only parameters shall be rejected, and entity tags shall distinguish catalogue, metric, and range projections. The bundled Status page shall defer history until a complete current model exists, then load the catalogue. The initially collapsed 24-hour accordion shall offer one row per capability with a usable current canonical value or at least one non-gap aggregate. Opening a row shall close any other row, cancel superseded work and request only the opened metric. Closing the row or leaving or hiding the page shall abort or suspend full-series history work; the active series shall refresh no more often than every five minutes. A historical-only series shall disclose the absent current reading when the current station model is ready; a current-only series shall disclose that its first history sample is pending. These presentation rules shall not change the fixed stored history schema. |

For `UI-038`, `WEB-012`, and `HIST-008`, trend plots shall show the full three- or 24-hour window
even with partial or empty history. The newest bucket occupies the rightmost slot, older buckets
shift left as five-minute slots advance, and missing buckets remain gaps. A line requires adjacent
samples. Compact plots on Web and physical Status shall omit grid lines. The 24-hour Web chart shall
expose the sampled interval, mean, unit, range, sample count and limited-quality information on
hover, tap, or keyboard inspection. Missing buckets shall display no aggregate.
The 24-hour tooltip shall identify a bucket that includes a canonical source change. Source changes
shall not introduce a gap or change quality styling. Three- and 24-hour Web trends shall distinguish
intervals with limited quality by color and a dashed stroke, using a continuous, monotone curve
across adjacent samples when quality changes. The 24-hour selector shall show the metric name and
disclosure marker. The tooltip shall reuse the shared quality artwork.
The 24-hour chart shall fit its labelled value axis to observed means with padding, including when
the available means are constant.

Revision note (2026-08-20): `CFG-006` and `STORE-001` were refined and `CFG-009` through `CFG-011`
plus `STORE-008` and `STORE-009` were added to define complete application-data factory reset,
transactional configuration, owned persistent domains, and RTC-independent state (`DEC-089`).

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
| LIFE-004 | The platform reset reason shall be read and reported after reboot without requiring periodic diagnostic persistence. |
| LIFE-005 | The local presentation startup deadline is five seconds as defined by `UI-018`. Metric availability and quality shall continue to follow the accepted producer, source, and evaluator lifecycle contracts and shall be represented through `StationModel`; startup shall not wait for all metrics to become valid. |
| LIFE-006 | The pipeline shall be constructed after discovery during startup and rebuilt only after an explicit hardware rescan or a configuration change that affects component availability/dependencies. |
| LIFE-007 | Before pipeline construction, startup shall reconcile positively identified current devices with the persisted accepted inventory and expose every mismatch to device health and diagnostics. |
| LIFE-008 | On the accepted healthy hardware profile, the first complete `StationModel` generation containing a valid current canonical value shall be published within five seconds for each Bosch-provided ambient capability, 20 seconds for each SGP30 gas capability, 35 seconds for each SPS30 particulate capability, and 130 seconds for measured CO2 from SCD30 or one SCD4x variant. A capability absent from the accepted build/hardware profile is not subject to its bound and shall remain explicitly unavailable. |

### 10.2 Runtime recovery

| ID | Requirement |
|---|---|
| REC-001 | Sensor, I2C, storage, UI, and any enabled optional-component failures shall have bounded retry or recovery policies. |
| REC-002 | Repeated recovery shall use backoff or a bounded attempt rate and shall expose counters and last failure. |
| REC-003 | A watchdog shall detect loss of critical scheduling/progress and record enough context to diagnose a reset. |
| REC-004 | Recovery of one component shall not discard unrelated valid configuration or state. |
| REC-005 | Manual restart and factory reset shall be distinct operations. |
| REC-006 | If no complete accepted-inventory generation can be selected because storage is corrupt, incompatible, or unreadable, startup shall not construct the sensor processing pipeline, silently re-enroll hardware, or mutate persistent state. It shall enter the diagnostics-only presentation state defined by `UI-029`; retry shall be non-destructive, while reinitialization/factory reset shall require explicit confirmation. A failed recovery action shall preserve and report the storage fault. |

### 10.3 Calibration and maintenance

| ID | Requirement |
|---|---|
| MAINT-001 | Maintenance operations shall be routed to the owning driver or subsystem and shall report accepted, running, succeeded, failed, and unavailable outcomes as applicable. |
| MAINT-002 | The system shall prevent incompatible acquisition and maintenance operations from running concurrently. |
| MAINT-003 | PoC iteration 1 shall not persist or restore sensor algorithm-state/baseline values. Drivers shall follow their accepted cold-start lifecycle after reset or power-up. |
| MAINT-004 | PoC iteration 1 exposed no user-invokable sensor maintenance command. Current allowlisted operations are SPS30 fan cleaning under `MAINT-011` and CO2 expert maintenance under `MAINT-012`. Other commands remain unavailable. |
| MAINT-005 | PoC iteration 1 shall not expose user-initiated field/forced calibration, zero/span calibration, or sensor offset adjustment that depends on controlled reference conditions or an external reference instrument. Factory calibration data shall remain unchanged. Non-calibration cleaning and non-destructive diagnostics remain separate operation classes; sensor algorithm-state continuity is deferred beyond PoC under `MAINT-003`. |
| MAINT-006 | Current maintenance eligibility, progress, result, and non-destructive manufacturer diagnostic information shall be available through bounded diagnostics and, when local presentation exists, through a system-information or maintenance surface. |
| MAINT-007 | A maintenance procedure may run automatically only when the manufacturer documents a safe schedule or trigger and the procedure requires neither a controlled external reference nor destructive reset/configuration erasure. Other maintenance procedures shall require an explicit operation. Automatic and explicit invocation shall use the same owning-driver/subsystem outcome contract. |
| MAINT-008 | The current connected iteration shall not implement a generic or sensor-specific algorithm-state/baseline persistence or checkpoint framework. Such automatically changing state is not a deferred implementation item; reopening it requires a new product decision with demonstrated need plus compatible sensor identity and algorithm/version, export eligibility, maximum restore age, invalidation, integrity, endurance, and power-fail behavior. |
| MAINT-009 | The SPS30 manufacturer's internal automatic fan cleaning shall remain enabled at its existing sensor setting and shall not be duplicated by a firmware scheduler. The current connected iteration adds only the explicit manual cleaning operation in `MAINT-011`; cleaning-interval changes, opt-in self-tests, device/factory reset, persistent ASC changes, and other sensor-persistent configuration operations remain unavailable. |
| MAINT-010 | A future maintained sensor setting may expose a fixed installation/integration parameter without enabling continuously learned state persistence. Each such parameter shall be separately allowlisted with manufacturer evidence, units, safe bounds/default, applicability by model, runtime/restart behavior, diagnostics, and project-storage ownership. This allowance does not enable field/forced calibration or offset tuning that requires a controlled external reference under `MAINT-005`, and it does not make other vendor-library maintenance commands available. |
| MAINT-011 | SPS30 manual fan cleaning shall be classified as explicit, non-calibration, non-destructive, non-persistent, and temporarily acquisition-disruptive maintenance. It shall target one positively identified concrete sensor instance and be available only while that driver is operational in Measurement-Mode with no maintenance already active. Web invocation shall be a separate Diagnostics transaction authorized under `WEB-002`/`SEC-006` and preceded by an explicit client confirmation. Accepted, running, succeeded, failed, busy, and unavailable state plus monotonic timing and bounded failure evidence shall be exposed through diagnostics and the volatile significant-event ring; no maintenance progress/history shall be stored in NVS. One operation may be active at a time, and another may begin only after the previous operation has completed and a fresh measurement has restored ordinary acquisition. |
| MAINT-012 | SCD30 and SCD4x shall expose read-only ASC diagnostics with explicit unsupported, unread/unavailable, enabled, and disabled meanings. Expert-only, authenticated and explicitly confirmed per-instance operations may change ASC or perform FRC; SCD4x additionally permits a separately confirmed full sensor factory reset. FRC requires an explicitly entered known reference, controlled homogeneous stable conditions and the manufacturer's uninterrupted preparation interval; outdoor placement alone is not proof of a reference. Software may verify protocol completion, never reference accuracy. SCD30 correction persists across power loss and has no documented factory rollback; its volatile last-reference readback is not calibration provenance. SCD4x reset clears all settings and ASC/FRC history, not just the last operation. ASC off never means undoing prior correction. Preserve the existing sensor setting unless explicitly changed, persist a changed ASC setting only once through its manufacturer-supported mechanism, and do not create a project backup/restore or periodic checkpoint. Unconfirmed mutating transactions shall not be blindly replayed; report the uncertainty and restore ordinary acquisition separately. No real calibration or sensor reset is permitted as implementation validation; use protocol/lifecycle fakes. This narrow accepted exception supersedes the current prohibitions in `MAINT-009`/`MAINT-010` and `DEC-168`, not the no-baseline-persistence rule. |

## 11. Connectivity and external services

### 11.1 Wi-Fi, IP, and time synchronization

| ID | Requirement |
|---|---|
| NET-001 | The maintained connected product shall include one 2.4 GHz station service whose initialization, loss, reconnect, or failure cannot stop local sensor acquisition, evaluation, display, diagnostics, or local recovery. Absence of a configured station profile controls provisioning behavior rather than excluding the service from the build. Network work shall use bounded tasks, queues, buffers, retries, and timeouts included in the connected-profile resource evidence. |
| NET-002 | When no valid Wi-Fi configuration exists, or when the owner explicitly requests network recovery through a locally confirmed system/diagnostics action, the device shall enter a resource-bounded captive-portal access-point mode. The captive portal shall provide the same complete Web status, configuration, inventory, maintenance, and diagnostic capabilities as LAN access, through the same handlers, registry, authorization, and confirmation rules; it shall not become a second reduced configuration implementation. The device shall therefore remain fully configurable where no external network exists, and an explicitly selected standalone captive mode shall not expire into an unreachable state merely because no station network is available. Committing station-network settings may initiate a station connection, but failure shall keep a locally reachable, diagnosable, explicitly controllable access path rather than discard the configuration UI. |
| NET-003 | The network registry shall support DHCP and static IPv4 modes. Static mode shall transactionally validate and store address, prefix/netmask, gateway, and DNS configuration as one coherent generation; an invalid or incomplete generation shall not replace the previous working configuration. |
| NET-004 | Ordinary station reconnect shall use bounded backoff and shall expose current link/IP state, last disconnect/failure reason, attempt counters, and provisioning availability to diagnostics. The device shall not automatically maintain an indefinite provisioning AP merely because a previously configured network is temporarily unavailable. |
| NET-005 | Time synchronization shall use a bounded explicit user-configured SNTP server list when non-empty and otherwise use the firmware default `pool.ntp.org`. DHCP shall continue to configure station addressing and DNS where applicable but shall not supply or replace the station's SNTP policy. Failure of an explicitly selected server shall not silently contact the firmware-default tier. The active source, last success/failure, and synchronization state shall be diagnostic. Successful synchronization shall update MCU wall time and the accepted RTC through the wall-clock service without changing monotonic scheduling semantics. |
| NET-006 | The firmware shall not implement automatic router configuration, UPnP/NAT-PMP port mapping, dynamic-DNS registration, cloud relay, outbound remote-management tunnel, or public-exposure detection. The maintained product contract is local-network access; deliberate exposure by an owner is outside the supported deployment profile and does not relax authentication, secret handling, input validation, or bounded-resource requirements. |
| NET-007 | Each captive-access activation shall advertise `Enenra-XXXXXX`, where `XXXXXX` is the uppercase hexadecimal suffix formed from the low 24 bits of the device base MAC. The same suffix may identify the device in local presentation and its `.local` hostname, but it is public discovery metadata and shall never be treated as authentication or proof of possession. The access point shall use WPA2-Personal with a fresh uniformly generated eight-decimal-digit passphrase for each activation. The passphrase shall remain only in volatile memory for that activation, be shown by the local bootstrap/recovery presentation while applicable, and never be persisted, returned by an API, or emitted at INFO or a higher ordinary log level. A deliberately DEBUG-instrumented local build may emit it under the dedicated `network` diagnostic tag and shall mark the record as sensitive. |
| NET-008 | A captive-AP activation shall have no inactivity or maximum-lifetime timer. It shall start only under `NET-002`, remain active throughout any station-configuration trial, and end only after an explicitly confirmed stop or 120 seconds after a candidate station profile has associated and obtained its applicable DHCP/static IP configuration. A failed trial shall preserve the previously accepted station profile and leave captive access active with the failure reason. Ordinary later loss of a previously accepted station connection shall follow `NET-004` and shall not start an AP. While captive access and a station trial coexist, the single ESP32-S3 radio shall use AP+STA mode; the AP follows the station channel without creating another network/repeater/NAT role, and its current activation passphrase remains unchanged across any channel transition. The captive AP shall accept at most two associated clients. The one shared LAN/captive HTTP service shall accept at most six open client connections and serialize state-changing transactions; excess work shall fail promptly with a bounded retryable response rather than allocate an unbounded queue. |
| NET-009 | The station-network profile shall default to DHCP. Static IPv4 mode shall require one unicast host address and a prefix length from 1 through 30; an optional gateway shall be a distinct unicast host in the same subnet, and at most two optional DNS entries shall each be a unicast IPv4 address. Fields belonging only to the inactive addressing mode shall not affect that mode. The stable station hostname shall be `enenra-XXXXXX`, with mDNS name `enenra-XXXXXX.local`, using the lowercase form of the `NET-007` device suffix. The explicit SNTP list shall contain at most three non-empty DNS hostnames or IPv4 literals. A non-empty explicit list completely selects those candidates; an empty list selects `pool.ntp.org`. DHCP option 42 shall not participate in SNTP selection. |
| NET-010 | A station-network candidate shall be validated completely before radio reconfiguration. Structurally invalid settings shall fail synchronously and shall not start a connection trial or the 120-second handover. The same bounded trial may originate through active captive access or ordinary LAN access; a LAN-origin trial shall not activate captive access. An explicit association/authentication/IP rejection shall end the trial as soon as the platform reports it; a trial without a conclusive result shall time out after 30 seconds. Either failure shall retain the previous accepted profile and shall retain captive access only when that path was already active. Successful commit shall start the 120-second handover only for an already-active captive path. After ordinary loss of an accepted station connection, the first reconnect attempt shall be immediate, followed by delays of 1, 2, 4, 8, 16, and 30 seconds and then 30 seconds between later attempts until success or explicit configuration change. Reconnect deadlines shall use monotonic time and shall not start captive access. |
| NET-011 | The maintained product shall store at most one accepted station-network profile and shall not implement a preferred-network list or roaming policy. A configured profile shall contain a 1–32-byte valid UTF-8 SSID with no embedded NUL, an exact unnormalized 8–63-byte valid UTF-8 Personal passphrase, and a `hidden_ssid` boolean defaulting to false. The station shall negotiate WPA2-Personal or WPA3-Personal without exposing a user security-mode selector; open, WEP, WPA-only, Enterprise/EAP, raw 64-hex-PSK, BSSID-pinned, and per-band profiles are unsupported. Empty SSID plus empty passphrase represents no configured station network; every partial or out-of-range credential generation shall be rejected atomically. The passphrase is a write-only secret under `CFG-013`; ordinary reads may return the SSID, hidden flag, and configured/not-configured state but never the passphrase. |
| NET-012 | While captive access is active, the device shall provide bounded legacy captive-network discovery compatibility by answering supported IPv4 DNS address queries with the captive AP address and redirecting otherwise unknown HTTP requests to the shared Web root with a non-empty, non-cacheable response. The responder shall stop with captive access, shall not forward arbitrary DNS traffic, shall not intercept HTTPS, and shall not weaken the WPA2 or owner-authorization boundaries. Automatic presentation by a client OS is best-effort rather than guaranteed; the direct AP address shall remain a supported fallback. DHCP option 114 shall not advertise a non-conforming HTTP page as a standards-based CAPPORT API. A future conforming option 114 path would require a separately accepted HTTPS RFC 8908 API and PKI boundary. |
| TIME-001 | The MCU system wall clock and every persisted or exchanged absolute timestamp shall use UTC. One project-owned ordinary, non-secret, live `system.time_zone` setting shall be the sole local-civil-time policy for Web, local display, weather presentation, and later schedules; no provider, presentation adapter, or RTC driver shall own an independent time zone. Its value shall be an exact IANA identifier from the build-pinned catalogue, bounded to 64 UTF-8 bytes and defaulting to `Etc/UTC`. Firmware shall resolve that identifier to a generated const POSIX rule and apply it through the platform time library; neither the derived rule nor provider offset data shall be persisted. Catalogue/rule changes require a deliberate firmware update and shall preserve backward-compatible IANA aliases where supplied by the pinned data. |
| TIME-002 | One project-owned wall-clock service shall expose bounded system-wide wall-time availability, validity, source, last synchronization result, and synchronization age. It shall arbitrate RTC seeding, SNTP/manual updates, and RTC writeback under `HW-043` without changing the monotonic scheduling authority in `HW-041`. A consumer shall observe this shared state rather than infer time validity from formatted dates or provider responses. |
| TIME-003 | A location lookup may suggest an IANA time-zone identifier, but applying that suggestion shall require an explicit user-visible choice and a validated system-setting transaction. It shall never silently replace the configured system time zone. Provider timestamps shall be normalized to UTC; local formatting and the meaning of a local calendar day shall use only the accepted system time zone. |
| TIME-004 | Manual wall-clock synchronization shall be a separate non-persistent system operation rather than a configuration setting. The bundled Web Settings surface shall show the current shared system time and provide one action labelled “Synchronize from this browser”; the browser shall submit its current UTC Unix time, bounded to calendar years 2000 through 2199, without a free-form date editor. The request shall use the ordinary per-transaction owner authorization in `WEB-002`/`SEC-006`, pass through the station task to `TIME-002`, and expose a separate bounded secret-free operation result. Success shall set the MCU clock to `valid` with source `manual`; a later new SNTP synchronization shall normally supersede that source. The operation shall write no NVS state. When an accepted RTC is present, failure to write, clear device-invalid state, or verify the RTC after the MCU clock was set shall preserve usable current-boot `valid/manual` system time and complete with the warning `system_updated_rtc_failed`; RTC health shall remain separately diagnostic. |
| LOC-001 | One project-owned common system location shall own the ordinary, non-secret, live settings `system.location.latitude`, `system.location.longitude`, and `system.location.label`. Coordinates shall be WGS84 values bounded to latitude -90 through 90 degrees and longitude -180 through 180 degrees with six-decimal-degree persisted resolution. The label shall default to empty, contain at most 96 bytes of valid UTF-8, and reject control characters and a non-empty value consisting only of whitespace. Weather, presentation, and future local astronomical/schedule consumers shall use this shared location rather than persist an independent copy; disabling one consumer shall not erase it. Location and `system.time_zone` shall remain separate settings because applying a Geocoding time-zone suggestion requires the explicit choice in `TIME-003`. |

### 11.2 LAN Web interface

| ID | Requirement |
|---|---|
| WEB-001 | The maintained connected product shall include one LAN/captive-local Web presentation/control adapter. Its first page shall provide an unauthenticated read-only projection of the latest complete station status with the same environmental, action, device-health, quality, and freshness semantics as the local main display. Read-only configuration, inventory, maintenance capability, and diagnostic views may also be unauthenticated but shall remain bounded and secret-redacted; read authority shall never imply state-changing authority or expose raw competing sensor streams. |
| WEB-002 | Every state-changing Web request shall carry the owner password in that same request when an owner password is configured and shall invoke the applicable shared owning service only after authorization. The product shall not implement a login, cookie, bearer token, server-side session, or a separate user-name/account model. When no owner password is configured, state-changing requests are deliberately accepted without that credential and every Web page shall show a persistent prominent prompt to set one. Locally confirmed operations remain locally confirmed regardless of Web password state. Request, body, URI, header, connection, and concurrency limits shall be bounded. |
| WEB-003 | Web shall expose the complete enabled configuration registry. Ordinary mode shall show ordinary settings and hide expert settings by default; explicitly enabling expert disclosure shall reveal the same owner's advanced settings without creating a second account or permission role. Web shall show validation errors, active versus pending/restart-required state, and transaction outcome without reimplementing registry rules. |
| WEB-004 | LAN and captive-portal access shall serve the same locally hosted Preact and TypeScript application built reproducibly with pinned Vite tooling. Its accepted styling pipeline shall use one project-owned human-readable design-token source, build-time Tailwind CSS, and only explicitly whitelisted DaisyUI component families behind a small project presentation vocabulary; it shall not introduce Svelte/SvelteKit, a browser-side styling runtime, built-in DaisyUI themes, a runtime CDN/external UI asset service, or a custom cross-platform widget framework. The token source shall deterministically generate Web CSS/Daisy theme values and future display C/C++ constants without making Tailwind or DaisyUI authoritative for product semantics. Thin project components may centralize repeated layout, accessibility, behavior, or domain formatting but shall not merely rename library classes; runtime API values shall map explicitly to a bounded presentation tone rather than construct Tailwind classes dynamically. The Web client shall preserve the local display's palette and semantic state meanings where appropriate while meeting Web contrast/readability and responsive-layout needs rather than pixel-copying the display. Generated minified/compressed/bundled assets shall be recreated from checked-in human-readable sources and pinned lock/configuration files; generated firmware arrays or distribution output shall not be authoritative source artifacts. Compressed flash size, HTTP heap/stack/concurrency cost, dependency closure, and supported-browser/captive-browser behavior shall be bounded and measured in the connected profile. |
| WEB-005 | The bundled client shall present current values as responsive data tiles and shall support bounded time-series charts. Chart rendering executes in the browser; the firmware shall not rasterize Web charts. When trend charts are enabled, one pinned uPlot dependency behind one Web component shall render them; no chart package shall own acquisition, reduction, quality interpretation, or environmental assessment. |
| WEB-006 | The first current-status implementation shall use `fetch` polling of the private API no more often than once per second while the page is visible. It shall allow HTTP entity validation against the current `StationModel` generation, shall not overlap an unfinished poll, shall suspend or substantially reduce polling for a hidden page, and shall use bounded retry backoff after failure. Every API read, including body consumption, shall terminate within ten seconds, aborting a stalled read and allowing the existing retry/refresh flow to recover; visibility changes shall not abort healthy reads. Server-sent events, WebSocket, and long-polling are not required for this release. |
| WEB-007 | The Web configuration editor shall retain a browser-side draft and submit the maximum coherent set of dirty settings as one bounded transaction with the expected current configuration revision. One owner-password confirmation authorizes that complete transaction; server-side validation and commit shall either apply the complete accepted generation or apply none of it. Wi-Fi credential replacement and station IP/time-profile changes shall be separate network transactions: a credential replacement shall carry one complete new Wi-Fi passphrase, while an IP/time-profile change shall preserve the stored credentials inside the device and shall neither require nor accept that Wi-Fi passphrase from the browser. Network changes that may remove the current access path, owner-password replacement, firmware update, locally confirmed/destructive actions, and service-specific maintenance shall remain separately explained transactions because their effects or confirmation rules differ. |
| WEB-008 | A password being entered may be revealed only by an explicit local control associated with that input; this affects only the current browser-side draft and shall not retrieve or reveal a stored secret. The owner password shall not be persisted in browser storage, reused as a cookie/token, inserted into a URL, or retained after the submitted transaction completes. API and application logging shall redact request secrets and shall not log request bodies containing them. |
| WEB-009 | The private Web API shall provide documented bounded routes for the current station projection, volatile trend history, secret-redacted configuration views/transactions, and the enabled inventory/diagnostic/maintenance/control services. It shall stream or chunk responses whose encoded representation can exceed the fixed HTTP work buffer rather than allocate the complete encoded body in RAM. |
| WEB-010 | Private Web routes and payloads shall not carry a public API version, compatibility guarantee, or third-party integration commitment. The bundled client and firmware handlers shall be built, changed, and tested together. Documentation exists to make the implementation understandable and testable; unsupported external callers assume all breakage risk. |
| WEB-011 | Web current-status polling and rendering cadence shall be browser-owned and independent of sensor acquisition, evaluator windows, trend buckets, and `StationModel` publication. While visible and healthy, the client shall start its next non-overlapping status poll one second after the preceding poll completes; it shall suspend polling while hidden and resume immediately when visible. Entity validation shall prevent unchanged generations from causing state replacement or repaint. This cadence is fixed product behavior, not a persisted or user-configurable setting, and the client shall not alter metric value, timestamp, quality, provenance, or evaluator result. |

| WEB-012 | The Web Status summary shall reuse the primary display's semantic selection: CO2/eCO2 alternatives, paired PM2.5/PM10, VOC Index/tVOC alternatives with independent NOx and formaldehyde, and paired temperature/humidity. It shall expose each participating reading's existing evaluator result, including window/dwell and provisional semantics, separately from source quality, proxy identity and hardware fault. Physical source identity remains in diagnostics. The client shall not calculate Room-condition thresholds or hide independent pollutants. Supported readings shall show three-hour trends from at most 36 existing five-minute buckets, with gaps and limited-quality evidence retained. These compact suffixes may be fetched sequentially on visible Status, cancelled on page exit/hiding, and refreshed no more often than every five minutes. The selected 24-hour history chart and its lazy single-metric behavior remain available under `HIST-008`. |

For `WEB-012`, an initially empty compact series shall receive its first-data read when its selected
canonical input becomes usable. This initial-data acquisition shall not refresh already populated
series or shorten their five-minute periodic refresh interval. Returning to visible Status from a
hidden browser tab shall conditionally refresh its compact series immediately. The ordinary refresh
interval applies while the page remains visible.
Gases, Particles and Microclimate group headings shall display one icon each. Reading headers shall
display the applicable current measurement quality indicator and evaluator result. The quality
explanation shall be available by hover, tap or keyboard focus.
An unavailable current reading shall still identify its unit when the station provides it.

Under `WEB-004`, primary Web navigation shall retain its position across Status, Diagnostics and
Settings, independently of page title, connection state and document scroll. Diagnostics and Settings
shall provide same-level links to their section headings in reading order. Settings groups shall use
a single vertical sequence, and section jumps shall preserve visible keyboard focus at the heading.

### 11.3 MQTT and external weather

| ID | Requirement |
|---|---|
| MQTT-001 | The maintained connected product shall compile one runtime-optional MQTT publisher behind a project-owned output-adapter boundary. It shall default to disabled, consume only complete published `StationModel` generations, and remain independent from local acquisition, evaluation, presentation, diagnostics, and recovery. Broker loss, authentication failure, or reconnect shall not block or invalidate local operation. An enabled publisher shall wait for usable station IP and a valid shared UTC wall clock (`TIME-002`) before opening a broker session or publishing. Local measurements, history, display, Wi-Fi setup, local Web and time synchronization shall continue independently. |
| MQTT-002 | MQTT connection, credential, topic, publication, and availability behavior shall be configured only through the shared registry. The settings shall be `mqtt.enabled` default `false`; `mqtt.broker_host` as 1–253 bytes of valid DNS-name or textual IPv4 data when enabled; `mqtt.broker_port` as 1–65535 default 1883; `mqtt.username` as 0–128 valid UTF-8 bytes; write-only secret `mqtt.password` as 0–256 valid UTF-8 bytes; and expert `mqtt.publish_interval` enum `15_seconds|30_seconds|60_seconds|300_seconds` default `60_seconds`. Empty username/password means anonymous access; a non-empty password requires a non-empty username, while username without password is valid. The current local-LAN profile supports plaintext TCP only and accepts its lack of transport confidentiality/server authentication as the same deliberate local-network limitation as HTTP Web; TLS/custom trust remains a later extension. |
| MQTT-003 | MQTT shall not become an alternate sensor, aggregation, evaluator, configuration, inventory, or maintenance authority. The current profile shall expose no command, request/response, maintenance, or configuration-subscription topic. Remote commands require a later authenticated, authorized, replay-bounded contract and are not implied by telemetry publication. |
| MQTT-004 | The current profile shall derive `<device-id>` as all 48 bits of the Wi-Fi STA base MAC encoded as 12 lower-case hexadecimal digits without separators, use client ID `enenra-<device-id>`, and expose exactly `enenra/<device-id>/state` plus `enenra/<device-id>/availability`. Human-facing hostname/AP suffixes may remain shorter and shall not replace this collision-resistant integration identity. It shall not publish one topic per metric or sensor, and Home Assistant MQTT Discovery remains outside the current profile. |
| MQTT-005 | Each state publication shall be one bounded JSON object with integer `schema` equal to 1, `device_id`, complete-model `generation`, `created_ms`, publish-time `age_ms`, Unix-seconds `published_at_utc` (nullable in previously published schema-1 payloads), `room`, `metrics`, and `devices`. `room` shall carry available/level/quality/reason/factor/action; each canonical metric shall carry id/typed value/unit/acquired_ms/age_ms/quality/reason/source; each live accepted device shall carry instance/family/model/state/last_success_ms/age_ms/last_error(status/context/io_operation/detail)/consecutive_errors. Presentation text, raw competing metrics, bus/address details, history, and configuration shall be absent. State shall use QoS 0 retained; it is only the latest current snapshot. |
| MQTT-006 | The publisher shall use the selected 15/30/60/300-second monotonic cadence, publish the newest complete snapshot immediately after a usable broker session, and advance publication when Room level/quality/reason/factor/action, canonical metric availability/quality/reason/source, or device lifecycle/error state materially changes. Transition-driven updates shall coalesce for five seconds and retain only the newest snapshot; numeric value change alone shall wait for cadence. A successful publication restarts the cadence deadline. No pending/offline history shall exist, and reconnect shall publish only the latest complete generation. |
| MQTT-007 | Availability payloads shall be exactly `online` and `offline`, use QoS 1 and the retain flag, and be independent from retained state. The connection shall register retained `offline` as its broker-managed Last Will before session establishment, then publish retained `online` after the session is usable. A controlled MQTT disable or graceful disconnect shall attempt retained `offline` and allow up to five seconds for its matching QoS-1 acknowledgement outside the station task; if acknowledgement is absent, transport-owner closure shall precede orderly teardown so DISCONNECT cannot suppress the broker Will; an unexpected disconnect shall rely on the broker's Will. |
| MQTT-008 | Consumers shall use availability plus the state payload's accepted generation/time/freshness fields rather than infer liveness from the existence of retained state. Retained state and availability shall not create persistent measurement history in device NVS. MQTT diagnostics shall expose bounded enabled/session/publication/failure state without returning broker credentials or plaintext secrets. |
| WTHR-001 | The maintained connected product shall provide Open-Meteo, WeatherAPI.com, and Yandex Weather adapters behind one project-owned weather-provider interface, with exactly one owner-selected active provider. Weather is runtime-optional rather than a supported build variant and shall default to disabled; the default selection is Open-Meteo. Protocol, endpoint, authentication, provider schema and condition-code types shall remain inside infrastructure adapters. Adding another reviewed adapter shall not require provider-specific branches in weather presentation or local environmental evaluation. |
| WTHR-002 | The weather service shall publish one bounded presentation-neutral snapshot containing provider/source identity, the shared system latitude/longitude and display label used for the acquisition, requested values, UTC and monotonic acquisition metadata, freshness/expiry, and typed last-result state. The snapshot and cache shall remain volatile and may be lost completely on reset or power loss. |
| WTHR-003 | Weather is presentation-only in the current iteration. Missing, failed, stale, expired, unconfigured, or disabled weather shall not stop local monitoring, alter the station-owned Room condition or action, replace a local canonical sensor metric, or remain displayed as current. Any future evaluator use requires a separately accepted explicit external-input contract and deterministic freshness/failure behavior. |
| WTHR-004 | The weather service shall be the only owner of runtime Forecast requests, request pacing, retry, parsing, cache, and freshness. Local display and LAN/captive Web presentation shall consume its shared snapshot and shall not issue Forecast requests, maintain a second weather cache/retry loop, or derive environmental recommendations independently. `WTHR-006` is a narrow configuration-time Geocoding exception and does not transfer runtime ownership. |
| WTHR-005 | Weather registry settings shall include ordinary live `weather.enabled` default `false`, ordinary live `weather.provider` enum with values `open_meteo`, `weatherapi`, `yandex` and default `open_meteo`, and the expert live refresh enum 15 minutes, 30 minutes, 1 hour, or 3 hours defaulting to 1 hour. Enabling shall require valid shared `LOC-001` coordinates, a non-empty valid shared label, and the selected adapter's required credentials. One authorized transaction may set these together. Disabling shall stop provider/retry work and clear volatile weather data without erasing shared location or stored credentials. Provider selection shall not change location, time zone, or unrelated settings. |
| WTHR-006 | The bundled Web client may query the official Open-Meteo Geocoding API directly over its documented CORS interface only while the owner searches for a system location. It shall use no browser geolocation. A selected result shall prefill editable `LOC-001` latitude, longitude, and display label plus an optional `TIME-003` time-zone suggestion; manual coordinate and label entry shall remain available when external lookup is unavailable. This external data request shall not download executable/UI assets, enter firmware weather cache state, or bypass the configuration transaction and owner-authorization rules. The Web connection policy shall allow only the exact accepted Geocoding origin required by this flow. |
| WTHR-007 | The common current record shall accommodate condition, air/apparent/dew-point temperature, relative humidity, precipitation amount, wind speed/direction/gusts, and visibility. The forecast shall accommodate condition, air temperature, precipitation probabilities and amount within a bounded next-six-hour window, with at most six records. Each adapter shall request the compatible fields available under its supported access profile; missing optional fields or incomplete hourly coverage shall remain explicit under `WTHR-014`/`016`, not fail an otherwise usable response. Native hourly data shall retain the six anchored slots below. Provider daily aggregation, adapter-interpolated 15-minute data, and provider sunrise/sunset remain outside this contract; future solar calculations remain local and independent of weather. |
| WTHR-008 | For a configurable profile, successful refresh cadence shall be no faster than the configured interval or the profile minimum, whichever is longer. Yandex Smart Home shall use its fixed one-hour profile interval. Web shall show it as read-only in expert settings and shall preserve the configured preference for Open-Meteo and WeatherAPI.com. Failed-request retry floors remain 1 minute, 5 minutes, 15 minutes, then 30 minutes. Documented server delays, quota/reset hints and profile request budgets may lengthen these bounds and shall apply to retries and multi-request acquisitions as well as successful refreshes. Expose configured and effective timing separately. Prerequisite recovery permits one immediate attempt only when provider restrictions allow it. Persistent authorization/plan errors shall not cause rapid repeated requests. |
| WTHR-009 | Product freshness ceilings remain current `fresh` through 3 hours and retention through 6 hours, forecast `fresh` through 24 hours and retention through 48 hours after acquisition. Explicitly applicable provider/profile retention or validity limits shall shorten, never extend, those ceilings. The service shall expose and enforce effective expiry, including clearing values whose permitted retention ends. Provider data time and covered forecast range remain separate from acquisition age: refetching identical old data does not advance its valid time, and past forecast periods shall not be presented as future. Failed refreshes shall not extend expiry. Presentation shall label stale data and hide expired numeric values. |
| WTHR-010 | The service shall observe shared station-network/IP availability and `TIME-002` wall-clock validity before provider requests. Its bounded lifecycle shall distinguish `disabled`, `unconfigured`, `waiting_for_dependencies`, `fetching`, `ready`, `stale`, and `provider_failed`; a usable partial record may be `ready` with explicit field/coverage availability. Typed results shall distinguish transport/TLS/HTTP/payload failure, authentication failure, quota/rate restriction, unsupported access profile, and unavailable location/coverage. Missing required credentials mean `unconfigured`. Provider results shall not falsely change shared station-network state. |
| WTHR-011 | Every weather surface shall identify the selected source. Development Web shall show one source link using the provider name and attribution address. Before serving provider data to end users, satisfy applicable attribution, branding and notice requirements under `WTHR-012`. A constrained display may use abbreviated attribution only when permitted, with complete attribution in a local About/system surface. Initial profiles are Open-Meteo's free non-commercial no-key API, WeatherAPI.com's free API using the owner's key, and Yandex Weather for Smart Home using the owner's personal key. A profile's available fields or rights shall not be inferred from another plan or API of the same brand. Paid/commercial profiles require separate reviewed support. |
| WTHR-012 | A source or development-binary release may contain default-disabled adapters without provider traffic or bundled account credentials. Weather data shall be limited to the current volatile operational snapshot for the owner's device and its local presentation. Enenra shall provide no caching proxy, third-party redistribution service, persistent forecast archive, or historical replay. Before public distribution, review current terms for this exact use, attribution, notices, endpoint/access profiles and any unresolved interpretation of operational snapshot retention. Personal-use integration shall not be represented as included commercial service for sold devices/kits. The project license grants no access rights to weather services. |
| WTHR-013 | Weather-provider `start`, `poll`, and `cancel` calls made by the station task shall be bounded non-blocking mailbox operations and shall perform no DNS, socket, TLS, HTTP, or response parsing. Exactly one statically created CPU0 worker at priority 4 shall exclusively own those operations and the ESP-IDF transport handles, sleep without periodic work while idle, carry at most one current request and one terminal result, discard results from cancelled/superseded generations, and enforce one 15-second total request deadline, including connection, progressing headers/body, overflow rejection and a final deadline check before success. With the pinned ESP-TLS connector, establishment may occupy that isolated worker for the remaining request deadline as one bounded native step; cancellation is observed before and after it and between every later non-blocking transport step. Synchronous resolver or connector latency shall delay only the worker and never local station work. The worker shall expose lifetime stack-high-water and actual execution-placement evidence under `DIAG-020`. |
| WTHR-014 | Every common value shall carry independent validity; unavailable is not zero, clear weather, calm wind or zero precipitation probability. Distinguish unsupported-by-profile from missing/invalid-in-response data in bounded metadata. Preserve all compatible supported values rather than reducing the contract to the least capable provider. A usable acquisition contains at least one valid timestamped current or forecast air-temperature value; current and forecast availability are independent. Presentation shall use the same field formatting and unavailable treatment for every provider, with no provider-specific numeric fallbacks. Unknown extra source fields shall not expand storage or invalidate supported data. |
| WTHR-015 | Adapters shall normalize temperatures to Celsius, relative humidity/probabilities to percent, wind speed/gusts to km/h, wind-from direction to degrees from true north, visibility to metres and precipitation amount to millimetres of liquid-water equivalent for its declared period. Conditions shall use Enenra-owned stable categories `unknown`, `clear`, `partly_cloudy`, `cloudy`, `overcast`, `fog`, `drizzle`, `rain`, `showers`, `snow`, `snow_showers`, `sleet`, `freezing_rain`, `hail`, `thunderstorm`, `haze`, `dust`, `sandstorm`, `smoke`, and `smog`. Unmapped source codes shall become `unknown`, never a guessed numeric range. Display wording/icons shall depend on these categories, not source codes, text or icon URLs. |
| WTHR-016 | Records shall distinguish valid UTC time, provider update/issue time when supplied, and monotonic/UTC acquisition time, plus observation/model/mixed/unknown origin where documented. Period quantities shall identify their start/end and actual temporal resolution. Keep probabilities of any precipitation, rain and snow distinct; do not invent total probability by summing or taking the maximum of rain/snow probabilities. Do not relabel instantaneous intensity as accumulated amount, snow depth as water-equivalent precipitation, or multi-hour values as hourly. No adapter shall interpolate, repeat or shift records to fabricate missing hourly coverage. Unsupported conversions remain unavailable; presentation shall label the actual phenomenon and period. |
| WTHR-017 | Each compiled adapter/access profile shall declare bounded identity/attribution, potential current/forecast fields, horizon and temporal resolution, authentication requirements, request-cost/minimum-cadence rules and applicable retention policy. Actual per-response availability remains separate because region, time and account permissions may reduce coverage. These descriptors shall drive provider settings and capability explanations without provider-specific branches in weather views. Descriptors and supported destinations are reviewed firmware data, not downloaded executable configuration. |
| WTHR-018 | Store initial keyed-provider credentials separately as write-only secret `weather.weatherapi.api_key` and `weather.yandex.api_key`, each empty by default and bounded to 256 printable ASCII bytes. Empty is allowed only when that keyed provider is not enabled. Reuse registry authorization, secret readback and persistence policy; return only configured/not-configured state, and redact secrets from logs, URLs, diagnostics and exports. A provider/location/active-credential change shall cancel the old generation, clear its operational snapshot and publish only results matching the newly committed configuration. Never send one provider's credentials to another destination, automatically switch provider, blend sources, or poll inactive adapters. |
| WTHR-019 | Extensibility shall preserve one worker, one active acquisition/result, one operational snapshot and fixed-capacity ownership. A reviewed adapter may perform a bounded sequence of requests within the same total deadline and declared request budget; publication remains atomic and marks missing portions explicitly. Estimate shared maximum transport/parser buffers and per-adapter constant metadata before implementation; provider count shall not multiply recurring tasks or full response buffers. Future header/query/bearer authentication, account-specific hosts, sparse/coarse forecast series and partial responses shall fit the adapter boundary without introducing generic plugins, arbitrary user URLs, a runtime schema engine or an unbounded provider map. |

The six-hour range is anchored to the valid UTC wall-clock observation at refresh start: the first hourly slot
is the next whole UTC hour, strictly after that observation, followed by five hourly slots. For example,
a refresh at 10:30 requests 11:00 through 16:00; one starting exactly at 10:00 also starts at 11:00.
That range remains attached to the cached acquisition, not shifted on each presentation poll. Network
completion time remains the acquisition/freshness timestamp and can cross an hour boundary independently.
Missing slots remain explicit coverage gaps. A coarser provider may supply fewer timestamped records within
the same window with its true period metadata; it shall not be expanded into six invented hourly records.

## 12. Security and privacy

The maintained connected profile is designed for a trusted local network, but local-network placement is
not an authentication boundary. Deliberate Internet exposure is unsupported under `NET-006`; it does not
waive the requirements below.

| ID | Requirement |
|---|---|
| SEC-001 | Data received from peripherals and any developer/user input shall be length-bounded where applicable and validated before use. |
| SEC-002 | Wi-Fi passphrases, Web owner credentials/verifiers, MQTT credentials, provider tokens, and equivalent secrets shall follow `CFG-013`: no product API, page, diagnostic, log, support/export path, or unauthenticated memory/status projection shall return their plaintext after submission. Secret-entry fields shall be blank/write-only on later views and shall expose at most configured/not-configured state. |
| SEC-003 | Every persisted secret in the maintained connected release profile shall use ESP32-S3 HMAC-based NVS encryption with a unique device HMAC key held in a read-protected eFuse key block and runtime-derived NVS encryption keys. This profile protects a passive external-flash dump; it deliberately does not claim protection from firmware executing on the device. General Flash Encryption, hardware Secure Boot, JTAG/USB/UART disablement, and firmware confidentiality are not release requirements. The owner shall retain unrestricted cable reflash/recovery and may replace the complete firmware. A release build shall not accept real persistent credentials until HMAC-key provisioning, encrypted NVS operation, erase/re-enrollment, and target readout evidence have passed explicit verification; a development build without that profile shall be labelled as providing no at-rest secret protection. |
| SEC-004 | Captive bootstrap shall use the WPA2-Personal passphrase defined by `NET-007` as its physical proof of possession and link protection; an open access point plus plaintext credential submission is prohibited. Eight decimal digits are an accepted usability-first bound for the supported local physical bootstrap threat model, not a claim of resistance to a motivated nearby or offline brute-force attack. On first enrollment, possession grants access to owner-credential creation; after an owner credential exists, state-changing captive requests shall use the same per-transaction owner-password confirmation required by `WEB-002`, while read-only surfaces retain the same public secret-redacted behavior as LAN access. |
| SEC-005 | The configured owner password shall be a valid UTF-8 sequence of 8 through 64 encoded bytes, interpreted as those exact bytes without trimming or Unicode normalization. It shall be represented only by a versioned PBKDF2-HMAC-SHA-256 record containing a cryptographically random 16-byte salt, 3,200 iterations, and a 32-byte verifier; the record shall identify its format, algorithm, and work factor so a later implementation can reject or deliberately migrate an incompatible record. Salt generation shall use the platform cryptographic RNG only after valid entropy is available. Verification shall compare the fixed-length result in constant time. No recoverable password or project pepper shall be stored. Project-owned plaintext/derived-password buffers shall be fixed-capacity, shall not outlive the request, and shall be explicitly zeroized after use. The verifier record is a secret under `SEC-003`. The 3,200-iteration work factor is an ESP32-S3 target-measured embedded bound of approximately 402 ms at 160 MHz under the accepted passive-flash-dump threat model; it is not a generic server password-storage claim. Authorization remains per state-changing transaction under `WEB-002`; no session identifier or replay token is issued. The maintained LAN/captive Web transport is HTTP-only and does not provide TLS certificates or same-LAN confidentiality/server authentication, so observation, modification, credential capture, or replay by a hostile LAN peer is an explicit unsupported-deployment limitation rather than a claim addressed by custom application cryptography. WPA2 protects only the captive-AP radio link. |
| SEC-006 | State-changing endpoints shall enforce authentication and operation-specific authorization/confirmation before parsing is allowed to mutate product state. At most one owner-password verification may be in flight. The first two consecutive failed verifications add no post-failure lockout; failure 3 shall schedule 1 second, failures 4 through 7 shall schedule 2, 4, 8, and 16 seconds respectively, and failure 8 and later shall schedule 30 seconds. During an active lockout or another in-flight verification, the server shall return `429` with a bounded `Retry-After` and shall not run PBKDF2. The single global failure state shall be volatile, shall create no per-client/IP table or flash write, and shall reset after a success or five minutes with no failed attempt. Missing and incorrect credentials shall have the same externally visible authentication failure and shall not disclose verifier/internal state. Factory reset and any operation classified as locally confirmed shall not be completed solely by a Web request. |
| SEC-007 | Connected release acceptance shall document the threat boundary and verify secret redaction, unauthorized request rejection, malformed/oversized input handling, bounded concurrent connections, provisioning exit/recovery, HMAC-based NVS protection against passive external-flash readout, unrestricted owner reflash/recovery, and dependency vulnerability review. Hardware Secure Boot, general Flash Encryption, and JTAG/download restrictions shall remain disabled unless a later optional hardened profile separately justifies and verifies their DIY ownership consequences. A future OTA implementation may require software verification of signed update images without enabling hardware Secure Boot. |
| SEC-008 | Every state-changing private-API route shall accept only a bounded non-simple JSON request with a project-specific request header, reject simple form/text/multipart mutation content types, reject cross-origin requests, expose no permissive CORS policy, and validate request origin/host when the browser supplies that metadata. `GET`, `HEAD`, and `OPTIONS` shall never mutate product state. These controls remain required when the owner password is unset so an unrelated Web origin cannot silently use the intentionally unauthenticated local mutation authority. The target shall bind public and mutating API Host authorities to its actual receiving IPv4 address or configured device hostname with optional `.local`, case/final-dot normalization and the actual HTTP port; matching Origin alone is insufficient. Foreign captive navigation shall redirect to the actual device address, not retain the foreign authority. Header/body/response transport shall share a five-second monotonic request budget, and rejected unread bodies shall close without unbounded discard. |
| SEC-009 | Initial owner-password creation shall require only the new password while no verifier exists. Replacement of an existing owner password shall require the current password and shall be a separate atomic transaction. Ordinary Web/LAN/captive operation shall provide no action or API route that removes a configured owner password. A malformed/incompatible verifier record shall fail closed rather than reopen mutations. Local diagnostics shall provide a password-only recovery operation requiring at least three seconds of continuous local confirmation followed by a second explicit confirmation; it shall erase only the owner verifier and preserve network, configuration, profile, and accepted-inventory state. The resulting open mutation authority shall immediately restore the persistent unset-password warning. Project-data factory reset shall also erase the verifier. There shall be no remote recovery, backdoor, security-question, or old-password disclosure path; a build without an accepted local input can recover only by erasing project data or reflashing through the owner-controlled cable path. The captive WPA2 proof-of-possession passphrase is a separate volatile AP-association credential and shall not substitute for the owner password after captive association. |

## 13. Diagnostics and logging

| ID | Requirement |
|---|---|
| DIAG-001 | Diagnostics shall expose firmware/build identity, including an exact dependency-aware UTC image timestamp as `YYYY-MM-DD` and `HH:MM:SSZ`, plus reset reason, uptime, memory/resource status, storage status, current configuration version, and health of each enabled subsystem. The timestamp shall change when an active image input or configured build graph produces a new image and shall remain stable for a true no-op incremental build. It is image-identification evidence only and shall not establish operational wall-clock validity. |
| DIAG-002 | Every detected sensor shall expose identity, state, last successful measurement time, last error, retry count, and maintenance state where applicable. |
| DIAG-003 | When enabled, diagnostics shall expose bounded Wi-Fi/IP, SNTP/RTC synchronization, Web, MQTT, weather-provider, authentication, and protected-storage health without exposing credentials, session secrets, provider tokens, or plaintext sensitive configuration. |
| DIAG-004 | Logs shall include timestamp or monotonic time, severity, component, message/event ID, and bounded structured context. |
| DIAG-005 | Log levels and sinks shall be build/runtime configurable within the production security policy. |
| DIAG-006 | In-memory logs and event records shall be bounded and shall define overflow behavior. PoC iteration 1 shall not maintain a persistent log or diagnostic-event store. |
| DIAG-007 | Sensitive values shall be redacted before logging or diagnostic publication. |
| DIAG-008 | Diagnostic collection and publishing shall not block acquisition beyond the agreed timing budget. |
| DIAG-009 | Development/debug builds may expose raw competing measurements through the local serial log; the ordinary user UI shall not become an unbounded raw-data publishing channel. |
| DIAG-010 | The PoC shall maintain a bounded in-memory ring of significant lifecycle, inventory, source-selection, maintenance, and recovery events. Overflow shall replace the oldest event and increment an observable overwrite counter. Reset or power loss may discard the complete ring. |
| DIAG-011 | Diagnostics shall retain the current accepted-versus-found inventory reconciliation result and shall report source fallback separately from the underlying missing/failed-device fault. |
| DIAG-012 | Diagnostics shall expose each declared driver input's current application state and bounded last-result context, including the capability, failure/rejection reason, most recent `applied`/`unchanged`/none outcome, and last successfully physically applied monotonic time and source provenance where applicable. |
| DIAG-013 | Repeated diagnostic records emitted by one orchestration cycle shall carry one bounded cycle-correlation value and a fixed-width stage field so raw acquisition, canonical selection, input application, evaluation, and periodic snapshot records can be grouped visually without separator-only log records. Startup and asynchronous fault records may remain outside a measurement cycle. |
| DIAG-014 | A development diagnostic build shall accept either `all` project-owned DEBUG call sites or a comma-separated set of stable project owner tags. The enabled set shall be fixed at build time, shall not enable unrelated ESP-IDF subsystem DEBUG output, and shall not require a runtime tag registry or dynamic allocation. |
| DIAG-015 | MCU platform/resource diagnostics shall remain outside physical-sensor discovery, canonical environmental aggregation, and evaluator-derived metric contracts. One presentation-neutral diagnostic contract shall expose firmware/platform/reset identity, uptime, enabled-feature facts, and request-time internal-heap, PSRAM, and requesting-task stack and execution evidence (allowed core, observed core, and effective priority) through enabled diagnostics clients. Memory and stack evidence shall include understandable byte counts and bounded utilization percentages. The station composition may accumulate allocation-free scheduler-lateness and station-cycle wall-time evidence at existing cycle boundaries, sample its own lifetime stack high-water mark and execution evidence when one 30-second window closes, and publish that completed bounded window; it shall not create a sampler task, timer, periodic heap/PSRAM scan, serial-only system-diagnostics module, or persistent record. Station-cycle wall time or its share of an observation window shall not be labeled as whole-device or per-core CPU utilization. |
| DIAG-016 | Sensor diagnostics shall render common operation statuses and contexts as stable symbolic English names. The maintained taxonomy shall distinguish transport NACK/timeout/bus failure, response-size and checksum failure, malformed response, non-finite/below-admissible-domain/above-admissible-domain/internally-inconsistent measurement, non-failure `accuracy_not_guaranteed`, configuration mismatch, invalid argument/state, unsupported operation, capacity exhaustion, and manufacturer-reported device fault. Bounded numeric protocol, adapter-native, affected-value-index, or manufacturer detail shall accompany the symbolic fields where available but shall not replace them. A driver with a recurring accuracy caveat may suppress identical consecutive warning records using only current volatile state, but the first report and a later recurrence after return to the guaranteed interval shall remain observable without DEBUG logging. |
| DIAG-017 | A driver shall expose a bounded device-status diagnostic capability when the sensor provides a safe, non-persistent, non-disruptive status/error read usable in its current operating mode. A positive manufacturer-reported internal hardware fault shall be logged at ERROR level. Long-running, production-line, sleep-inducing, calibration-changing, persistent, or otherwise disruptive self-tests shall never be run implicitly by startup, acquisition, or automatic recovery; they require a separately accepted maintenance contract. |
| DIAG-018 | The ordinary firmware profile shall compile and emit WARN and ERROR records only. A deliberately selected diagnostic build may compile project-owned INFO and DEBUG records and raise only the requested stable project owner tags, or all project-owned tags, while unselected project owners and ESP-IDF subsystems retain the ordinary WARN threshold. Periodic successful acquisition, canonical-selection, driver-input, evaluation, and station-snapshot records shall be DEBUG rather than ordinary operational output. Runtime log-level configuration shall not be exposed as a product setting. |
| DIAG-019 | Each live sensor diagnostic shall retain a saturating boot-lifetime acquisition-error count plus the typed status/context/I/O-operation/detail and monotonic time of the most recent acquisition failure. A later accepted measurement shall clear current/consecutive error state normally but shall not erase this transient evidence. The fields shall remain volatile, add no event per successful sample, and be exposed on the common station diagnostic projection without a driver-specific path. |
| DIAG-020 | Platform diagnostics shall expose availability, configured stack bytes, lifetime minimum-free bytes, peak-used percentage, affinity core, last observed core, and effective priority for every project-owned recurring task other than the already represented station task. Collection shall use task-local fixed state or existing publication boundaries and shall not enumerate tasks, allocate, add a sampler, or claim CPU utilization. The first such record is the `WTHR-013` weather worker. |
| DIAG-021 | Web Diagnostics shall expose the committed level, factor, availability, quality and reason for each Room-condition domain from one published station snapshot. A provisional level shall be distinguishable from a ready assessment. Reading diagnostics shall not rerun evaluation or acquisition. |

## 14. Non-functional requirements

| ID | Requirement |
|---|---|
| NFR-001 | All queues, retry loops, buffers, volatile histories, and persistent application records shall have configured finite limits. |
| NFR-003 | A single failed sensor shall not invalidate independent metrics from healthy sensors. |
| NFR-004 | Production builds shall report resource exhaustion and shall avoid silent data corruption or unbounded degradation. |
| NFR-005 | The numeric flash, internal-memory, task-stack, startup, publication, and presentation budgets are defined by `NFR-008` through `NFR-014`, `MEAS-005`, `UI-018`, and `UI-019`. Exact maximum blocking time and watchdog deadlines for the final I2C, storage, and display adapters remain `Q-NFR-006`. |
| NFR-006 | PoC iteration 1 defines no assembled-product accuracy or repeatability guarantee. Any accuracy or performance figure exposed in documentation or diagnostics shall be no better than the positively identified source sensor's manufacturer specification, shall retain its operating-condition context, and shall not be represented as verified accuracy of the assembled station. |
| NFR-007 | The unattended-runtime, automatic-recovery, reboot, committed-state, and volatile-data-loss contracts are defined by `NFR-011`, `NFR-012`, `STORE-003`, and `STORE-010`. |
| NFR-008 | The ordinary release firmware image shall occupy no more than 75% of either 4 MiB application slot in the maintained partition profile. The same image-size limit applies independently to both slots; OTA selection/rollback metadata and required application data remain outside them. This storage reservation does not implement or promote OTA distribution into PoC iteration 1. |
| NFR-009 | After complete initialization of the accepted hardware profile, at least 25% of configured internal heap shall remain free, and every project-owned recurring task shall retain at least 25% of its configured stack as measured by the high-water mark. The 72-hour acceptance run shall show no unbounded downward resource trend attributable to recurring station operation. |
| NFR-010 | Sensor acquisition and bus state, aggregation, evaluation, current `StationModel` publication, configuration/inventory/persistence transactions, RTOS control objects and recurring task stacks, ISR/DMA state, and short-lived credential handling shall not require PSRAM for correctness. A profile may require PSRAM for explicitly bounded bulk volatile services or presentation storage, but unavailable required storage shall be a typed initialization failure rather than a silent placement or capacity change. Every fixed-capacity overflow shall be reported explicitly and shall not produce a partial publication or memory corruption. |
| NFR-011 | The complete acceptance hardware profile shall operate continuously for at least 72 hours with no unexplained MCU reboot, watchdog reset, deadlock, permanent loss of an otherwise recoverable component, or progressive resource exhaustion. Component recovery may repeat indefinitely only through its bounded backoff/rate contract. An ordinary peripheral failure shall not trigger a whole-MCU reboot; any automatic MCU reboot during this acceptance run fails the run even when subsequent startup succeeds. A seven-day run is recommended but is not a PoC release gate. |
| NFR-012 | After an operation reports a configuration or accepted-inventory transaction committed, sudden power loss shall not lose that committed generation. An interrupted transaction may roll back completely to the previous committed generation but shall not become partially visible. Volatile measurements, trends, logs, and diagnostic events have no retention guarantee and may be lost completely. |
| NFR-013 | PoC iteration 1 sets no numeric whole-device or per-core CPU-utilization target. Compliance is established through bounded work, the publication and presentation deadlines, stack/heap evidence, and the 72-hour run; debug station-cycle wall time shall not be relabeled as global CPU utilization. |
| NFR-014 | The hardware acceptance matrix shall be the exact controller, bus/power arrangement, enabled build profile, display/input profile when selected, and positively identified physical devices actually assembled for the acceptance run. Supporting another compiled driver or seller revision shall not require testing the combinatorial cross-product of all alternatives. |
| NFR-015 | Loss, unavailability, or persistent failure of Wi-Fi, IP configuration, DNS, SNTP, Web clients, MQTT, or the weather provider shall not stop local acquisition, evaluation, current-model publication, display, local diagnostics, or locally confirmed recovery. |
| NFR-016 | The connected release profile shall retain the `NFR-008` image reserve and `NFR-009` heap/stack reserves after all enabled network, Web, MQTT, weather, authentication, and protected-storage dependencies are linked and exercised at their accepted bounded concurrency. |
| NFR-017 | Memory placement shall follow ownership and access requirements rather than size alone. Internal RAM shall own correctness-critical current/control state, hot small buffers, RTOS/ISR/DMA objects, secret scratch, and the bounded 32-record significant-event ring. Profile-declared PSRAM shall own statically bounded bulk volatile data such as trend buckets, future weather forecast/hourly cache, and selected-display framebuffers, canvases, decoded-image, or glyph caches; transfer descriptors and bounded DMA/bounce buffers remain internal. Immutable generated Web assets, time-zone catalogues, fonts, icons, and similar resources shall remain const in flash unless a measured runtime cache is explicitly accepted. Persistent configuration, inventory, and component-owned durable records shall remain in their owned NVS domains. Cold Web/API snapshot copies remain internal by default and may move only after measured pressure justifies a bounded explicit split. |

## 15. Verification and acceptance

| ID | Requirement |
|---|---|
| TEST-001 | Every mandatory requirement shall have at least one identified verification method: inspection, analysis, automated test, hardware test, or demonstration. |
| TEST-002 | Pure data-model, aggregation, evaluator, configuration-validation, and serialization logic shall have automated unit tests. |
| TEST-003 | Each supported sensor driver shall have tests for matching, initialization, normal measurement, invalid response, timeout, disappearance, recovery, and capability mapping. The BME280/BMP280 suite shall additionally fix the selected forced-conversion deadline, preserve enabled-channel midpoint raw codes through compensation, and reject actual compensated-domain violations. The SCD30 suite shall distinguish its admissible output domain from its guaranteed CO2 accuracy interval. |
| TEST-004 | Hardware-in-the-loop acceptance shall use and record the exact `NFR-014` assembly present when acceptance is performed, including complete device identity/firmware evidence where available. Display/input hardware shall be added to that matrix only after selection. The result applies to that recorded assembly and is not evidence for every compiled alternative. |
| TEST-005 | Network host/fake and target tests shall cover first-start captive access, explicit local re-entry, no automatic AP on ordinary station loss, bounded wildcard IPv4 DNS response and shutdown, unknown-HTTP redirect with a non-empty response, direct-address fallback, absence of HTTPS interception and non-conforming option 114 advertisement, DHCP and static IPv4 validation/rollback, synchronous rejection before radio work, explicit failure completion, the 30-second inconclusive-trial timeout, failed candidate retention of the previous profile and any already-active captive path, a LAN-origin candidate trial without AP activation, successful 120-second AP-to-STA handover, two-client/six-connection/serialized-mutation limits, single-radio AP+STA channel transition without PoP replacement, explicit/default SNTP selection without silent cross-tier fallback or DHCP option 42 participation, the exact ordinary reconnect schedule, operation with no external network, and uninterrupted local monitoring throughout network failure. |
| TEST-006 | Web tests shall cover public secret-redacted reads; initial owner-password creation and password-required replacement; absence of an ordinary remote password-removal action/route; fail-closed malformed verifier handling; intentional unauthenticated mutation plus persistent warning before configuration and after locally confirmed password-only recovery; exact UTF-8 byte bounds/no-normalization behavior; accepted PBKDF2 record parameters, fixed-buffer zeroization, constant-time result comparison, and cryptographic salt generation; one-verification concurrency and the exact volatile global lockout/reset sequence without KDF work or flash writes during lockout; indistinguishable missing/wrong-password failures; one-password atomic multi-setting transactions with stale-revision rejection; separate credential and IP/time network requests where the latter preserves but never receives/returns the stored Wi-Fi passphrase; separately confirmed disruptive/local operations; ordinary/expert disclosure over one registry; LAN/captive handler equivalence; current-model entity validation/polling behavior; JSON/header/origin anti-forgery rejection; bounded oversized/malformed/concurrent requests; and absence of plaintext secrets from browser storage, URLs, responses, assets, logs, diagnostics, and exports. Target acceptance shall confirm the fixed work factor remains below one second and outside the station task under the maintained CPU/toolchain profile. |
| TEST-007 | Connected-profile tests shall cover MQTT and weather outage/recovery; weather lifecycle, configured/effective cadence, retry/quota and freshness/expiry boundaries, volatile loss, prerequisite isolation, no evaluator influence, UTC/local presentation, Geocoding/manual fallback and attribution; all maintained adapters' condition/unit mappings, missing versus zero values, sparse/coarse periods, distinct precipitation probabilities, midnight range crossing and partial/malformed responses; atomic provider/location/key switching, cancellation and old-result rejection, secret isolation, shared-worker bounds and uninterrupted local work during transport/parsing failure. Release evidence shall include provider-use review, protected credential persistence, provisioning confidentiality/device authentication, debug/readout policy, dependency review and resource attribution at accepted concurrency. Fixture success does not substitute for separately recorded live-provider/target evidence. |
| TEST-008 | Release sign-off shall require the checked-in full validation gate, forced clean paired target-profile builds and a current resource report, requirement traceability with every mandatory item verified or explicitly waived, hardware evidence for the recorded acceptance assembly, the 72-hour run, connected security evidence for enabled network surfaces, and owner approval. During ordinary iteration, the full gate may reuse previously validated alternate-profile exclusion evidence only while a machine-checked profile-sensitive configuration/composition/toolchain fingerprint remains unchanged; it shall still compile the current default target incrementally and shall not label cached attribution as a fresh exact delta. A future CI service shall invoke the same repository-owned gates rather than create a weaker parallel workflow. |
| TEST-009 | Every driver shall be testable without physical hardware through a mock or simulated I2C service. |
| TEST-010 | Evaluators shall be deterministic for the same ordered inputs, configuration, time basis, and retained evaluator state. |
| TEST-011 | Capability, metric, quality, aggregation, evaluator, and policy components shall have host tests that do not require physical hardware or production ESP-IDF peripheral services. |
| TEST-012 | Every supported sensor driver shall pass the reusable `ISensorDriver`/`ISensorDriverProvider` contract-conformance suite using injected fake services, including the applicable input-descriptor, accepted/rejected input, optional-input absence, pacing, diagnostics, and non-persistence cases, in addition to its protocol-specific tests and required hardware evidence. |
| TEST-013 | Aggregator host tests shall cover fixed per-capability preference rank, `valid` and `degraded` eligibility, exclusion of stale/invalid/unavailable/failed sources, immediate fallback and recovery selection, provenance, source-change events, and rejection of duplicate ranks among coexisting sources. |
| TEST-014 | Discovery/storage tests shall cover first accepted inventory persistence, unchanged startup, missing/new/replaced reconciliation, preservation across power loss, fallback without fault suppression, and explicit inventory replacement. |
| TEST-015 | Catalogue/profile tests shall verify every enabled source-to-capability mapping, logical type and canonical unit, the exact maintained-profile order in section 7.4, explicit equivalent tiers, rejection of malformed/duplicate/split declarations, missing-source lookup, and preserved relative order when other drivers are disabled. |
| TEST-016 | Evaluator-profile host tests shall cover every exact factory `indoor_attention_v1` boundary/order/window/dwell/recovery/action mapping, including the fixed formaldehyde window and quality behavior; input-quality and partial-domain propagation; evaluator-state reset after reboot; valid expert overrides of every configurable group; coherent rejection of malformed/crossing/over-capacity generations; transactional persistence/rollback; diagnostics; and exact restoration of factory defaults. |
| TEST-017 | Driver-input orchestration host tests shall cover fixed graph construction, capability-based connections, cycle/self-dependency rejection, deterministic topological ordering, source fallback/failback without graph rebuild, stale/invalid/out-of-domain rejection, update coalescing/pacing, and non-blocking optional-input failure. |
| TEST-018 | Every implemented compensation path shall have protocol-specific fake-bus tests for the manufacturer command/value semantics and selected hardware evidence that distinguishes successful measurement from successful input application. |
| TEST-019 | Host tests shall cover monotonic duration addition and elapsed-time behavior at zero, ordinary values, and the representation boundary, including saturation instead of deadline wrap. Diagnostic-profile validation shall reject malformed tag sets, while target observation may verify cycle correlation and module selection without treating log prose or field order as a golden protocol. |
| TEST-020 | The `NFR-011` 72-hour run shall record reset reason, uptime, resource low-water/high-water evidence, component recovery counts, permanent failures, and final accepted-inventory reconciliation. It shall not persist periodic measurements or the diagnostic event stream merely to produce this evidence; an external development monitor may capture volatile UART output. |
| TEST-021 | Deterministic host/fake tests shall cover protocol parsing, state machines, NACK/timeout/checksum/malformed/out-of-domain responses, source selection, evaluator behavior, storage corruption, transaction interruption, inventory reconciliation, and bounded recovery. Real hardware shall cover positive identity, normal acquisition with the complete populated assembly, cold/repeated startup, cross-sensor input application, temporary loss and recovery of the same identity where safely reproducible, and display/input behavior after selection. Final electrical bus-stuck recovery remains gated by `Q-HW-005` and `Q-HW-008`. |
| TEST-022 | Storage fault-injection tests shall interrupt first inventory enrollment, inventory replacement, and configuration commit at every externally observable transaction stage and shall prove either the previous complete generation or the new complete generation is selected after reboot, never a partial combination. No persistence test shall require measurement, trend, log, or event retention. |
| TEST-023 | After the final display and enclosure arrangement exists, acceptance shall record a non-metrological A/B thermal/airflow observation with the display off and at the maintained maximum-brightness mode. It is diagnostic evidence for placement and thermal-coupling review, not a calibration, chamber test, or numeric accuracy claim. |
| TEST-024 | The project owner is the PoC release approver. Sign-off evidence and any explicit requirement waiver shall be stored with the release record; a passing automated gate alone shall not imply acceptance of unverified hardware behavior. |
| TEST-025 | Cold-start hardware acceptance shall measure the first valid canonical values only at the `StationModel` publication boundary and shall verify the applicable `LIFE-008` bounds for the exact accepted assembly. Presentation or test code shall not independently reconstruct earlier validity from driver logs. |
| TEST-026 | After display/input hardware is selected, local-presentation acceptance shall exercise the `PROD-012` journeys with full-scale rendering on the selected physical panel in its maintained orientation. It shall cover main-screen viewing at approximately 1.5 m, arm's-length detail/navigation and touch operation, ordinary and night modes, and representative valid, degraded, stale, unavailable, environmental-attention, and device-fault states. Verify access to required content when a device list or metric group spans multiple screens, and check any element animation for smoothness on the panel. Pixel mockups may guide design but shall not be the sole acceptance evidence. |
| TEST-027 | RTC hardware acceptance shall record the actual IC marking, backup-cell chemistry, any charging path, effective pull-ups, and 3.3 V idle logic levels; verify DS3231 address `0x68`, coherent calendar read/write/readback, `OSF` invalidation and clearing, and retained elapsed time across removal of main power; and demonstrate that missing or invalid RTC hardware does not stop environmental acquisition. When a 400 kHz touch endpoint is selected on the same local-system bus, the complete populated bus shall additionally pass bounded traffic at its fastest enabled endpoint rate. The 72-hour run shall record observed RTC continuity and drift against an identified reference without creating a certified product-accuracy claim. |
| TEST-028 | Volatile-history host tests shall cover exact five-minute/24-hour rollover, all ten configured capabilities, duplicate canonical-observation suppression, valid/degraded aggregation, min/mean/max/count results, gaps, source/provenance change, monotonic wrap-safe ordering, wall-time correction without rebucketing, oldest-bucket overwrite, reset loss, fixed-storage size, independence from acquisition/aggregation/evaluation correctness, bounded snapshot/range reads, and a streaming private-API response without a complete encoded-body allocation. |
| TEST-029 | Final-carrier acceptance shall measure ordinary and startup current with the selected display, maintained maximum backlight, touch, and a valid microSD card, then use a controlled current-load or downstream-short fixture to verify the `HW-029` limit and isolation. The fault may remove the complete display module but shall not reset or disrupt independent station acquisition/network work; removing the fixture shall permit controlled recovery. A damaged card shall not be reused as the test fixture. Acceptance shall also verify inactive chip selects and absence of GPIO back-power while the switched rail is off. |

Revision note (2026-08-20): `MEAS-005`, `CFG-006`, `STORE-001`, `STORE-003`, `STORE-004`,
`LIFE-004`, `LIFE-005`, `DIAG-006`, `DIAG-010`, `NFR-005` through `NFR-007`, `TEST-004`, and
`TEST-008` were refined; `ARCH-020`, `UI-018`, `UI-019`, `STORE-010`, `NFR-008` through `NFR-014`,
`LIFE-008`, and `TEST-020` through `TEST-025` were added for the accepted PoC reliability and acceptance profile
(`DEC-090`).

Revision note (2026-08-21): `ARCH-021` and `UI-020` were added to define build-selected current-state
subscribers and fix the on-board RGB LED as one local `StationModel` output without selecting its physical
GPIO or exact visual projection (`DEC-091`).

Revision note (2026-08-21): `ARCH-018` was refined and `UI-021` through `UI-026` were added for the
accepted inventory-derived screen set, navigation, state separation, brightness/night boundary, and
partial RGB projection. A dedicated local settings screen, exact readability/artwork, and the RGB
startup indication remain open (`DEC-092`).

Revision note (2026-08-21): `UI-020`, `UI-021`, `UI-024`, and `UI-025` were refined to select steady dim
blue before the first complete model, exclude a dedicated general-purpose PoC settings screen, place
minimal local controls/recovery on system/diagnostics or a quick panel, and keep the configuration
registry presentation-independent (`DEC-093`).

Revision note (2026-08-21): `UI-009` and `UI-026` were refined and `UI-027`/`UI-028` were added for the
accepted hardware-independent readability, warm-up, recovery, stale, fallback, missing-device, and
pending-inventory presentation contract (`DEC-094`).

Revision note (2026-08-21): `UI-029`, `STORE-011`, and `REC-006` were added and `NFR-008` was refined to
select the maintained N16R8 partition profile and a presentation-accessible, non-destructive
diagnostics-only startup path for unrecoverable inventory-storage state (`DEC-095`).

Revision note (2026-08-21): version 0.44 resolves the AI-S3 on-board RGB discrepancy on GPIO48, replaces
the no-current-model steady blue state with a slow bounded dim-blue breathing cue, and keeps ordinary
complete-model publication from becoming an activity animation (`DEC-096`).

Revision note (2026-08-21): version 0.45 refines `UI-019`/`UI-025` and adds `UI-030` after physical
observation showed that a sub-second low-amplitude startup animation was not human-perceptible. The RGB
cue now guarantees one 3.2-second perceptually shaped cycle and uses a 0.6-second eased base-state
transition without turning ordinary same-state publications into animation (`DEC-097`).

Revision note (2026-08-21): version 0.46 refines `UI-025` after the guaranteed cycle became visible but
its 100 ms, low-range channel changes remained visibly stepped and began above zero. The maintained
physical curve now starts and ends at zero and bounds adjacent changes to two channel levels at 40 ms
intervals; startup presents two complete breaths over approximately 6.4 seconds, and the base-state
cross-fade uses 20 ms steps while retaining its 0.6-second duration (`DEC-097`).

Revision note (2026-08-21): version 0.47 refines `UI-025` and adds `UI-031` after further physical
observation. Startup animation is serviced during discovery waits, uses a more gradual 20 ms curve, and
retains two 3.2-second breaths. Environmental bases cross-fade directly over approximately 1.2 seconds at
10 ms intervals; recovery/fault edges cross-fade directly over 150 ms instead of switching as rectangular
pulses. The master-brightness mechanism remains, but the undiffused bench profile returns to 100 percent
because 35-percent post-scaling made 8-bit quantization visibly worse (`DEC-097`).

Revision note (2026-08-21): version 0.48 refines `UI-025` after physical device-removal observation showed
that rapid repeated cyan recovery and double-magenta fault overlays looked like an urgent alarm. Overlay
edges now use 400 ms direct fades, recovery repeats in an approximately eight-second cycle, and persistent
fault repeats its double pulse in an approximately ten-second cycle while retaining immediate first
indication and the environmental base for most of either cycle (`DEC-097`).

Revision note (2026-08-21): version 0.49 refines `UI-025` after the calmer candidate still repeated more
often than useful and a cold start with an accepted missing SGP30 exposed overlapping startup/fault
patterns. Recovery now repeats approximately every 30 seconds, persistent fault every 60 seconds, and
startup plus the first environmental-base transition form one exclusive sequence before any queued
overlay begins from phase zero (`DEC-097`).

Revision note (2026-08-21): version 0.50 refines `ARCH-017`, `UI-025`, and `TEST-008`. Resource work now
starts with a bounded theoretical estimate and escalates to target variants only for material uncertainty,
physical behavior, budgets, or acceptance. RGB animation uses directly indexed physical 8-bit tables at
100 Hz without temporal dithering, and ordinary full validation may reuse alternate-profile evidence only
under an unchanged machine-checked profile contract (`DEC-097`, `DEC-098`).

Revision note (2026-08-21): version 0.51 refines `UI-009` and adds `PROD-011`, `PROD-012`, `UI-032`,
`UI-033`, and `TEST-026` to distinguish the ordinary room viewer from the technical maintainer, define five
primary standalone journeys and progressive disclosure, preserve semantic meaning across human-facing outputs, and require
full-scale acceptance on the selected physical display rather than pixel-mockup evidence alone (`DEC-099`).

Revision note (2026-08-21): version 0.52 adds `HW-016` and `HW-017` to assign the ESP32-S3's two
equivalent general-purpose I2C controllers to separate sensor and local-system roles while preserving
per-endpoint clock selection and deferring unselected local-system wiring (`DEC-101`).

Revision note (2026-08-21): version 0.53 refines `HW-017`, `HW-040`, `HW-041`, `UI-024`, and `STORE-009`
and adds `HW-042`, `HW-043`, and `TEST-027` for the accepted DS3231/system-bus profile, operational
wall-clock validity, UTC synchronization, and pre-integration module acceptance contract (`DEC-102`).

Revision note (2026-08-21): version 0.54 adds `ARCH-022` to require a pinned official-manufacturer
reference audit when one exists and to distinguish a true supported device-family component from a
shared protocol helper or an explicit multi-product component (`DEC-103`). `DRV-012` and the maintained
BME280/BMP280 profile now use the explicit combined-product name; current SCD4x registration remains
SCD41-only.

Revision note (2026-08-21): version 0.55 adds SCD40, SCD42, and SCD43 to the manufacturer-defined SCD4x
component through the same bounded standard-periodic state machine (`SCD4X-001` through `SCD4X-003`,
`DEC-104`). It refines `DRV-010`, `DRV-032`, `DRV-033`, `AGG-009`, and `AGG-011` so exact variant identity,
source profiles, common pressure input, mutually exclusive endpoint alternatives, and the reduced but
still coarse CO2-priority gaps are explicit. SCD30 remains a separate sensor family and driver.

Revision note (2026-08-21): version 0.56 refines `HW-017`/`HW-020` and adds `HW-027`/`UI-034` for the
temporary build-selected SSD1306-compatible 128 by 64 development output on local-system I2C1. The
adapter consumes only complete `StationModel` generations and owns every resolution-specific
transformation without selecting or constraining the final display/input profile (`DEC-105`).

Revision note (2026-08-21): version 0.57 refines `UI-022`/`UI-034` and adds `UI-035`/`UI-036` for the
owner-accepted temporary-OLED diagnostic layout: exact fixed columns, evaluator-ranked metrics,
independent attention/data-quality cues, action-versus-hardware message priority, and two bounded local
text effects (`DEC-106`). This does not select or constrain the final display layout.

Revision note (2026-08-21): version 0.58 refines only the temporary-OLED tokens in `UI-035` after physical
review: `>` identifies environmental attention, while `!` is reserved for accepted-device fault. Metric
quality retains its independent final-column `+`/`.`/`^`/`-` vocabulary (`DEC-106`).

Revision note (2026-08-22): version 0.59 refines `DRV-003`, `DRV-024`, `DRV-036`, `SPS30-003` through
`SPS30-005`, `DATA-002`, `DATA-006`, `DATA-018`, and `DIAG-016` to separate a technically admissible
sensor output domain from a nested manufacturer-guaranteed accuracy/performance interval. SPS30 reports
at or above its selected mass/number boundaries remain usable degraded evidence and never become recovery
failures merely because the datasheet no longer guarantees stated precision (`DEC-107`).

Revision note (2026-08-22): version 0.60 corrects `UI-035`/`UI-036` from 21 to 25 fixed ASCII columns.
The pinned `5x7` font advances five pixels, not the previously assumed six, so the 128-pixel panel has a
25-character viewport with three unused edge pixels. The recovered width expands and right-aligns the
metric numeric field while preserving its label position (`DEC-108`).

Revision note (2026-08-23): version 0.61 promotes the connected standalone profile into the active
product boundary. It adds shared configuration, Wi-Fi/IP/SNTP, one full local Web UI available through
both LAN and captive access, MQTT telemetry, an external-weather provider boundary, and connected
security/diagnostic requirements while preserving complete offline sensor and local-presentation
operation (`DEC-109` through `DEC-111`). Captive access is explicitly not a reduced network-only setup
wizard. The immutable evaluator factory profile may be superseded by one validated persisted expert
generation without making hardware/source preference or safety bounds runtime settings (`DEC-110`).

Revision note (2026-08-23): version 0.62 renames the station-owned human-facing aggregate to Room
condition and the evaluator section to the indoor-environment attention model. Stable `AQI-*` requirement
IDs and technical `aqi` prefixes remain identifiers only and do not assert implementation of a formal AQI.
`REF-001` through `REF-005` separate future external reference projections from the canonical station
model and define GO IAQS plus pollutant-specific WHO AQG comparisons as auxiliary candidates that cannot
be labelled or partially approximated before exact versioned contracts are accepted (`DEC-112`,
`Q-REF-001`).

Revision note (2026-08-23): version 0.63 adopts **Enenra** with the brief **Indoor environment monitoring
station**. Current C++ namespaces/public includes, Kconfig/CMake/profile symbols, mandatory core/test
targets, firmware image name, and project-owned NVS partition label use the `enenra` identity. Stable
`AQI-*` requirement IDs and archived evidence remain unchanged and do not assert a formal AQI
(`DEC-113`).

Revision note (2026-08-23): version 0.64 accepts the first concrete runtime-setting descriptor,
`indicator.brightness_level`, and replaces post-projection RGB percentage scaling with four semantic,
profile-calibrated levels that quantize physical animation output once (`DEC-114`).

Revision note (2026-08-23): version 0.65 accepts the owner-controlled connected security boundary and
captured bootstrap identity. The release protects persisted secrets only against passive external-flash
readout through HMAC-based NVS encryption, leaves arbitrary owner reflashing/debug access intact, serves
the local Web UI over consciously limited HTTP, and uses `Enenra-XXXXXX` plus a volatile random
eight-digit WPA2 passphrase for captive proof of possession (`DEC-115`).

Revision note (2026-08-23): version 0.66 selects the reproducibly built local Preact/TypeScript/Vite
client, plain shared CSS tokens, optional pinned uPlot charts, and one documented private unversioned HTTP
API with bounded `fetch` polling. Owner authorization is per atomic state-changing transaction without a
login/session, while an unset owner password intentionally leaves mutations open behind a persistent
warning and anti-forgery checks. A fixed-capacity RAM-only service now retains 288 five-minute buckets of
seven canonical metrics for 24-hour trends without changing core/evaluator ownership or writing
environmental data to NVS (`DEC-116`, `DEC-117`).

Revision note (2026-08-23): version 0.67 fixes the owner-password verifier, target-measured work factor,
bounded volatile global throttling, exact password lifecycle, and local password-only recovery. Captive
WPA2 proof of possession remains a separate volatile association credential, and hostile-LAN HTTP limits
remain unchanged (`DEC-118`).

Revision note (2026-08-23): version 0.68 closes captive-AP lifetime and coexistence with one deliberately
small state model: AP starts only for missing configuration or explicit local recovery, never expires
while it is the required access path, remains available through a failed station trial, and turns off
after confirmed stop or a short successful handover (`DEC-119`).

Revision note (2026-08-23): version 0.69 fixes the bounded DHCP/static IPv4 profile, stable local hostname,
SNTP tier selection, ordinary reconnect schedule, and candidate-validation timing. Invalid settings fail
before radio work; the 120-second interval is only a successful handover grace period (`DEC-120`).

Revision note (2026-08-23): version 0.70 fixes one stored WPA2/WPA3-Personal station profile, bounded UTF-8
credential semantics, hidden-SSID configuration, unsupported security modes, and secret-redacted reads
(`DEC-121`).

Revision note (2026-08-24): version 0.71 adds `UI-037`, requiring the local system/diagnostics screen to
show the bounded secret-free network state and applicable non-secret identity/address/failure context while
keeping captive credentials confined to the dedicated bootstrap/recovery presentation (`DEC-122`).

Revision note (2026-08-24): version 0.72 removes DHCP option 42 from station time-source policy. Explicit
SNTP configuration remains authoritative when present; otherwise the ordinary firmware default is
`pool.ntp.org`. DHCP continues to own address and DNS acquisition only (`DEC-125`).

Revision note (2026-08-25): version 0.73 adds `DIAG-018`. The ordinary firmware now retains only WARN and
ERROR records; a separate build-time diagnostic profile raises the selected project-owned tags through
DEBUG without enabling unrelated ESP-IDF output. Periodic successful pipeline snapshots move to DEBUG
(`DEC-134`).

Revision note (2026-08-26): version 0.74 separates Wi-Fi credential replacement from station IP/time
profile mutation. Profile changes preserve the write-only station passphrase inside the device and never
require the browser to resubmit it. Ordinary Web access supports owner-password creation/replacement but
no remote removal; clearing the verifier remains locally confirmed recovery or project-data reset
(`DEC-135`).

Revision note (2026-08-26): version 0.75 clarifies that the shared station-candidate transaction works
from captive or ordinary LAN access. A LAN-origin trial does not activate an AP or captive handover;
failure restores the accepted station profile and only preserves captive access when it was already active
(`DEC-136`).

Revision note (2026-08-27): version 0.76 adds `TIME-001` through `TIME-003` and refines `WTHR-001`
through `WTHR-004` while adding `WTHR-005` through `WTHR-012`. It fixes UTC/system-time-zone ownership,
the default-disabled presentation-only Open-Meteo profile, browser-only location lookup, requested data,
cadence/retry/freshness, dependency/failure semantics, attribution, and the non-commercial hosted-service
boundary. Exact IANA-to-platform conversion and setting storage remain open under `Q-CFG-002`
(`DEC-137` through `DEC-139`).

Revision note (2026-08-27): version 0.77 resolves the time-zone representation part of `Q-CFG-002` as
one live `system.time_zone` IANA identifier backed by a build-pinned generated catalogue. UTC authority,
provider suggestions, and firmware-only civil-rule updates remain distinct (`DEC-140`).

Revision note (2026-08-27): version 0.78 fixes the remaining `weather.location_label` contract at 96
UTF-8 bytes with an empty disabled default and explicit text/enabling validation, making the bounded weather
implementation task admissible (`DEC-141`).

Revision note (2026-08-27): version 0.79 replaces the trend service's unconditional internal-RAM placement
with the accepted access/ownership policy. Correctness-critical current/control state stays internal; the
maintained target statically places bounded bulk volatile trend storage in PSRAM, with weather/display bulk
stores following the same profile-declared rule and no silent fallback. The small bounded significant-event
ring remains internal RAM (`DEC-142`).

Revision note (2026-08-27): version 0.81 narrows `WTHR-007` from a 24-hour-plus-daily weather projection
to model-current conditions plus six native-hourly records, adds current wind direction/gusts and
visibility, and excludes interpolated 15-minute and provider daily data. Sunrise/sunset remains a separate
future local astronomical derivation rather than weather-provider state (`DEC-144`).

Revision note (2026-08-27): version 0.82 adds provider-current dew point to the compact weather snapshot
and presentation projection without turning weather into a canonical station metric or evaluator input
(`DEC-145`).

Revision note (2026-08-28): version 0.83 fixes the always-powered MQTT publication model as one retained
QoS-0 complete-state snapshot plus a separate retained QoS-1 online/offline availability and Last Will.
It forbids per-metric topics, offline history, commands, and current Home Assistant Discovery while leaving
exact cadence/schema/device identity and broker transport/trust configuration under `Q-MQTT-001`
(`DEC-146`).

Revision note (2026-08-28): version 0.84 moves WGS84 coordinates and their editable display label from
weather-owned settings to one shared system location under `LOC-001`. Weather retains only enabled/cadence
settings and consumes the shared location; IANA time-zone policy remains independently explicit, and any
future sunrise/sunset derivation remains local and provider-independent. The active-development change
advances the configuration schema without retaining the obsolete location-owner layout (`DEC-147`).

Revision note (2026-08-28): version 0.85 makes the active-development persistence policy explicit:
unsupported record versions remain detectable and diagnostic, but development-data migrations, fallback
readers, legacy aliases, and compatibility branches are not retained before a public compatibility baseline.
It also removes migration-only write and unit-test obligations from the current iteration (`DEC-148`).

Revision note (2026-08-28): version 0.86 resolves `Q-MQTT-001` with full-MAC identity, an exact v1
complete-state JSON projection, bounded settings and cadence/material-transition behavior, clean MQTT 3.1.1
session policy, and plaintext-only local-LAN transport for the current iteration (`DEC-149`).

Revision note (2026-08-28): version 0.87 introduced the proposed source-conditioning boundary, narrowed persistent
sensor state, and fixed the physical factory-reset contract (`DEC-150` through `DEC-152`).

Revision note (2026-08-28): version 0.88 supersedes the speculative common source conditioner: every newly completed
validated physical observation is processed once and enters aggregation unchanged, while device-internal filters,
evaluator windows, trend reduction, and fixed browser-owned presentation cadence remain separate. Web current status
uses sequential one-second visible-page polling with entity validation and no user setting (`DEC-153`).

Revision note (2026-08-29): version 0.89 assigns project-data factory reset to the pinned ESP-IDF bootloader using
an internally pulled-up active-low GPIO8 input, a continuous three-second hold, and an `enenra_data`-only erase before
the selected application continues into first enrollment (`DEC-154`).

Revision note (2026-08-29): version 0.90 promotes SPS30 manual fan cleaning as the first explicit user maintenance
operation with concrete-instance routing, owner-authorized Web confirmation, ten-second acquisition exclusion,
fresh-frame completion, bounded failure/recovery, and no persistence or automatic-interval change (`DEC-155`).

Revision note (2026-08-29): version 0.91 resolves the evaluator-profile transaction as one fixed-size expert
setting with immutable factory values, coherent whole-object validation, bounded PM windows and dwell, compatible
typed actions, live transient-state reset, exact restore, and diagnostic generation/default identity (`DEC-156`).

Revision note (2026-08-29): version 0.92 resolves manual wall-clock synchronization as an authorized,
non-persistent browser-time operation with a bounded UTC range, station-owned execution/result, normal later SNTP
supersession, and a future RTC-write warning that does not discard usable current-boot MCU time (`DEC-157`).

Revision note (2026-08-29): version 0.93 applies the already accepted mandatory connected-product composition from
`DEC-130` consistently to active product, architecture, RGB, history, network, Web, and verification requirements.
Only sensor-driver families and the temporary OLED retain functional build-selection; MQTT and Weather retain their
runtime enable/disable settings without becoming build variants.

Revision note (2026-08-29): version 0.94 makes SCD4x, SCD30, and SGP30 runtime compensation idempotent in each
device's encoded command domain, distinguishes a real physical application from an unchanged no-op, retains
reapplication after reinitialization, selects the official in-band changed-only SCD30 update, and gives SGP30 enough
source freshness to cover two tolerated misses plus the next bounded read without hiding recovery. It also retains
bounded boot-lifetime acquisition-error evidence after a later success and separates the concrete vendor-neutral
absolute-humidity evaluator from physical-driver and core orchestration ownership (`DEC-159` through `DEC-161`).

Revision note (2026-08-30): version 0.95 adds compiler-provided build date/time to firmware diagnostics without
granting it wall-clock authority, and requires Web diagnostics to distinguish a never-applied driver input from a
previously applied value skipped as unchanged (`DEC-162`).

Revision note (2026-08-30): version 0.96 retains Preact/Vite/uPlot while selecting build-time Tailwind CSS and a
strictly whitelisted DaisyUI component layer after one shared project-owned token source exists. It bounds project
presentation primitives, keeps domain semantics outside the CSS libraries, rejects dynamic Tailwind-class
construction and a Svelte/custom-widget rewrite, and requires exact asset/browser/dependency evidence (`DEC-164`).

Revision note (2026-08-31): version 0.97 moves per-capability source preference out of concrete driver descriptors into
one ordered product-composition catalogue. Preference is authored by list order and explicit equivalent tiers, then
resolved once to compact private runtime ordinals; no public, persisted, or driver-owned numeric priorities remain
(`DEC-166`).

Revision note (2026-09-01): version 0.98 excludes forced/field calibration and any calibration wizard from the
maintained product rather than leaving them as an implied future service feature. Read-only ASC diagnostics and an
explicitly selected fixed per-family ASC policy remain separate configuration work without a metrological claim
(`DEC-168`, subsequently superseded only for the explicit CO2 operations in `DEC-178`).

Revision note (2026-09-01): version 0.99 adds a non-clearing 60-second SPS30 Device Status read in Measurement-Mode,
keeps diagnostic transport failure outside acquisition/lifecycle policy, suppresses identical contiguous device-fault
events, and exposes the common supported/unsupported status snapshot with each station device (`DEC-169`).

Revision note (2026-09-02): version 0.100 promotes the connected SHT4x-family module through a family-level provider,
fixes its non-blocking high-precision acquisition, conversion/quality, recovery, heater exclusion, opaque-variant
identity boundary, and canonical temperature/humidity preference (`DEC-170`).

Revision note (2026-09-02): version 0.101 accepts the SGP40/SGP41 family, official Gas Index Algorithm,
paired canonical T/RH compensation, blackout and independent accuracy-limited learning intervals, and
VOC-index/tVOC coexistence with independent NOx assessment (`SGP4X-001` through `SGP4X-008`, `DEC-171`).
This acceptance does not claim runtime or target completion. `Q-SGP4X-001` is resolved by the nominal
nine-second conditioning deadline and explicit late/failing-transition handling in `SGP4X-003`.

Revision note (2026-09-03): version 0.102 adds diagnostic-only VEML7700 acquisition on the local-system
bus (`LIGHT-001` through `LIGHT-005`, `DEC-174`). Positive identity, bounded sampling/retry, and shared
light diagnostics remain separate from environmental inventory, metrics, and automatic-brightness policy.
`ARCH-007` explicitly names environmental sensors to avoid imposing their provider contract on system peripherals.

Revision note (2026-09-03): version 0.103 accepts `ARCH-028` and `DEC-175` task placement with a
lower-priority future GUI on CPU1. Task diagnostics report actual observed core/priority and configured
runtime affinity without claiming per-core CPU utilization or final display timing acceptance.

Revision note (2026-09-03): version 0.104 / `DEC-176` replaces recommendation-only suppression with
expert factor participation while preserving canonical data and hardware health. It also anchors exactly
six cached hourly weather records strictly after refresh start rather than including the current hour.

Revision note (2026-09-03): version 0.105 / `DEC-177` removes custom-profile disclosure from Web Status
and omits its no-action recommendation panel, without changing assessment or diagnostic metadata.

Revision note (2026-09-04): version 0.107 / `DEC-179` isolates Weather DNS/socket/TLS/HTTP/parse work in one
static CPU0 worker after pinned ESP-IDF source review proved the caller-driven asynchronous client can still wait
inside the station task. Station-facing provider operations are fixed-mailbox calls and worker resource evidence
is part of platform diagnostics. Version 0.106 implemented the already accepted `DEC-178` CO2 maintenance surface.

Revision note (2026-09-05): version 0.108 / `DEC-181` updates `HW-002` to the exact ESP-IDF v6.0.3
security/bugfix release without changing product behavior, stored schemas, or the accepted threat boundary.

Revision note (2026-09-05): version 0.109 records the owner-approved audit correction batch under `DEC-182`:
bounded MQTT transport ownership/offline acknowledgement, whole Weather and HTTP request lifetimes, canonical
HTTP authority and bounded browser reads. No credential storage, calibration or migration behavior changes.

Revision note (2026-09-07): version 0.110 adds `HW-029`/`TEST-029` and `DEC-183`: a current-limited,
default-off power boundary shall prevent a failed removable card on the selected integrated display module from
browning out the station. Exact component/current sizing remains `Q-HW-015` pending valid-module measurements.

Revision note (2026-09-08): version 0.111 / `DEC-184` records the positively verified Waveshare 29318 as the
maintained local-display target and selects LVGL 9 plus the official target port and an SDL host workbench as the
implementation toolchain. Exact artwork/layout, display settings, and bounded buffer placement remain open.

Revision note (2026-09-09): version 0.112 changes the maintained target to portrait 320 by 480 and adds `UI-038` /
`DEC-185`: the primary summary uses four semantic groups, explicit equivalent-metric fallback, existing volatile
history, and omission of persistent branding and redundant normal-state labels. Exact artwork and later pages remain
open.

Revision note (2026-09-10): version 0.113 / `DEC-186`--`DEC-187` replaces the incrementally stale compiler label with
a dependency-aware UTC image timestamp, default-disables the temporary SSD1306 adapter, and makes ordinary/full
development incremental while retaining fingerprinted inverse/protected and explicit clean validation.

Revision note (2026-09-16): version 0.114 / `DEC-188` adds `BOSCH-007` to capture the first intermittent raw-unavailable
Bosch observation without a connected computer, persistent logging, or a change to sensor recovery.

Revision note (2026-09-16): version 0.115 / `DEC-189` promotes SFA40 as a separately identified formaldehyde
measurement with native readiness and accuracy caveats. Room-condition thresholds and advice for HCHO remain
unaccepted; adding this capability does not change existing VOC semantics.

Revision note (2026-09-17): version 0.116 expands `BOSCH-007` / `DEC-188` with bounded first/latest and recent
raw-unavailable comparison evidence; measurement and recovery policy remain unchanged.

Revision note (2026-09-18): version 0.117 / `DEC-190` clarifies `HIST-008`: the Web chart selector excludes
wholly empty fixed-schema capabilities but retains real historical series after a source becomes unavailable.
The fixed history response and explicit gap semantics remain unchanged.

Revision note (2026-09-18): version 0.118 extends `BOSCH-007` / `DEC-188` with bounded accepted raw frames
before and after the first/latest fault. This closes the threshold-crossing evidence gap without changing
measurement validity or adding continuous logging.

Revision note (2026-09-24): version 0.119 / `DEC-191` resolves that evidence: the Bosch midpoint raw codes are
valid enabled-channel conversion inputs, so the false unavailable classification and its temporary trace are
removed. It also distinguishes the SCD30 admissible/accuracy ranges, bounds the Status history suffix, and
corrects the pinned ESP-TLS weather connection step without changing storage or task ownership.

Revision note (2026-09-24): version 0.120 / `DEC-192` restores the full 24-hour Web trend while replacing
the all-metric transfer with a compact catalogue and one lazily selected metric series. The fixed PSRAM ring,
five-minute buckets, quality/gap semantics, and optional bounded suffix remain unchanged.

Revision note (2026-09-25): version 0.121 / `DEC-193` makes assessment disposition an explicit integration
gate for every new human-relevant canonical environmental capability. It promotes the missing HCHO assessment
profile to an active P1 question/task without inventing thresholds or changing the current observation-only
SFA40 behavior.

Revision note (2026-09-25): version 0.122 / `DEC-194` adds formaldehyde as an independent Room-condition
domain using a fixed 30-minute bounded mean, 40/80/100 ppb product bands, 10 ppb recovery margin, explicit
factor/action/tie order, expert threshold/participation controls, and complete quality/non-reliance semantics.

Revision note (2026-10-23): version 0.123 / `DEC-195` promotes owner-selectable Open-Meteo, WeatherAPI.com
and Yandex Weather adapters. It revises `WTHR-001`, `005`, `007` through `012` and `TEST-007`, adds
`WTHR-014` through `019`, and replaces assumed field completeness and raw provider codes with explicit
availability, normalized conditions/units, period semantics, capability/access profiles and bounded switching.
The operational snapshot serves personal local presentation, not a caching proxy or redistribution service;
provider-use interpretation remains a public-distribution review, not a Yandex implementation blocker.

Revision note (2026-11-10): version 0.124 / `DEC-195` fixes the Yandex Smart Home refresh interval at
one hour and makes it read-only in Web expert settings. The configured refresh preference remains
available to Open-Meteo and WeatherAPI.com under `WTHR-008`.

Revision note (2026-11-10): version 0.125 / `DEC-195` extends the `WTHR-015` condition vocabulary
to distinguish haze, dust, sandstorms, smoke and smog from fog.

Revision note (2026-11-10): version 0.126 / `DEC-195` gives development Web one linked source
label per provider and records additional provider notices and branding as end-user release checks.

Revision note (2026-11-10): version 0.127 adds `DIAG-021` for the six individual Room-condition
domain results, including the `AQI-021` formaldehyde window status.

Revision note (2026-11-11): version 0.128 adds `UI-039` / `DEC-196` for selected MDI/Weather
SVG sources, custom variants and reproducible shared Web/LVGL icon resources.

Revision note (2026-11-11): version 0.129 adds `WEB-012` / `DEC-197` for display-aligned Web
groups, existing per-reading evaluator results and bounded recent pollutant sparklines.

Revision note (2026-11-11): version 0.130 clarifies first-data loading of an initially empty compact
trend under `WEB-012`, preserving the ordinary five-minute refresh interval for populated series.

Revision note (2026-11-16): version 0.131 adds `UI-040` / `DEC-198`: one static presentation catalogue
owns broad metric groups and primary-summary eligibility shared by Web and the physical display.
Acquisition, assessment, diagnostics, history and MQTT remain independent.

## 16. Release baseline and traceability

Revision note (2026-11-16): version 0.132 / `DEC-199` makes Web and primary-display rendering consume
the shared selected collection and catalogue groups, replacing fixed summary slots and four-card
membership. Display capacity derives from metadata; native scrolling retains overflowing readings.

Revision note (2026-11-18): version 0.136 / `DEC-202` revises `UI-023`, `UI-040`, and `TEST-026`.
The primary physical display uses fixed screens with direct changes, with pages or details for overflow.
Optional animation under `UI-030` is limited to elements that render smoothly on the panel.

Revision note (2026-11-25): version 0.137 / `DEC-203` revises `MQTT-001` and `MQTT-005`.
Broker activity waits for valid shared UTC. The first publication carries the newest complete generation.

Revision note (2026-11-25): version 0.138 / `DEC-204` adds `BMP58X-001` through `BMP58X-005`
for the Bosch barometer, shared-address discovery and canonical pressure preference.

Revision note (2026-12-04): version 0.139 / `DEC-205` resolves list and detail paging for Devices
under `UI-023`.

Revision note (2026-12-04): version 0.140 / `DEC-206` specifies the selected per-reading Gases trends
under `UI-040`.

Revision note (2026-12-04): version 0.141 / `DEC-207` consolidates physical measurement details in
Devices → Readings under `UI-021`, `UI-032`, and `UI-040`.

Revision note (2026-12-04): version 0.142 / `DEC-208` revises `HIST-008` to defer the full 24-hour
Web history series until the owner opens the section.

Revision note (2026-12-04): version 0.143 / `DEC-209` specifies per-metric Web disclosure and fixed,
right-aligned trend windows on Web and the primary display.

Revision note (2026-12-04): version 0.144 / `DEC-210` simplifies compact trends, extends Web Microclimate
and replaces the Web history table with point inspection.

Revision note (2026-12-04): version 0.145 / `DEC-211` clarifies Web navigation, history refresh after
tab return, and value scaling for 24-hour charts.

Revision note (2026-12-04): version 0.146 / `DEC-212` adopts compact Web reading headers and
quality styling by history interval.

Revision note (2026-12-04): version 0.147 / `DEC-213` extends segmented trend quality and shared
artwork to the 24-hour Web accordion.

Revision note (2026-12-04): version 0.148 / `DEC-215` restores the shared Microclimate selection
on Web and uses the metric name and disclosure marker for each 24-hour row.

Revision note (2026-12-04): version 0.149 / `DEC-216` moves Web summary artwork to group headings.

Revision note (2026-12-08): version 0.150 / `DEC-217` makes the firmware manifest authoritative for the
maintained SDK release in `HW-002`.

This draft cannot be baselined until all P0 questions applicable to the current connected standalone
iteration are answered and the resulting decisions are incorporated here. Deferred candidates retained
in `ROADMAP.md` do not block this baseline.

Requirements shall not reuse an existing ID. Changed semantics require either an explicit revision record or a new ID. Deleted requirements remain reserved in document history.

Before release, a traceability matrix shall map each mandatory requirement to:

- product variant and release;
- implementation component;
- verification method and test identifier;
- result/evidence;
- unresolved waiver, if any.
