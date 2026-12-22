# Design decision log

Each entry explains the decision at the time. Check the [SRS](SRS.md) for current requirements. For the sustained run
and resource limits in `DEC-090`, see `DEC-218` and `DEC-234`.
For earlier RTC references, see [DEC-236](#time-after-boot-dec-236).

Sources:

- [AI-S3 carrier pinout and schematic](https://github.com/Xylopyrographer/BitsNThings/tree/main/AI-S3%20ESP32-S3%20Dev%20Board)
- [Open-Meteo official forecast API documentation](https://open-meteo.com/en/docs)
- [Open-Meteo official geocoding API documentation](https://open-meteo.com/en/docs/geocoding-api)
- [Open-Meteo model update documentation](https://open-meteo.com/en/docs/model-updates)
- [Open-Meteo terms](https://open-meteo.com/en/terms)
- [Open-Meteo license and attribution](https://open-meteo.com/en/license)
- [Open-Meteo upstream repository](https://github.com/open-meteo/open-meteo)
- [DWD ICON-EU model-domain documentation](https://www.dwd.de/DWD/forschung/nwv/fepub/icon_database_main.pdf)
- [ESP-IDF v6.0.2 system-time documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/system_time.html)
- [ESP-IDF v6.0.2 ESP-NETIF SNTP documentation](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/network/esp_netif_programming.html)
- [Sensirion SCD30 datasheet](https://sensirion.com/en/media/documents/4EAF6AF8/61652C3C/Sensirion_CO2_Sensors_SCD30_Datasheet.pdf)
- [Sensirion SCD4x datasheet](https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf)
- [Sensirion legacy SCD42 datasheet](https://sensirion.com/media/documents/BD775C74/623DE486/CD_DS_SCD42_Datasheet_D1.pdf)
- [Sensirion SPS30 datasheet](https://sensirion.com/media/documents/8600FF88/64A3B8D6/Sensirion_PM_Sensors_Datasheet_SPS30.pdf)
- [Sensirion SGP30 datasheet](https://sensirion.com/media/documents/984E0DD5/61644B8B/Sensirion_Gas_Sensors_Datasheet_SGP30.pdf)
- [Bosch BME280 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bme280-ds002.pdf)
- [Sensirion official embedded drivers](https://github.com/Sensirion/info)
- [Sensirion embedded I2C SCD4x](https://github.com/Sensirion/embedded-i2c-scd4x)
- [Sensirion embedded I2C SCD30](https://github.com/Sensirion/embedded-i2c-scd30)
- [Sensirion embedded I2C SPS30](https://github.com/Sensirion/embedded-i2c-sps30)
- [Sensirion embedded SGP](https://github.com/Sensirion/embedded-sgp)
- [Bosch Sensortec BME280 SensorAPI](https://github.com/boschsensortec/BME280_SensorAPI)
- [Bosch BMP280 datasheet](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp280-ds001.pdf)
- [UK HSE guidance on using CO2 monitors](https://www.hse.gov.uk/ventilation/using-co2-monitors.htm)
- [WHO global air quality guidelines (2021)](https://iris.who.int/handle/10665/345329)
- [WHO housing and health guidelines](https://iris.who.int/handle/10665/276001)
- [US EPA guidance on indoor relative humidity](https://www.epa.gov/mold/mold-course-chapter-2)
- [GO IAQS Limits](https://goaqs.org/global-open-indoor-air-quality-standards/)
- [GO IAQS Score](https://goaqs.org/global-open-indoor-air-quality-standards/go-iaqs-score/)
- [OpenAQ AQI Hub](https://openaq.org/about/initiatives/aqi-hub/)
- [US EPA AirNow AQI technical document](https://document.airnow.gov/technical-assistance-document-for-the-reporting-of-daily-air-quailty.pdf)
- [Preact official getting-started guide](https://preactjs.com/guide/v10/getting-started/)
- [uPlot official repository](https://github.com/leeoniya/uPlot)
- [Tailwind CSS source detection](https://tailwindcss.com/docs/detecting-classes-in-source-files)
- [DaisyUI configuration and component-family include/exclude](https://daisyui.com/docs/config/)
- [DaisyUI component catalogue](https://daisyui.com/components/)
- [ESP32-sveltekit project template](https://github.com/theelims/ESP32-sveltekit)
- [ESP Component Registry](https://components.espressif.com/)
- [Espressif JSON Generator](https://github.com/espressif/idf-extra-components/tree/master/json_generator)
- [OWASP CSRF Prevention Cheat Sheet](https://cheatsheetseries.owasp.org/cheatsheets/Cross-Site_Request_Forgery_Prevention_Cheat_Sheet.html)
- [doctest releases and source](https://github.com/doctest/doctest)
- [GoogleTest releases and source](https://github.com/google/googletest)
- [Catch2 releases and source](https://github.com/catchorg/Catch2)

Keep unresolved proposals with the open questions.

## Accepted decisions

| ID | Decision | Consequence in the specification |
|---|---|---|
| DEC-001 | Replace the original ESP32-H2/Zigbee concept with ESP32-S3 and Wi-Fi; MQTT is the primary external data transport. | Zigbee is outside the initial release; Home Assistant is only an optional MQTT consumer. |
| DEC-002 | Use an ESP32-S3 N16R8 board with ESP-IDF 6.x for development. | Superseded in detail by `DEC-027`; pinout remains a board-profile engineering selection. |
| DEC-003 | The station works independently. Other build profiles can reuse the firmware. | Local acquisition, assessment, and display do not depend on Home Assistant, MQTT, or weather availability. |
| DEC-004 | Initial environmental sensors use I2C only. Adding a sensor means adding a statically compiled driver implementing the shared contract. | Alternative sensor buses and runtime driver downloads are outside scope. |
| DEC-005 | Existing/selected bring-up hardware is SCD30, SPS30, a breakout sold as BME280/BMP280, SGP30, and SCD41. SHT45 and SVM41 are excluded for now. | There is no production BOM. Identify the Bosch chip before enabling its channels. |
| DEC-006 | An I2C address scan only identifies responding addresses. The matching driver must perform a device-safe positive probe before an instance is registered. | Address-only identification is forbidden; device identification and serial number are used where available. |
| DEC-007 | Previously accepted device inventory is stored and compared with startup discovery. New, missing, or replaced devices are shown to the user instead of silently accepted. | Inventory mismatch and explicit acceptance/rescan are part of discovery behavior. |
| DEC-008 | Capability describes what a driver can provide; a raw metric is a concrete measurement. The aggregator selects one canonical source; evaluators only create new metrics. | Capability, raw/canonical/derived metric, aggregator, and evaluator are distinct contracts. |
| DEC-009 | Drivers declare one default priority per capability. The aggregator selects the highest-priority usable source; it does not select a different source per UI/MQTT/evaluator consumer. | Historical ownership/numeric form superseded by `DEC-166`; one device-wide per-capability preference and rejection of per-consumer weights remain current. |
| DEC-010 | A sensor uses its own manufacturer-supported internal measurements for compensation. Generic cross-sensor compensation is not part of the initial release. | Superseded by `DEC-062` after review of the SCD4x, SCD30, and SGP30 manufacturer-supported external compensation inputs. Only declared, manufacturer-supported inputs qualify. |
| DEC-011 | Metrics are not modified or deleted after aggregation; evaluators append derived/assessment/recommendation metrics according to a dependency DAG. | The evaluator graph is built at startup and evaluator outputs remain traceable. |
| DEC-012 | Units are static contract metadata using conventional EU/Russian units and are not repeated in each runtime metric value. Raw, canonical, and derived metrics resolve the unit through the same versioned capability catalog. | Diagnostic, presentation, and future schema consumers obtain the unit from the capability contract whenever they render or expose a numeric value. This avoids ambiguous bare numbers without adding redundant per-metric RAM or allowing producer-local unit drift. |
| DEC-013 | Raw competing measurements are for diagnostics/debugging, not normal MQTT publication. Canonical telemetry may include selected source name and serial number. | External telemetry carries canonical/derived results and provenance, not driver-specific raw structures. |
| DEC-014 | UI and publishers do not determine air-quality thresholds or recommendations. Evaluators create status/recommendation metrics; presentation metadata maps them to color, icon, format, and visual priority. | The fixed layout lets users check the room at a glance. |
| DEC-015 | The initial local UI is English and favors pictograms, severity colors, and compact indicators. Stale external information is removed from normal display. | Localization and richer adaptive layouts remain future work. |
| DEC-016 | A bounded web interface is part of the product for setup and configuration. It must remain microcontroller-appropriate and must not grow into local history/graphing software. | Web UI scope is limited to status, configuration, inventory/maintenance, update, and diagnostics. |
| DEC-017 | Open-Meteo is the first weather-provider implementation behind an abstraction. | Provider choice is closed; location, requested fields, cadence, licensing profile, and recommendation rules remain open. Official documentation currently describes worldwide best-match forecasts and a no-key non-commercial API, with separate commercial terms. |
| DEC-018 | There is no general local environmental-history subsystem. An evaluator may keep only bounded state needed by its own algorithm. | Long-term history belongs in external systems; short windows are evaluator-local. |
| DEC-019 | The project is a mono-repository. Optional drivers/evaluators/publishers/providers are selected at build time; core registries and pipeline infrastructure are mandatory. | Runtime plugins are rejected; deprecated drivers can remain in source while being excluded from maintained release profiles. |
| DEC-020 | Firmware shall be recoverable/flashed by USB and shall support autonomous Wi-Fi update distribution through GitHub Releases. | Exact manifest, signing, channel, compatibility, and rollback policy remain open. |
| DEC-021 | The project is a personal/DIY station for home enthusiasts and is intended for eventual open-source publication. Commercialization, serial production, certification, and medical/regulatory claims are not planned. | The SRS no longer treats production markets, regulatory claims, or a production BOM as release blockers. See `DEC-238` for licensing. |
| DEC-022 | The current milestone is a standalone PoC focused on sensor drivers, acquisition/assessment algorithms, local presentation, and settings. External services and optional integrations can wait. | MQTT, Home Assistant, weather, OTA distribution, backup battery, and trend/history features are post-PoC and do not block implementation of the local core. The active implementation order is refined by `DEC-041`. |
| DEC-023 | The display available during early planning was considered temporary and replaceable. | Superseded first by `DEC-041` and now by the explicit selection in `DEC-184`. |
| DEC-024 | All available SCD30, SCD41, SPS30, BME280/BMP280, and SGP30 hardware may be used for driver development and testing. The project should support accessible alternatives, while profiles may disable older or inferior choices later. | There is no single production BOM. The supported-driver matrix is intentionally broader than any one assembled station, and development may exercise competing sources. |
| DEC-025 | The PoC is not throwaway Arduino-style firmware: it must establish maintainable component boundaries, contracts, and tests suitable for continued open-source development. | Bring-up shortcuts must not bypass the driver/data architecture, and implementation tasks require tests and requirement-linked handoff. |
| DEC-026 | The proposed initial UI hierarchy is accepted for PoC and will be detailed later: summary attention, dominant factor, per-domain cards, separate diagnostics, and evaluator-owned action text. | The main screen is not a flat number grid or an unsupported universal indoor AQI; environmental state and sensor/data health remain separate. |
| DEC-027 | Historical SDK selection. See `DEC-217` for the maintained pin. The PoC reference controller is ESP32-S3-WROOM-1-N16R8 and the framework is pinned to ESP-IDF v6.0.2. | The profile has 16 MiB flash and 8 MiB PSRAM. Carrier GPIO assignments remain to be selected and recorded during bring-up. |
| DEC-028 | The initially considered temporary PoC display was a 3.5-inch 480 × 320 SPI module with integrated touch. | Superseded by `DEC-041`; this hardware is not part of the active reference profile and creates no current implementation requirement. |
| DEC-029 | PoC sensors share one I2C bus, are connected before power-up, and do not require hot-plug or multiple instances of the same sensor model. | Multiplexers and per-sensor power switching are out of PoC; different supported sensor models may coexist when electrically compatible. |
| DEC-030 | The physical PoC is an open breadboard/development-bench assembly. The pictured ESP32-S3 Super Mini is only an optional experimental board. | No enclosure-specific accuracy or environmental rating is claimed, and the Super Mini does not create a second required build/test profile. |
| DEC-031 | The touch controller on the initially considered display module was identified during planning. | Superseded first by `DEC-041`; the current controller is selected in `DEC-184`. |
| DEC-032 | The hardware physically available for the PoC is SCD41, SCD30, SPS30, SGP30, and a breakout marked/sold as BME280/BMP280. | The combined BME280/BMP280 driver shall positively identify the two products and expose humidity only for BME280; photography or breakout silkscreen is not sufficient identification. |
| DEC-033 | The proposed project simplification is accepted: keep the normative SRS PoC-only, preserve post-PoC work in a separate roadmap, and implement through early hardware and SCD41 walking skeletons with a host-testable core. | Post-PoC requirements/questions no longer inflate the active baseline. `DEC-041` makes the SCD41 path first and defers display/input work. |
| DEC-034 | The accepted engineering direction is C++20 without exceptions/RTTI, monotonic internal time, a bounded diagnostic event ring, bounded steady-state structures, host fakes/tests, and reproducibly pinned dependencies. | These constraints live in `ENGINEERING_BASELINE.md`; metric freshness does not depend on wall-clock synchronization and dependency/tool commands must be proven by the scaffold. |
| DEC-035 | The future UI shall use an established embedded GUI/runtime stack rather than a custom widget framework; visual code generation may assist authoring but shall not own product logic or become a build dependency. | Runtime selection was intentionally deferred here and is now resolved by `DEC-184`. PlatformIO versus native `idf.py` was resolved separately by `DEC-036`. |
| DEC-036 | Native ESP-IDF `idf.py` pinned to v6.0.2 is the sole canonical build/test frontend for the first scaffold. | The repository has one CMake/component-manager configuration and dependency graph. PlatformIO is not added unless a later explicit decision replaces or proves equivalence with the canonical workflow. |
| DEC-037 | The PoC carrier is the board marked AI-S3, identified by the owner as an ESP32-S3-DevKitC-1-compatible design with matching header pinout. | The single reference profile may use the AI-S3/DevKitC-1 header layout, but AI-S3-specific schematic connections and conflicting published pin labels must be verified before assigning affected GPIOs. |
| DEC-040 | The AI-S3 native ESP32-S3 USB connector is the PoC development and recovery path; the CH343P connector is optional. | Native USB successfully flashed, monitored, and restored the board after an interrupted CH343P attempt. PoC acceptance does not depend on resolving the CH343P upload-stub failure. |
| DEC-041 | Historical sensor bring-up. See `DEC-184` for the selected display. The active PoC implementation order is sensor-first and headless. No display or input module is selected for the current reference profile; bounded UART diagnostics are accepted as the temporary sensor bring-up surface. | This historical implementation-order decision is superseded for current display work by `DEC-184`; presentation remains behind replaceable contracts. |
| DEC-042 | The initial SCD41 product profile uses standard periodic measurement, one-second readiness checks, five-second updates, a 120-second degraded `warming_up` period after the first accepted frame, a 15-second freshness limit, recovery after three consecutive acquisition errors with 1/5/30-second delays, `failed` after three unsuccessful recovery cycles, and a safe five-minute re-probe rate. No hardware power-cycle or user cadence setting is required. The initial driver leaves ASC unchanged and performs no calibration, compensation-setting, or persistent sensor writes. | The hardware-confidence diagnostic can be replaced by a testable product state machine without inventing timing or quality behavior. A successful recovery repeats initialization and warm-up; failed acquisitions do not overwrite the last accepted metric. SCD41 maintenance/configuration beyond read-only ASC diagnostics remains a later decision. |
| DEC-043 | Sensor extensibility is based on two project-owned, versioned C++ contracts: a statically registered `ISensorDriverProvider` for safe matching/creation and an `ISensorDriver` runtime interface for identity, lifecycle, capabilities, scheduling, acquisition, health, diagnostics, maintenance, and shutdown. Dependencies are injected through project interfaces and all outputs use common bounded types. | A new driver can be added without concrete-sensor changes in discovery orchestration, scheduling, aggregation, evaluation, or presentation. Drivers do not own hidden background tasks or expose ESP-IDF/vendor types, and every implementation must pass a reusable conformance suite. |
| DEC-044 | Source selection is a simple fixed per-capability ranking. The aggregator first excludes sources without a current usable metric or with a failed/unavailable driver, then selects the preferred tier; `degraded` remains usable and does not lower rank. Coexisting sources are strictly ordered, fallback and return to a recovered earlier-tier source occur on the next eligible metric, and PoC performs no averaging, fusion, dynamic reliability score, or user override. | `DEC-166` moves authorship out of drivers and removes stable numeric values without changing eligibility or fallback. `DEC-062` permits the selected canonical value to be supplied through a declared manufacturer-supported driver input, but input application never changes this selection policy. `Q-DATA-003` and `Q-DATA-004` are closed. |
| DEC-045 | The PoC discovers topology at startup or by explicit controlled rescan, not through runtime hot-plug monitoring. It persists the authoritative accepted physical-device inventory across power loss and compares every startup scan with it. A missing/failed/unavailable accepted sensor remains a user-visible hardware fault even when source fallback preserves an environmental measurement. | Runtime communication recovery remains driver-owned and bounded, but it does not silently adopt a new identity. Inventory mismatch, source fallback, and environmental quality are separate states. The later `DEC-089` fixes first-enrollment and new/replaced-hardware acceptance behavior. |
| DEC-046 | Source preference uses a `uint16` build-time value compared only within one capability, with `0` and `65535` reserved. The initial maintained profile uses coarse 10000-scale tiers and retains numeric values when drivers are disabled. A new sensor receives an unused per-capability value; existing values are not renumbered unless an explicit versioned decision changes preference. | The initial catalog left at least 9999 free insertion values between adjacent tiers and headroom outside the range. Future alternatives can be placed independently of discovery/registration order. SCD30 outranks the original SCD41 true-CO2 source; BME280 is the preferred ambient temperature/humidity source; BMP280 is the preferred pressure source; all single-source SPS30/SGP30 capabilities start at 30000. `DEC-104` later consumes part of the reserved CO2 space for the other official SCD4x variants without renumbering this original catalog. |
| DEC-047 | The initial measured capability catalog is fixed to true CO2, temperature, relative humidity, atmospheric pressure, all SPS30 float-output mass/number bins plus typical particle size, SGP30 TVOC in ppb, and SGP30 equivalent CO2 under a distinct ID. Canonical type/unit/semantic validation belongs to the capability; freshness and manufacturer range/performance evidence belong to the source descriptor; product preference belongs to composition. | `Q-SENS-003`, `Q-SENS-004`, and `Q-DATA-001` are closed. SGP30 eCO2 can never collide with measured `carbon_dioxide`; adding a compatible sensor reuses existing IDs without upper-layer changes. Source performance metadata is not an assembled-product accuracy claim; `DEC-090` later fixes the PoC non-claim. `DEC-107` later assigns device-specific output-domain and accuracy-band classification exclusively to the producer. `DEC-166` fixes preference ownership. |
| DEC-048 | PoC iteration 1 uses a fixed, versioned `indoor_attention_v1` evaluator profile. It reports independent CO2, particulate, TVOC-signal, and temperature/humidity comfort conditions on the ordered levels `good`, `fair`, `poor`, and `very_poor`; it does not invent a numeric composite indoor AQI, safety score, exposure limit, or compliance result. | `overall_attention` is the worst current enabled domain condition, with a deterministic dominant-factor tie order. Environmental attention remains separate from sensor/inventory health, so a hardware failure is never presented as bad air and good remaining data never hides the failure. |
| DEC-049 | The initial condition bands, PM averaging, and transition behavior are fixed contract data rather than runtime settings. PM2.5/PM10 use a bounded 300-bucket five-minute mean with explicit warm-up; other domains use the current canonical value. Worsening requires 30 seconds, improvement requires 120 seconds plus a quantity-specific recovery margin, and evaluator state resets on reboot. | WHO 24-hour particulate guideline/interim-target values are used only as early-attention anchors, not as a five-minute WHO or regulatory result. CO2 is presented as a ventilation indicator. TVOC uses explicitly product-defined engineering signal bands because SGP30 ppb for an unknown mixture has no universal health conversion. Comfort bands use the WHO 18 degrees Celsius cold-season reference and EPA humidity guidance plus documented product subdivisions. |
| DEC-050 | Missing and degraded evaluator inputs propagate through typed quality/reason fields. A partial PM or comfort domain may remain usable as `degraded`; overall attention retains the worst current environmental level while exposing incomplete coverage, and becomes unavailable when no domain is current. Typed actions are selected only from the dominant factor and retain the outdoor-air caveat where ventilation is suggested. | `Q-DATA-005`, `Q-AQI-001` through `Q-AQI-006`, `Q-STORE-001`, and `Q-CFG-005` are closed. Presentation may render the action but may not add medical, emergency, safety, or regulatory claims. |
| DEC-051 | Project-owned production firmware is allocation-free by default: fixed-capacity storage, finite scheduler work, no recursion, no dynamically created recurring RTOS objects, and no owning dynamic STL facilities. ESP-IDF or pinned dependency allocation is permitted only behind a reviewed adapter and must be included in profile resource evidence. | `ARCH-014` and `CODING_STANDARD.md` define the contract. Mechanical checks reject direct allocation facilities and target compilation rejects variable-length arrays and frames over the current 1024-byte guardrail. `DEC-090` later fixes the first numeric product budgets. |
| DEC-052 | Public cross-component API retains an `include/` boundary, while private driver headers and implementations live together below `firmware/drivers/`. Project headers use `.h`. ESP-IDF `SRC_DIRS` and host CMake `CONFIGURE_DEPENDS` discover production sources; explicit test entry points remain reviewable. | New implementation files do not require repetitive target source lists. Contributors must reconfigure an existing ESP-IDF build tree when source discovery does not rerun automatically. Core `include/src` separation remains because it represents a real public/private boundary. `DEC-100` later places the complete build graph below `firmware/`. |
| DEC-053 | Optional implementations originally used positive subsystem-scoped Kconfig flags and disappeared from the configured target graph when disabled. Implemented sensor families retained this rule. `DEC-130` later removed service/RGB selectors and the hidden station-composition gate, limiting functional inclusion flags to sensor drivers and the temporary OLED. | The original rule established positive driver exclusion and no-sensors evidence. Experience with the connected composition showed that switches for mandatory services multiplied unsupported variants; `DEC-130` narrows this decision while preserving driver exclusion and derived capacity. |
| DEC-054 | Resource cost is attributed by linked component/object and memory section, not by the complete enabled-versus-disabled image delta. Maintained target profiles use `-Os`, retain ELF debug information, and omit unused runtime per-tag log-level mutation. Fixed-capacity pipeline output has one owner and is exposed as a lifetime-bounded view instead of copied into a second maximum-capacity buffer. | A forced paired clean profile check reports image dependency closure, driver/protocol/composition code, read-only data, and static RAM separately. Ordinary validation may reuse alternate-profile evidence under the profile-contract fingerprint selected by `DEC-098`. UART diagnostics remain available for the headless PoC; `DEC-090` later fixes the release reserve thresholds. |
| DEC-055 | Optional sensor components use concise family names such as `firmware/drivers/scd4x` and concise subsystem log tags. The `aqi` prefix remains in global C++ namespaces, public include paths, Kconfig symbols, and mandatory core names where it provides collision avoidance. | Future drivers follow the same naming split. Renaming a component does not rename stable public namespaces or global configuration symbols. |
| DEC-056 | The common sensor-provider registry is a fixed-capacity, allocation-free, non-owning registry in registration order. It rejects duplicate provider objects and registrations beyond capacity. One bounded registry probe is active at a time: only providers declaring the requested endpoint are tried, a provider failure or negative match does not block later candidates, and driver creation is exposed only after a positive provider match. | Provider objects and any driver returned from them outlive the registry operation. Model-specific providers remain statically owned by enabled driver components and are added at the composition boundary; disabled components contribute neither code nor registry entries. Full-bus scanning, accepted-inventory reconciliation, and multi-driver runtime scheduling remain separate tasks. The original numeric capacity of eight is superseded by `DEC-079`. |
| DEC-057 | SOLID is an explicit design constraint adapted to MCU costs. Public seams use cohesive responsibilities, substitutable narrow project interfaces, dependency inversion, composition by default, interface inheritance, and `final` concrete implementations. Runtime polymorphism is accepted only at stable variation points and remains statically owned/fixed-capacity; RTTI, dynamic ownership, deep implementation hierarchies, and abstractions created only for stylistic purity are rejected. Host tests are grouped by production subsystem and exercise fakes through the same contracts. | `ARCH-016`, `ENGINEERING_BASELINE.md`, and `CODING_STANDARD.md` define the reviewable contract. Static analysis checks virtual-destructor/override safety, while human review remains responsible for SRP/OCP/LSP/ISP/DIP and cost. Internal evaluator state-machine types are not public test API. |
| DEC-058 | `Q-SENS-015` was lowered from P0 sensor work to P1 configuration/persistence work rather than blocking unrelated core or driver work. | Normative inventory behavior in `DISC-006`, `DISC-010`, `DISC-012`, `STORE-007`, and `LIFE-007` was unchanged by this scheduling decision. The later `DEC-089` closes the question and fixes the explicit acceptance workflow. |
| DEC-059 | Correctness, clear/cohesive design, and measured embedded efficiency are the engineering outcomes, in that order. SOLID, patterns, static checks, and size reports are supporting tools, not deliverables or grounds for checkbox refactoring. Added abstraction and resource cost require a concrete current need; optimization cannot weaken behavior or testability. | `ARCH-017` is the normative priority. Reviews prefer the simplest lower-cost implementation when alternatives are equally correct and clear, but record a deliberate evidence-backed trade-off when clarity and measured MCU cost conflict. |
| DEC-060 | Development usability for people, cloud agents, and open local coding models is P0 alongside low-cost defect detection. Repository checks use one documented quick/full entry point, with normal and ASan/UBSan host profiles over the same CTest suite. New tools are accepted only for distinct actionable signal or meaningful workflow simplification relative to setup, runtime, suppression, and maintenance cost. | `ENG-QUALITY-01` adds no firmware dependency or behavior. Focused checks remain available for diagnosis; the staged gate composes them. CI and any future test framework must reuse this repository-owned workflow rather than create a parallel hidden graph. |
| DEC-061 | Host tests use doctest v2.5.3 as a pinned host-only framework. The repository vendors only its MIT license and single header, compiles it without exceptions/RTTI, and keeps the existing five CTest executable boundaries and normal/sanitized profiles. | A measured AppleClang 21 spike found equivalent source/value diagnostics from doctest, GoogleTest v1.17.0, and Catch2 v3.15.0, but doctest had the lowest clean build, execution, binary, vendoring, and CMake ownership cost. All maintained tests now have named cases and source/value assertions; no configure-time download or firmware dependency is introduced. |
| DEC-062 | Replace the blanket cross-driver-compensation prohibition with a declarative, source-independent driver-input contract. Drivers declare immutable typed inputs analogous to output capabilities; common fixed-capacity orchestration resolves only canonical/derived metrics, validates quality/age/domain, and applies manufacturer-supported inputs without direct driver-to-driver calls. Runtime compensation is optional and non-blocking in the initial profile; calibration references remain separately authorized maintenance/configuration work. | The startup/controlled-rescan topology produces a bounded acyclic dependency graph used to order ready work without synchronizing all sensor cadences. Input loss/failure is diagnostic, never changes source preference or hides device faults, and never causes an implicit persistent sensor write. SCD41 canonical pressure was subsequently fixed in `DEC-063`, SGP30 derived absolute humidity in `DEC-070`, and SCD30 canonical pressure in `DEC-073`; all use the same common input seam. |
| DEC-063 | The first BME280/BMP280 profile uses positive chip-ID matching, forced mode at 1 Hz, `x1` oversampling, no IIR filter, no separate product warm-up, 3-second freshness, and the existing three-error/1-5-30-second/five-minute-reprobe lifecycle without hardware power cycling. The corresponding SCD41 pressure input accepts only `valid` canonical pressure from 700 through 1200 hPa with a 3-second age bound, coalesces updates, and writes the latest whole-hPa value no more often than once per 60 seconds through the non-persistent runtime command. | The BME280/BMP280 driver can provide the preferred ambient pressure/temperature/humidity source without a user-tunable profile. SCD41 acquisition remains independent of compensation availability or command failure, while input diagnostics preserve last-applied provenance. `Q-SENS-005` through `Q-SENS-008` are closed for BME280/BMP280 only, and the SCD41 pressure portion of `Q-SENS-011` is closed. |
| DEC-064 | Consecutive-error counting, common lifecycle states, bounded recovery-step selection, and failed-reprobe pacing are reused through one fixed-storage `DriverLifecycle` value owned by each concrete driver. Device commands, protocol phases, conversion, warm-up semantics, and deadlines remain in the concrete driver rather than a base-class state-machine hierarchy. | SCD41, Bosch, and SGP30 reuse identical policy mechanics without RTTI, dynamic ownership, another scheduler, or a deep inheritance tree. The helper remains a cohesive common mechanism, while different wire protocols remain explicit and host-testable. |
| DEC-065 | Optional sensor components expose only static provider-registration seams. Product-level target composition owns platform bus handles, provider discovery, statically allocated driver instances, dependency-graph construction, scheduling, canonical aggregation, input delivery, evaluation, and bounded presentation-neutral diagnostics. Device components own model-specific probing, protocol, lifecycle phases, and capability/input descriptors. | Adding or disabling a driver does not require model branches in the core pipeline. The no-sensors profile excludes target station orchestration as well as optional drivers, while enabled components remain statically linked and allocation-free. The current SCD41/Bosch/SGP30/SPS30 composition proves this boundary without pretending that its fixed-endpoint bench adapter is the final common discovery/recovery service. |
| DEC-066 | Sensor-driver integration uses a documented linear checklist and a project-owned static analyzer instead of building every Kconfig permutation. Each driver has its own host protocol/conformance tests; the default target builds all maintained drivers together; no-sensors proves exclusion; `check-driver-integration.py` verifies the Kconfig selection, source gate, public registration seam/call, default/no-sensors entries, host-test owner, and documentation entry for every driver component. | Validation grows approximately linearly with driver count rather than as `2^N`. A separate target profile is added only for a maintained product/hardware variant. `docs/DRIVER_INTEGRATION.md` is the authoritative contributor checklist; if a new integration point appears, the checklist and analyzer change in the same task. |
| DEC-067 | Project diagnostics use concise stable owner tags and a separate build-time DEBUG profile. The ordinary image keeps runtime per-tag mutation disabled. `tools/idf-debug.sh <tag[,tag...]|all>` creates an isolated image that compiles project-owned INFO/DEBUG records and raises only the selected project tag set at startup; unselected project owners and ESP-IDF subsystems remain at the ordinary threshold. `DriverIdentity::driver_type` is a statically stored, NUL-terminated family identifier, so each discovered driver configures its own selected tag without allocation, concrete-model branches, or another central driver-tag registry. | This provides focused, combined, or whole-project debugging without keeping DEBUG strings/call sites or the linked-list level machinery in the normal firmware. The diagnostic image deliberately pays the small runtime tag-level cost needed for build-selected filtering; the ordinary image does not. At `DIAG-LOG-01` acceptance the `all` image was 189,872 bytes versus 188,560 bytes for the comparable ordinary image and emitted raw measurements for both then-present drivers plus canonical aggregator detail. Exact size remains profile-dependent evidence rather than a product budget. Log text stays diagnostic rather than a golden-test protocol. `DEC-134` later changes the ordinary threshold from INFO to WARN. |
| DEC-068 | Correlate records from one scheduler iteration with a monotonically increasing `cycle` value and align the message body with one fixed-width `phase` column. Extend the isolated diagnostic selector from one tag to a comma-separated build-time set or `all`; selection remains project-owned and build-time, with no ESP-IDF subsystem DEBUG escalation. Cycle zero identifies startup work; a strongly typed unsigned 64-bit normal-cycle counter advances maximum to one explicitly. | Raw driver and canonical aggregator DEBUG can be enabled together, for example `scd4x,aggregator`, and visually compared within the same cycle. Periodic snapshots use the same correlation/layout without adding decorative separator records. Exact prose remains non-normative. Counter wrap is deterministic and cannot be confused with startup even though reaching it is operationally implausible. |
| DEC-069 | Project monotonic time uses unsigned 64-bit milliseconds. Deadline construction uses saturating addition and backward elapsed-time comparisons produce an invalid maximum-age result rather than unsigned wrap. Conversion of a saturated far-future deadline to the narrower scheduler tick type is bounded. The ESP-IDF adapter derives this value from the signed 64-bit microsecond uptime returned by `esp_timer_get_time()`, which restarts at boot/deep-sleep initialization. | The physical source would reach its signed microsecond limit only after roughly 292 thousand years, so operational overflow is not credible; saturation still makes fake-clock boundary tests and every deadline path deterministic and prevents a future deadline from becoming immediately due through arithmetic wrap. |
| DEC-070 | The initial SGP30 profile uses positive serial/feature-set identity at `0x58`, fixed one-second asynchronous IAQ acquisition, the existing `degraded/warming_up` reason during 15 fixed startup samples while the driver remains `initializing`, three-second freshness, and the shared three-error/1-5-30-second/five-minute-reprobe lifecycle. It never sends the bus-wide General Call reset. `absolute_humidity_sensirion_v1` derives a complete-provenance metric from canonical temperature/RH and supplies it as an optional valid-only input in unsigned 8.8 format, first when available and then no more often than once per 60 seconds. Baseline persistence/restore, inceptive baseline, production self-test, user cadence, maintenance, and hardware power-cycle are excluded from this profile. | Manufacturer command timing, output ranges, CRC, identity, 15-second initialization, one-second baseline-algorithm cadence, humidity formula, fixed-point command domain, and General Call scope come from the May 2020 SGP30 datasheet; feature-set `>=0x20` follows Sensirion's reference embedded driver. The profile closes `Q-SENS-005` through `Q-SENS-008` and the runtime-compensation part of `Q-SENS-011` for SGP30 without creating another lifecycle, direct BME-to-SGP dependency, or implicit persistent write. `DEC-087` later excludes baseline persistence from the complete PoC. |
| DEC-071 | The initial SPS30 profile positively matches CRC-valid product type `00080000` plus its hexadecimal manufacturer serial at `0x69`, uses float output and one-second data-ready polling, emits all ten specified outputs, gates canonical eligibility for the datasheet's maximum 30-second startup-stability interval, uses three-second freshness, and composes the existing three-error/1-5-30-second/five-minute-reprobe lifecycle with device-specific stop/start recovery. The driver leaves automatic fan-cleaning configuration unchanged, exposes no maintenance operation, performs no persistent write, and never requires reset or power-cycle. Its ten-value sample is exposed through one driver-owned bounded metric view whose lifetime ends at the next mutating driver call, avoiding both a greater-than-1 KiB copied return object and partial publication across scheduler cycles. | The SPS30-specific portions of `Q-SENS-005` through `Q-SENS-008` are closed from the official datasheet and existing common policy. `DEC-088` later defers manual cleaning and interval configuration beyond the complete PoC. The metric-view lifetime refines `DRV-019` without dynamic allocation or sensor-specific upper-layer behavior. |
| DEC-072 | The maintained headless target profile explicitly fixes both ESP-IDF console-UART and serial-monitor baud to 576000. Because ESP-IDF exposes a non-default baud through its custom-UART choice, the profile retains UART0 on the reference GPIO43/GPIO44 pins; native USB Serial/JTAG remains the preferred secondary path and does not acquire a UART baud dependency. | The complete all-DEBUG stream contains raw and canonical records for four drivers and sixteen canonical metrics; 115200 can become the diagnostic bottleneck. The higher checked-in rate keeps the optional CH343P/UART path useful without runtime configuration, while the ordinary firmware threshold is later narrowed to WARN by `DEC-134`. |
| DEC-073 | The initial SCD30 profile positively matches CRC-valid firmware and the complete manufacturer text serial at `0x61`, requires the existing non-volatile interval to equal two seconds without writing it, polls readiness once per second, gates canonical eligibility for 120 seconds, uses six-second freshness, and composes the shared three-error/1-5-30-second/five-minute-reprobe lifecycle with device-specific soft reset/restart. Optional valid canonical pressure from 700 through 1400 hPa is rounded to whole hPa, coalesced, and applied no more often than once per 60 seconds. All calibration and persistent settings remain unchanged and no maintenance operation or hardware power-cycle is added. Only endpoint `0x61` uses 50 kHz, a 200 ms SCL-wait bound, a 250 ms transaction timeout, and STOP-separated command/read transactions. | Sensirion specifies a maximum 100 kHz and recommends at most 50 kHz, requires clock stretching, documents occasional stretching up to 150 ms, and forbids repeated START. The selected endpoint bounds cover that behavior without slowing unrelated devices or pretending to close common pull-up, populated-bus, default timing, or software-recovery questions. This closes the SCD30 portions of `Q-SENS-005` through `Q-SENS-008`, the runtime-compensation portion of `Q-SENS-011`, and only the SCD30 endpoint portion of `Q-HW-005`. |
| DEC-074 | Manufacturer serial identity uses one bounded, self-contained, discriminated common value that preserves either the complete numeric serial or up to 32 manufacturer text bytes without allocation. `instance_id` remains a deterministic 64-bit correlation/index value and may hash the complete serial, but it is not authoritative persistent identity evidence. | Existing sensors expose numeric manufacturer serials while SCD30 exposes a printable text serial up to 32 bytes. Truncating or replacing that serial with a hash would violate positive re-probe and future accepted-inventory comparison; storing it in the copied identity value avoids dangling views, dynamic ownership, and model-specific upper-layer fields. |
| DEC-075 | MCU platform/resource observation is a target-side `system` diagnostic owner, not an `ISensorDriver`, physical or derived environmental metric, aggregator source, or evaluator. The focused `system` and `all` profiles compile a statically owned sampler that logs reset/platform data once and heap/PSRAM, current station-task stack high-water mark, scheduler lateness, and station-cycle wall elapsed evidence at most once per 30 seconds. Byte counts are accompanied by rounded current/peak utilization percentages, and cycle wall time by its rounded observation-window share. The ordinary image excludes its calls and strings. No task, queue, runtime tag registry, dynamic allocation, FreeRTOS run-time tracing, or claimed CPU percentage is added. | Treating MCU health as a sensor would pollute discovery, inventory, and source priority; treating it as an evaluator result would misrepresent platform telemetry as environmental derivation. ESP-IDF provides direct heap low-water/largest-block and task-stack evidence at low sampling frequency. Percentages improve bring-up readability without extra state, but cycle wall share still includes waits and logging. `DEC-090` later chooses reserve/deadline/soak evidence instead of adding global dual-core utilization. |
| DEC-076 | Repository-owned text uses one root EditorConfig with UTF-8/LF, final newlines, trimmed trailing whitespace, a 160-column editor limit, and language-specific indentation understood by VS Code, CLion, and other EditorConfig-aware tools. C/C++ formatting remains owned by the existing stricter 100-column `.clang-format`; vendored sources retain upstream layout. One scoped root `.gitignore` excludes generated build/test output, IDE/OS state, caches, logs, temporary files, coverage, and local secrets while leaving maintained defaults, manifests, locks, and source visible. | This gives people and coding agents consistent low-cost defaults without adding another formatter or dependency graph. EditorConfig's broader maximum does not weaken the maintained C/C++ formatter, and ignore rules cannot silently remove already tracked files; such paths remain visible to an explicit tracked-ignore audit. |
| DEC-077 | Keep a prominent safety disclaimer and a maintained third-party attribution register. | Preserve `DISCLAIMER.md` and `THIRD_PARTY_NOTICES.md` in distributions. See `DEC-238` for the software and documentation license. |
| DEC-078 | Replace the unused SCD41-shaped `StationSnapshot` with one current presentation-neutral station model. Its fixed storage covers the configured possible live-device count and at most one canonical metric for every known capability; the evaluator-owned `AttentionSnapshot` remains a distinct member rather than being recalculated or flattened by presentation. Assembly is explicit and transactional in the serialized station loop: duplicate/invalid/over-capacity input invalidates the in-progress generation, `finish()` verifies the expected device and metric counts, and only a complete replacement becomes current. | The five-driver target exposes one coherent current object without dynamic allocation, concrete-driver branches, or a UI framework. The original eight-device extent and its 4,112-byte measurement are historical evidence superseded by the profile-derived capacity in `DEC-079`; the ownership and transactional semantics remain. Device health stays separate from environmental attention; canonical quality/reason/provenance survive unchanged; units remain catalog metadata. Raw competing data, missing accepted-inventory identities, settings/maintenance commands, layout, rendering, and a future concurrent publication mechanism stay in their owning contracts. |
| DEC-079 | Replace the independent eight-driver, 32-source, 16-input, and five-runtime-slot limits with one build-profile capacity contract derived automatically from enabled-driver Kconfig metadata. Every compiled driver family declares its provider, possible-instance, board-endpoint, source-descriptor, and input-descriptor counts; CMake sums those values into compile-time constants used by the provider registry, runtime slots, endpoint composition, aggregator, input graph, and station model. Driver-local compile-time assertions and the integration analyzer keep metadata, descriptors, generated configuration, and default/no-sensors build graphs consistent. | This keeps every allocation static and exact for the configured feature set while allowing a future ten-driver profile to form ten slots without editing common code. The compiler still needs explicit array extents, while the linker remains the final whole-image flash/RAM fit check; linker overflow alone could not prevent an undersized array from being indexed. `DEC-056` and the numeric eight-device portion of `DEC-078` are superseded, not their ownership, transactional, or failure semantics. Before valid inventory exists, first enrollment uses all compiled providers. The later `DEC-089` fixes ordinary-startup filtering and controlled full-set rescan behavior. |
| DEC-080 | Sensor failures use one allocation-free two-part diagnostic contract: a common operation status plus operation context and bounded numeric detail, while an optional device-status snapshot preserves safe manufacturer-reported fault evidence independently of lifecycle state. Known protocol and validation failures are mapped specifically in every maintained driver. A driver reads a manufacturer status/error register automatically only when the operation is non-persistent, non-disruptive, bounded, and valid in the current device mode; positive internal device faults are ERROR records. | Numeric status values alone are ambiguous, while model-specific upper-layer branches would break the driver boundary. SPS30 provides a safe CRC-protected Device Status Register and therefore reads it once when recovery begins. SCD41 and SGP30 expose long or production-oriented self-tests, SCD30 exposes no comparable runtime fault register in the maintained interface, and the Bosch status register reports measurement/NVM activity rather than hardware health; these operations are not implicit diagnostics. |
| DEC-081 | Checked-in target and host workflows request parallel execution by default without storing a machine-specific worker count. `tools/idf.sh` selects Ninja unless the caller explicitly supplies another generator; `tools/check-host.sh` requests native parallel CMake build and CTest scheduling. | Ninja and CMake/CTest can choose concurrency appropriate to the current host, reducing human and coding-agent wait time without another build graph or persistent local assumption. Explicit generator and documented tool/environment overrides remain available for diagnosis or constrained machines. |
| DEC-082 | The project-owned I2C seam returns one fixed-size category/detail result. ESP-IDF `ESP_ERR_TIMEOUT` maps to `timeout`, both `ESP_ERR_NOT_FOUND` and `ESP_ERR_INVALID_RESPONSE` map to `nack`, other failures map to `bus_error`, and every error retains the raw `esp_err_t` bit pattern as opaque numeric detail. Maintained runtime drivers propagate that detail whenever a transport failure enters lifecycle policy. SPS30 validation records the failing output index plus raw float bits for a rejected measurement. | A portable category keeps driver policy independent of ESP-IDF while native detail makes intermittent breadboard failures actionable. Exact SPS30 evidence identifies the rejected channel/value without retaining another ten-float frame or adding strings to driver state. `DEC-107` later supersedes only the assumption that every value outside a manufacturer-guaranteed performance interval is an above-range rejection; transport diagnostics, hard validation evidence, consecutive-error counting, recovery sequence, and the unresolved populated-bus electrical/software-recovery contract remain unchanged. |
| DEC-083 | The final local PoC includes an external RTC that can retain civil time across controller resets and ordinary station power loss. Monotonic time remains authoritative for runtime scheduling and age; wall time is separate metadata for local display/calendar timestamps and age-sensitive persistent state. | RTC failure degrades only time-dependent behavior and remains visible without stopping environmental acquisition. This originally left device/module, bus, backup, synchronization, and invalid-time policy under `Q-HW-014`; `DEC-101` and `DEC-102` later select the controller, pins, DS3231 contract, and operational validity while physical module acceptance remains open. |
| DEC-084 | PoC iteration 1 does not expose user-initiated field/forced calibration, zero/span calibration, or sensor offset tuning that requires controlled reference conditions or an external reference instrument. Factory calibration remains untouched. | An apparently convenient calibration control would produce untraceable corrections in the intended home/DIY environment. `DEC-087` later defers sensor algorithm-state continuity and `DEC-088` closes the remaining PoC maintenance surface as read-only. |
| DEC-085 | Whole-station rechargeable Li-ion/LiPo backup remains post-PoC under `DEC-022`; it is not an RTC backup cell. PoC persistence must nevertheless be wear-aware and shall not emulate future power continuity with frequent flash writes. Every enabled algorithm-state record needs sensor/algorithm compatibility, training eligibility, maximum restore age, invalidation, integrity, and a bounded checkpoint interval. A final power-fail checkpoint is allowed when a deterministic trigger and verified energy reserve make completion safe. | Future backup power can keep the MCU and selected adaptive sensors running through short outages, which is better than reconstructing volatile state. At the controlled low-battery shutdown threshold it may checkpoint dirty eligible state once, then stop loads and shut down. Without that power path, an early supervisor signal plus measured hold-up energy can provide the same guarantee; an ADC fluctuation or brownout interrupt after the rail has collapsed cannot. `DEC-087` later selects no sensor algorithm-state persistence for PoC and retains the low-battery checkpoint only as a future option. |
| DEC-086 | Non-destructive manufacturer diagnostics are exposed through bounded diagnostics and a future system-information/maintenance surface. A manufacturer-documented safe service procedure may run automatically only when it needs no controlled reference and performs no destructive reset/configuration erasure; all other maintenance remains explicit. | Driver input, runtime recovery, algorithm-state continuity, service, calibration, and destructive reset are separate operation classes. Keeping them separate prevents ordinary recovery or compensation from silently becoming a persistent calibration write while allowing procedures such as a sensor's own scheduled fan cleaning to follow manufacturer guidance. |
| DEC-087 | PoC iteration 1 does not implement SGP30 baseline persistence, any other sensor algorithm-state persistence, or a generic checkpoint framework. The connected SGP30 uses normal cold start and is expected to be replaced by SGP41 in a future sensor profile. If retained state later proves necessary, eligible dirty state is checkpointed once at controlled low-battery shutdown rather than periodically during ordinary measurements, and restore remains subject to the manufacturer's maximum state age. | In the current sensor set only SGP30 offers materially relevant external baseline continuity, and it is not the intended long-term gas sensor. SGP41 VOC state is useful only after sufficient training and for interruptions no longer than the vendor's short restore window; saving it cannot make an expired state valid. Implementation now would add storage schema, wear policy, validation, tests, and maintenance surface for little PoC value. `DEC-087` narrows the generic provisions of `DEC-085` and supersedes the open baseline part of `DEC-070`, `DEC-084`, and `Q-SENS-009`. |
| DEC-088 | Historical PoC scope. `DEC-155` and `DEC-178` later approved bounded operations. The PoC sensor maintenance surface is read-only: current drivers expose availability, health, manufacturer status, and safe bounded diagnostics but advertise no user-invokable operation. SPS30 keeps its existing manufacturer-default internal automatic fan-cleaning behavior; firmware does not schedule a duplicate cleaning or rewrite its interval. Manual fan cleaning, opt-in self-tests, device/factory reset, persistent ASC changes, and other sensor-persistent configuration are deferred. | Continuous home-station operation already receives SPS30's safe manufacturer service without another scheduler. The remaining operations are unnecessary for PoC acquisition/evaluation, disruptive, destructive, persistent, assembly-oriented, or require UI authorization work with no current outcome. Keeping the common maintenance outcome seam preserves future replaceability without building command UI, authorization, or operation-specific state machines now. This closes `Q-SENS-009`. |
| DEC-089 | If no accepted-inventory record exists, including after factory reset, the station scans through every compiled provider and atomically accepts the complete positively identified result without confirmation. A valid later inventory limits ordinary startup to required provider families; explicit local rescan temporarily exposes all compiled providers and requires acceptance before new/replacement identities enter canonical processing. Corrupt/incompatible inventory is not equivalent to absence and cannot be silently rebuilt. Factory reset is a confirmed local operation that erases all project-owned persistent application/settings storage domains, then restarts into first enrollment; it does not perform a whole-flash erase or erase executable/recovery data or manufacturer-owned sensor state. User configuration, inventory, and any concretely required component-owned state are persisted in separate versioned ownership domains and remain independent of RTC validity. Configuration changes are validated and committed transactionally; a restart-required candidate remains pending until successful startup application. | First enrollment is already verified by the assembler or DIY owner and does not need a redundant acceptance step. Later replacement is materially different because an existing trusted identity is being changed, so diagnostics/rescan retains explicit review. Separating absent from corrupt storage prevents a fault from silently redefining installed hardware. Application/settings-storage reset matches the owner's expectation of a clean configuration partition while preserving bootability and external factory calibration. Persistent categories describe ownership, not permission to add unused baseline/calibration/diagnostic-log frameworks; `DEC-087` and `DEC-090` remain authoritative. Build-time source priorities and fixed `indoor_attention_v1` thresholds remain non-configurable. This closes `Q-SENS-015`, `Q-CFG-001`, and `Q-CFG-003`; the exact enabled setting registry remains `Q-CFG-002`. |
| DEC-090 | PoC reliability and acceptance are defined at the atomically published `StationModel` boundary rather than by a second system-wide set of per-sensor freshness rules. Presentation becomes available within five seconds, model assembly follows a completed processing cycle within 250 ms, and a published generation reaches presentation within one second. For present healthy sources, first-valid canonical publication is bounded to 5 seconds for BME280/BMP280 ambient capabilities, 20 seconds for SGP30 gas, 35 seconds for SPS30 particulate, and 130 seconds for SCD30 or one SCD4x measured-CO2 source. Release acceptance requires one recorded actual hardware composition and a 72-hour run with zero automatic MCU reboot/watchdog and no progressive resource exhaustion; repeated component recovery remains bounded and never reboots the MCU for an ordinary peripheral fault. Committed configuration/inventory survives sudden power loss transactionally, while measurements, trends/history, logs, and diagnostic events are volatile and are never periodically persisted. The ordinary image uses at most 75% of one deployable app slot; initialized internal heap and every recurring project task retain at least 25% reserve; core correctness does not depend on PSRAM. A future OTA layout reserves two complete app slots and OTA metadata separately, without promoting OTA into PoC. Acceptance covers the actual assembly present at sign-off, uses host/fake tests for deterministic failure space and hardware for physical behavior, makes no assembled-product accuracy guarantee beyond source-specific manufacturer evidence, and is approved by the project owner. | `StationModel` is the sole product current-state publication contract but does not take over acquisition, validation, aggregation, or evaluation. There is no second global freshness table, UI-side validity reconstruction, or combinatorial hardware-revision matrix. The project does not spend flash endurance on information explicitly allowed to disappear. The then-current single-app partitioning and deferred layout selection are superseded by the maintained dual-slot profile in `DEC-095`. Qualitative display/enclosure thermal A/B evidence is required after those parts exist, but no chamber, reference instrument, or numeric assembled accuracy target is claimed. This closes `Q-SENS-012` through `Q-SENS-014`, `Q-UI-008`, `Q-NFR-001` through `Q-NFR-005`, `Q-NFR-008` through `Q-NFR-010`, and `Q-TEST-001` through `Q-TEST-005`; adapter blocking/watchdog bounds remain `Q-NFR-006`. `DEC-104` extends the same timing profile to the other standard-periodic SCD4x variants without claiming unowned hardware evidence. |
| DEC-091 | Treat product current-state outputs as build-selected subscribers to complete `StationModel` generations. The display/UI subsystem, on-board RGB LED, and future Web/MQTT publishers are examples; each owns its projection, formatting, transport, pacing, and retry without querying drivers, raw/canonical streams, or evaluators independently. A display page is normally an internal UI projection rather than a separate system subscriber. The RGB LED is accepted as one such optional local subscriber rather than a debug-only side channel. | This preserves the sole current-state boundary in `ARCH-020` while allowing additional output channels without model-specific branches in the core. Publication only exposes complete generations and cannot perform subscriber I/O inline; latest-state consumers may coalesce superseded generations. Build-time composition is sufficient, so the decision does not introduce runtime plugin discovery, dynamic registration, model ownership transfer, or allocation. Web/MQTT remain post-PoC features even though their architectural boundary is fixed. RGB semantics and the physical mapping that were still open here are resolved by `DEC-092`, `DEC-093`, and `DEC-096`. |
| DEC-092 | The required local screen groups are main summary, per-domain details, and system/diagnostics; a dedicated local settings screen is not selected yet. Main/detail expected domains are derived when an inventory is first accepted or an accepted replacement is committed, not from every driver compiled into the image. Ordinary reboot/recovery/re-probe cannot reflow that layout, unaccepted discoveries cannot enter it, and accepted missing devices/capabilities remain visible. The inventory change will extend `StationModel` with a fixed expected-capability set and accepted-device health slots, including missing/unavailable entries; it does not expose inventory transactions to subscribers. Touch with visible Back/Home is primary, read-only details return after 60 seconds, and active transactions are never timed out. Manual brightness and night mode are supported without ambient auto-dimming; scheduling requires valid wall time as refined by `DEC-102`. Display state is not color-only. RGB does not animate on ordinary model updates: it keeps an environmental base, overlays cyan recovery or double-magenta device/inventory/storage-fault patterns, dims at night, and is off only by user choice. | Compiled providers describe what the firmware could support, while accepted inventory describes the physical product the owner accepted. This supersedes only the `DEC-078` exclusion of absent accepted-device records from the eventual current model; enrollment/replacement ownership remains outside it. A stable expected set prevents faults from disappearing through layout reflow. The RGB overlay preserves environmental and hardware information simultaneously without turning every measurement cycle into activity indication. Exact display layout/artwork/readability, screen-off/default values, settings surface, RGB startup/no-current-model indication, and physical LED GPIO were still open at this decision; later RGB details are fixed by `DEC-093`/`DEC-096`. This closes `Q-UI-002` and narrows the other UI questions. |
| DEC-093 | Historical control placement. `UI-041` and `DEC-200` govern current settings ownership. PoC does not require a dedicated general-purpose local settings screen. Required local inventory/factory-reset actions and minimal display controls such as brightness/night mode belong to system/diagnostics or a bounded quick panel, while the configuration registry, validation, transactions, and persistence remain presentation-independent. A future local Web client may become the primary surface for the broader setting set, but networking also requires a local bootstrap/recovery route that does not depend on an already-working station connection. Before the first complete `StationModel` generation, RGB provides a dim-blue startup indication; it never signals ordinary generation updates. | A small local control surface is cheap once touch UI exists, while Web-only configuration adds provisioning, HTTP, authentication, network recovery, resource, and security scope rather than replacing the common configuration backend. Keeping the backend independent allows local and Web clients without duplicated rules. System/diagnostics remains available while networking is broken. This closes `Q-UI-009` and `Q-UI-011`; `Q-CFG-002` still owns the exact runtime-setting registry/defaults. `DEC-096` later selects slow breathing for that startup indication and resolves the physical mapping; `DEC-130` later makes networking part of the mandatory composition. |
| DEC-094 | Fix the hardware-independent display-state and readability contract. The main screen supports a glance from about 1.5 m. The 3.5-inch panel is designed for reading details and using touch controls at up to 50 cm from the eyes. Retain primary/secondary glyph x-height minima are 4/2.5 mm, touch targets are at least 9 mm square, and text contrast minima are 4.5:1 ordinary and 3:1 large. Warm-up values remain visibly degraded with a clock/progress cue. Recovery may retain the last accepted value only until stale. Stale main cards show dash plus age/time cue; details may show the old value only with age. Accepted missing/failed hardware never disappears through layout reflow: current fallback canonical data remains displayable while the persistent device fault stays visible, otherwise the domain shows unavailable/dash and reason. Pending inventory replacement remains diagnostic-only until acceptance. | Physical rather than pixel-only minima survive resolution changes and can be checked on the selected panel. Stale data is available for diagnosis but cannot masquerade as current. Fallback preserves useful environmental data without hiding a hardware fault. Exact font family, icons, palette values, and resolution-specific arrangement remain hardware-artwork work rather than an open behavioral contract. This closes `Q-UI-004` and `Q-UI-007`, completes `REQ-PRESENTATION-01`, and leaves `Q-UI-001`, `Q-UI-003`, and `Q-UI-006` narrowed to display-specific choices. |
| DEC-095 | Select one maintained custom partition profile for the N16R8 target: separate 32 KiB system `nvs` and project-owned `aqi_data` NVS partitions, 8 KiB OTA metadata, a 128 KiB reserved coredump partition, and two independent 4 MiB OTA application slots without a factory application slot; remaining flash stays unallocated. OTA transport/distribution remains outside PoC. If corrupt, incompatible, or unreadable project storage leaves no selectable accepted-inventory generation, startup does not construct the sensor pipeline or silently re-enroll. It exposes a diagnostics-only local presentation that explains the blocking state and offers bounded retry plus confirmed application-data reinitialization/factory reset. Controlled inventory rescan remains assigned to the future system/diagnostics control surface rather than a temporary UART command. | Separating application state from ESP-IDF/Wi-Fi state makes a confirmed project-data reset and future migration/corruption handling narrow and auditable. The N16R8 capacity can reserve two complete update slots now without adding OTA networking or security scope. Recovery must remain reachable without a `StationModel`, so the system/diagnostics subscriber also receives bounded startup/system state while normal sensor/current presentation still consumes only complete model generations. |
| DEC-096 | Resolve the AI-S3 on-board RGB discrepancy by the observed hardware result: GPIO48 drives the single WS2812B-compatible pixel and the distinct GPIO47 probe produces no LED response. The maintained profile therefore uses GPIO48 and one pixel. Before a complete current model exists, that pixel uses a slow dim-blue breathing cue; after publication it holds the environmental base and uses only the accepted cyan-recovery or double-magenta fault overlays. Publishing another ordinary generation does not restart any effect. The output is a positive Kconfig feature with a fixed-capacity RMT payload and no project-owned task or dynamic allocation. Its transport may broadcast the same semantic state over a bounded serial pixel count, but independent zones, spatial effects, and enclosure lighting remain post-PoC until a physical topology, power budget, and zone mapping are selected. | The physical probe is stronger evidence for this carrier revision than the conflicting pinout image and schematic labels. Breathing communicates that startup is progressing without turning every measurement generation into noise. Broadcasting one existing semantic state adds only three payload bytes and one pixel transmission time per configured pixel, whereas spatial effects would create a new product projection without known geometry. The final perceptual timing implementation and current resource attribution are recorded by `DEC-097`. This closes `Q-HW-013` and supersedes only the steady-startup wording in `DEC-093`. |
| DEC-097 | Treat RGB timing and brightness as human-interface behavior rather than proof that different frames were transmitted. The first dim-blue startup cue is held for two complete approximately 3.2-second cycles even when the first model arrives sooner; each begins and ends at zero output and follows one fixed perceptually shaped physical 8-bit table sampled directly at the common 10 ms service interval. Sensor-discovery waits service RGB deadlines rather than skipping due frames. Environmental bases change directly between their colors through an approximately 1.2-second eased cross-fade; no intermediate off/black state is introduced, and another publication with the same projected state does not restart it. Startup breathing and its first base transition are exclusive: an already-known recovery or fault is queued until that sequence finishes and then starts at phase zero. Cyan recovery and double-magenta fault overlays transition directly to and from the current base through 400 ms eased fades. Recovery uses one pulse in a 30-second cycle; a persistent fault uses two pulses in a 60-second cycle. A newly entered overlay after startup begins immediately, while the long base interval prevents a maintenance condition from resembling an urgent alarm. Projection emits physical 8-bit channels without temporal dithering; fixed progress tables and three bounded integer endpoint blends implement direct color transitions. The maintained open-bench profile uses 100% because reducing it to 35% materially worsened visible quantization. Future time-varying local outputs apply the same principles of perceptible dwell, direct color interpolation, perceptual brightness, easing, and physical-output verification proportionally. | On-target observation first showed that a sub-second visible interval was not meaningfully perceivable. One guaranteed cycle then became recognizable, but its coarse frames and non-zero endpoints exposed a visible staircase; the owner selected two finer breaths because startup is rare and the added dwell improves recognition. A later 35% master-brightness trial reduced already-low semantic channel values to too few physical levels, confirming that output limiting and perceptual curve design are separate concerns. Disconnecting the accepted SGP30 correctly produced cyan recovery followed by double-magenta missing-device fault over the retained amber base, but rapid repetition looked disproportionately urgent; the accepted 30-/60-second cadence makes an isolated recovery easy to miss by design while preserving calm persistent reminders. The same cold-start test exposed startup and fault timelines running concurrently; serializing them avoids a confusing light show and prevents the first overlay from entering mid-pattern. A 320-byte startup table and direct physical progress lookup remove near-zero residual flicker without floating point, a private task, allocation, or recurring RTOS object; the adapter still skips unchanged physical frames. Materializing every possible color-pair transition would consume roughly 7 KiB for no behavioral gain, whereas three integer blends on sparse 100 Hz transition frames are negligible by inspection. The one-pixel WS2812 transmission occupies about 109 microseconds, so a continuous 100 Hz transition reserves at most about 1.1 percent of its RMT channel's wall time before unchanged-frame suppression; actual effects are sparse. The startup cue itself satisfies the five-second presentation-availability requirement in `UI-018`; `UI-025` explicitly owns its bounded exception to the one-second new-model response in `UI-019`. Later state changes retain the ordinary publication response bound. Current resource attribution is recorded after the final physical curve is built. |
| DEC-098 | Resource-impact work starts with a bounded theoretical estimate of static bytes, dependency closure, operations per update and cadence, and ownership/stack changes. Exact target variants are built only when the bound can affect a budget or design choice, is uncertain/nonlinear, changes physical behavior, or is required for final acceptance. Profile-sensitive Kconfig, CMake, defaults, composition, integration checks, partitioning, and toolchain identity are fingerprinted; explicit `measure` mode forces clean paired builds and fresh attribution. | Building every optional combination is combinatorial and does not improve confidence proportionally. The static integration analyzer plus ordinary/inverse endpoints cover registration and exclusion, while the fingerprint prevents stale graph evidence from crossing a composition/toolchain change. Cached attribution is identified as reused rather than presented as a current exact delta. `DEC-187` supersedes the exact incremental/clean gate mechanics without weakening final `TEST-008` sign-off. |
| DEC-099 | Treat product design as a task-oriented behavior contract rather than a visual manifesto. Local presentation serves an ordinary room viewer and a technical owner/maintainer; the main summary prioritizes immediate condition/reason/action comprehension, domain details expose measurement context, and system/diagnostics owns hardware and recovery complexity. The primary standalone journeys cover glance status, reason/action, environmental-versus-device distinction, technical inspection, and offline configuration/recovery. Human-facing outputs may use different modalities but cannot assign conflicting meaning to the same state. Final display acceptance uses the selected physical panel at full scale rather than treating pixel mockups as sufficient evidence. | Most general principles in the accepted discussion were already embodied by the bounded PoC, `StationModel`, evaluator-owned actions, fixed screen groups, physical readability, perceptual timing, and the engineering outcome order. The remaining gap was an explicit distinction between the person casually reading the room state and the enthusiast maintaining the device, plus end-to-end journeys connecting existing requirements. Progressive disclosure keeps implementation details off the main screen without hiding device faults; shared semantics prevents display, RGB, and future human-facing clients from contradicting one another while preserving adapter-specific rendering. Exact display/controller, layout, palette, icons, typography, enclosure, and visual identity remain open or deferred. No Apple/book reference or generic design framework becomes a product dependency. This narrows `Q-UI-001` and `Q-UI-003`. |
| DEC-100 | Make `firmware/` the repository's single self-contained ESP-IDF project, including target manifests/defaults/partitions, production components/drivers, maintained profiles, and host tests. Root `tools/` remain the canonical entry points and select that project automatically. Within the application component, `station/` owns composition/orchestration and immutable profile data, `platform/` owns private ESP-IDF adapters, and `diagnostics/` owns target diagnostics. Existing `components/` and `drivers/` boundaries remain below `firmware/`; no duplicate root `core`, `presentation`, or driver tree is introduced. | The monorepository is expected to gain schematics, PCB, enclosure, and other non-firmware artifacts. A firmware subtree prevents those domains from accumulating around an ESP-IDF-shaped repository root while preserving one build graph. The existing component boundaries already express dependency and optionality correctly; moving them again by namespace would add navigation/CMake churn. Extracting the fixed endpoint/capability profile, ESP-IDF I2C adapter, and large immutable RGB timing tables reduces mixed-concern context without adding allocation, tasks, virtual seams, or runtime work. Empty future product directories are not created before they own artifacts. |
| DEC-101 | Assign ESP32-S3 general-purpose I2C controller 0 to the existing GPIO5/GPIO6 environmental-sensor bus and controller 1 to a separate local-system bus intended for selected RTC, ambient-light, touch-input, and similar board-owned peripherals. Treat clock rate as an endpoint property rather than labeling either controller intrinsically slow or fast. Keep the system controller assignment explicit but do not instantiate its bus, select GPIOs, or add endpoint capacity until concrete hardware owns those resources. | ESP32-S3 and ESP-IDF v6.0.2 expose two functionally equivalent general-purpose I2C controllers, both master-capable and supporting Standard/Fast mode through 400 kHz; peripheral signals are GPIO-Matrix routable. Keeping controller 0 on the already verified sensor wiring avoids needless rewiring and identity churn. A separate controller isolates SCD30 clock stretching, slow sensor transactions, and future sensor-bus recovery from touch/time/local-peripheral traffic. ESP-IDF configures SCL rate per device handle, so a physical bus may serve compatible endpoints at different rates; 400 kHz still requires every selected device and the actual pull-up/capacitance profile to support it. This narrows the bus-placement part of `Q-HW-014` without selecting RTC hardware, system-bus pins, pull-ups, or synchronization policy and without closing `Q-HW-005`/`Q-HW-008`. |
| DEC-102 | Target a 3.3 V DS3231-family mini-module at `0x68` on local-system I2C1 SDA GPIO15/SCL GPIO7 with a 100 kHz RTC endpoint and no required interrupt/clock-output GPIO. Treat wall time as operationally `unavailable`, `invalid`, or `valid`, not externally certified or source-authenticated. The concrete RTC system-peripheral driver owns device-specific coherence, register/status decoding, calendar validation, and normalization; it is not an environmental `ISensorDriver`. For DS3231, a valid value requires a coherent structurally valid calendar and clear `OSF`. Keep RTC validity independent of accepted inventory and add no NVS trust marker. A valid normalized sample seeds the MCU wall clock; successful NTP or explicit manual synchronization updates both clocks, clears device-specific invalid state through the driver, and verifies normalized readback. Store UTC in the RTC and apply local time-zone policy at presentation/scheduling. Do not instantiate I2C1 or accept the ordered module until its actual cell, charging path, pull-ups, 3.3 V logic, retention, and fault isolation are physically verified. | Both rows of the proposed inventory/OSF truth table reduce to RTC-driver validity, so inventory adds no information and would create an unrelated persistence dependency. `OSF` is useful because a stopped oscillator can leave plausible stale calendar registers, while “trusted” would overstate what the hardware can prove. Keeping BCD, calendar, and status-bit rules inside the DS3231 driver lets a later counter-, epoch-, or status-register-based RTC preserve the common wall-clock service and all consumers. The target Waveshare 29318 candidate uses GPIO15/GPIO7 for its FT6336U touch example, so this system-bus pin pair preserves that path without selecting the display; the example's GPIO6 backlight mapping must be remapped because GPIO6 already owns sensor SCL. Per-endpoint speed keeps RTC traffic conservative while allowing a later 400 kHz touch endpoint after populated-bus acceptance. This closes synchronization and validity policy under `Q-HW-014`; actual delivered-module electrical/backup acceptance remains open. |
| DEC-103 | Treat an official manufacturer source repository as a required reviewed reference alongside product documentation whenever one exists, with a registry package secondary to its upstream repository. Pin the reviewed revision and record the compared protocol/timing/error/maintenance surface plus deliberate project differences in each driver component. Use the manufacturer's product-family taxonomy even when the project supports only a positively identified subset, and enumerate that supported subset explicitly; shared project code does not create a family the manufacturer does not define. Rename the vague `bosch_env` component, Kconfig family, provider/driver, protocol namespace, test owner, log tag, and persistent `driver_type` to explicit `bme280_bmp280`; use `scd4x` as the manufacturer-family component and persistent driver type. | Official code can reveal command ordering, timing, generated conversions, edge cases, and maintenance operations that a datasheet-only implementation may miss, but importing it wholesale would bypass project lifecycle, fixed-storage, capability, diagnostics, and licensing review. The five-driver audit found no measurement-path mismatch requiring a protocol change. Bosch publishes BME280 and BMP280 as distinct products rather than one broad environmental family, so their shared project component names both explicitly. During active initial development both renamed persistent identities intentionally invalidate the old inventory; the project resets/re-enrolls it instead of carrying a permanent legacy alias or migration layer. `DEC-104` separately accepts every official SCD4x variant through the family component. This implements `ARCH-022` without adding a runtime dependency. |
| DEC-104 | Extend the single SCD4x provider/driver from the hardware-tested SCD41 to the official SCD40, SCD41, SCD42, and SCD43 variant identifiers while retaining one standard-periodic state machine and one fixed `0x62` endpoint. Report exact model/provenance; product CO2 preference is SCD43 before SCD41 before SCD42 before SCD40, while all mutually exclusive SCD4x temperature/humidity alternatives share their respective fallback tier. Restrict the shared implementation to commands documented by the official family implementation and applicable standard-periodic profiles; do not expose model-only single-shot behavior. Treat SCD42 as an official legacy family member evidenced by its 2022 datasheet plus the current Sensirion SCD4x repository. | Sensirion's current embedded implementation positively identifies all four variants and exposes one common standard-periodic measurement, readiness, CRC/conversion, pressure-input, serial, ASC, stop, and reinitialization surface. The current April 2025 family datasheet specifies SCD40/SCD41/SCD43, while the archived SCD42 datasheet specifies the same periodic outputs and core commands; no second project state machine is justified. SCD43's published CO2 accuracy supports placement below faster SCD30 and above SCD41. The one non-multiplexed address means only one SCD4x variant can be instantiated, so equivalent family T/RH fallback tiers cannot create a runtime tie. Software support for unowned variants is host/reference verified, not physical-hardware acceptance. Numeric authorship is superseded by `DEC-166`. |
| DEC-105 | Add the connected four-pin 128 by 64 SSD1306-compatible OLED as a temporary optional close-range `StationModel` subscriber on local-system I2C1 GPIO15/GPIO7, 400 kHz, 7-bit address `0x3C` (`0x78` write address). Use upstream U8g2 pinned by exact git revision with its one-page 128-byte buffer and public-domain `5x7` font. Keep every abbreviation, rounding rule, row choice, quality token, hardware-health reduction, and update coalescing rule inside the new presentation component/target adapter; do not add display-shaped data or behavior to core, evaluator, station composition, or drivers. The adapter is blank before the first complete model, performs no navigation/animation/input, updates at most once per second after a changed model, creates no private task/queue, and treats missing display hardware as a non-fatal output fault. Keep the positive build flag enabled only for the current bench profile and remove the implementation plus linked U8g2 symbols when disabled. | The temporary module can make the existing complete model useful before the final display arrives without reopening the product panel or UI-runtime selection. A fixed eight-row ASCII projection preserves overall condition, evaluator factor/action, canonical metrics/quality, and separate hardware health within 128 by 64 pixels, but is deliberately not a second domain model or a claim that the final glance-distance/touch journeys are accepted. Project code owns fixed storage only; U8g2's setup path may use its bounded library internals. ESP-IDF v6 dependency discovery cannot reliably make a git dependency conditional on project Kconfig during a clean first configure, so the pinned managed component remains discoverable in both build graphs while conditional component sources and linker garbage collection keep every U8g2 symbol out of the disabled image. The profile gate checks that distinction explicitly. |
| DEC-106 | Refine the temporary OLED from its initial static bring-up dump into the owner-accepted fixed-column diagnostic summary without promoting it to the final UI. Keep eight fixed-character rows: an overall/action header with right-aligned operational/accepted device health, a complete action message overridden by a higher-priority device problem, a blank separator, and five metrics ranked by evaluator-produced human impact. Use `>` only for non-good environmental attention, reserve header `!` for accepted-device fault, and retain final-column `+`/`.`/`^`/`-` only for metric quality. Select PM2.5 versus PM10 from the evaluator's particulate factor rather than duplicating thresholds. Alternate the header every four seconds and scroll only overflowing row-2 text by one character per 500 ms with 1.5-second endpoint dwell; preserve timing across ordinary value updates. All selection, formatting, fixed storage, and monotonic phase state remains inside the optional component/target adapter and the existing station service loop. | The constrained display is useful as a pre-final-display semantic prototype and technical-owner aid, but does not justify navigation, input, a widget framework, or changes to `StationModel`. Human-impact ranking makes the five available metric rows useful when six contextual candidates exist; deterministic severity/factor/tie ordering prevents arbitrary churn, while the persistent row-2 device override prevents an omitted low-priority metric from hiding hardware failure. Physical review accepted the geometry and found `>` more naturally directional for a metric needing attention, while `!` reads as the exceptional hardware state; separate columns keep both distinct from metric quality. The decimal point, unit, and status columns remain physical visual anchors even when values or row rank change. A full U8g2 page-buffer refresh transfers roughly 1.1 KiB; the 2 Hz worst recurring marquee therefore occupies about 5% of the separate 400 kHz local-system bus by inspection, with ordinary header-only animation at 0.25 Hz and unchanged-frame suppression. This bounded cost is acceptable for the temporary bench adapter. This supersedes only DEC-105's static/no-animation and once-per-second wording; its hardware, dependency, optionality, blank-before-model, and upstream-boundary decisions remain in force. Exact row width is corrected by `DEC-108`. |
| DEC-107 | Model every physical value with three distinct boundaries: a capability-wide semantic domain, the sensor's technically admissible output domain `A..B`, and any nested manufacturer-guaranteed accuracy/performance interval `V..G`. The concrete producer validates its protocol and admissible domain, preserves values inside `A..B`, and assigns their initial quality; a value outside `V..G` but inside `A..B` is accepted unchanged as `degraded/accuracy_not_guaranteed`, not clamped, rejected, or counted toward recovery. The aggregator validates only the common type/semantic domain and preserves producer quality. For SPS30, finite non-negative internally consistent mass outputs at or above 1000 ug/m3 and number outputs at or above 3000 1/cm3 use that degraded quality; no undocumented upper limit is invented for typical particle size. Emit a bounded warning when such an episode begins or its affected-channel mask changes, suppress identical contiguous repeats with volatile driver state, and emit again after a return inside the guaranteed interval. | A manufacturer performance table is not necessarily the complete range of values a device can encode or report. Keeping device-specific metrology in the driver prevents the aggregator from rejecting data it cannot interpret and lets evaluators continue using the best available numeric evidence while propagating uncertainty. Hard failures remain non-finite values, negative particulate values, malformed/CRC-invalid transport, and internally inconsistent cumulative bins; only those enter the existing acquisition-error/recovery policy. The SPS30 official driver decodes and returns its floats without clamping, while the datasheet separately specifies measurement ranges and precision bands. This supersedes the range-placement part of `DEC-047` and the SPS30 above-range-rejection part of `DEC-082`; it adds no persistence, history, allocation, or sensor-specific upper-layer branch. |
| DEC-108 | Correct the temporary OLED viewport from 21 to 25 ASCII columns. The pinned U8g2 `u8g2_font_5x7_tr` is a fixed five-pixel-advance font, so 25 complete cells occupy 125 of 128 pixels and 26 would require 130. Keep the metric attention/name positions, expand the right-aligned numeric field from seven to eleven characters, shift its decimal anchor and unit four columns right, and place metric quality in column 25; header health uses the same right edge and the message/marquee viewport expands to 25. Delay `kppm`/`kppb` fallback until the expanded ordinary field overflows. The target adapter verifies the expected five-pixel font metric at initialization. | The original 21-column calculation incorrectly reserved six pixels per glyph. Owner observation exposed visible unused horizontal space, and the pinned font metadata confirms the larger exact capacity. Applying the recovered columns to value width preserves ordinary units for physically observed five-digit sensor excursions, improves message legibility, and preserves every accepted semantic/timing rule with only four additional bytes per row and bounded comparison/formatting work. This supersedes only the row-width, numeric-format, and message-viewport parts of `DEC-106`. |
| DEC-109 | Promote optional 2.4 GHz Wi-Fi, LAN/captive Web, MQTT telemetry, and Open-Meteo from the post-PoC roadmap into the current connected standalone product iteration while preserving complete offline local operation. Local display remains the glance-oriented presentation with only bounded simple controls and diagnostics; Web becomes the complete enabled-configuration, inventory, maintenance, and diagnostic client and duplicates the main current-state view as its first page. Ordinary/expert Web modes are progressive disclosure for one owner authority, not roles. Captive access serves the same complete Web application and services as LAN access so the station remains fully configurable where no external network exists. | The sensor/current-model/configuration ownership boundaries are mature enough that display and Web can evolve as independent clients without blocking each other or moving product logic into presentation. A network-dependent setup path would contradict standalone recovery, while a separate reduced captive implementation would duplicate handlers, validation, authorization, and UI. This supersedes the PoC-only deferral in `DEC-022`, the fixed Web deferral in `DEC-091`/`DEC-093`, and the reduced-captive assumption briefly considered during requirements promotion; Home Assistant, OTA, battery, history, cloud relay, and Internet hosting remain deferred. |
| DEC-110 | Keep `indoor_attention_v1` as an immutable versioned factory evaluator profile and permit one persisted active expert-configured generation to override validated thresholds, bounded windows, dwell/hysteresis/recovery values, factor order, and typed action mappings. The complete profile is one transactional configuration generation with diagnostics and exact restore-to-default. Build-time source priorities, GPIO/bus mappings, compiled features, fixed-capacity bounds, sensor/protocol validation, metric/device-health semantics, canonical units, and non-reliance constraints remain non-configurable engineering invariants. | The Web client is intended to expose every genuine runtime setting, and the owner explicitly includes assessment thresholds. Retaining an immutable factory generation preserves a known safe baseline and deterministic tests; coherent cross-field validation prevents a partially edited profile from becoming active. Separating user policy from hardware/transport invariants avoids turning the Web registry into an unsafe firmware patch mechanism. This supersedes the non-configurable-profile part of `DEC-048`, `DEC-049`, `DEC-050`, and `DEC-089` without changing their factory values or environmental semantics. |
| DEC-111 | Define the maintained network boundary as local access without UPnP/NAT-PMP, dynamic DNS, cloud relay, outbound management tunnel, or public-exposure detection. Public status is read-only and unauthenticated; every mutation and detailed configuration/diagnostic surface requires owner authentication. Network configuration supports DHCP and coherent static IPv4. Explicit SNTP servers outrank DHCP option 42 servers, which outrank `pool.ntp.org`. Secrets are write-only to product clients, never returned/logged/exported, and encrypted at rest with device-specific hardware-protected material in the connected release profile. Captive and LAN access use one locally served lightweight Web UI with shared display/Web semantic design tokens and no CDN; exact framework, authentication/session/transport, PoP/bootstrap, and irreversible ESP32-S3 eFuse/flash/NVS release policy remain explicit pre-implementation decisions. | Deliberate Internet exposure by a DIY owner is outside supported deployment, so unreliable exposure detection and router manipulation add no product value. Local-network placement is still not authorization: configuration and credentials require authentication and bounded input/session handling. ESP-IDF v6.0.2 supports DHCP option 42 SNTP acquisition, locally hosted HTTP/captive examples, protected provisioning, and hardware-backed NVS/flash security, but selecting irreversible eFuse behavior now would compromise development/recovery without an accepted signing/OTA plan. This closes the high-level scope and priority questions while leaving `Q-SEC-001`, `Q-SEC-002`, `Q-NET-001`, `Q-NET-002`, and `Q-WEB-001` deliberately open. |
| DEC-112 | Name the station-owned human-facing `overall_attention` result **Room condition** and its subsystem the indoor-environment attention model. It remains an ordinal explanation over independent particulate, measured-CO2/ventilation, VOC-signal, and comfort domains and shall not be labelled AQI, IAQI, GO IAQS, WHO AQG, a health/safety score, or compliance. Rename human-visible Kconfig menu titles accordingly. Preserve existing `AQI-*` requirement IDs, the C++ `aqi` namespace, `CONFIG_AQI_*` symbols, partition labels, and repository name as stable technical identifiers only; renaming them would create migration and context churn without changing product semantics. Treat every formal named index or guideline comparison as a separate versioned external reference projection. GO IAQS and WHO AQG are auxiliary future references: the project does not change hardware, canonical selection, or Room condition merely to fit them, but may display exact named results later when the selected revision/scope, complete inputs, time bases, rules, verification, and publication terms are accepted. | The reviewed sources do not define one universal indoor AQI. OpenAQ documents substantial cross-jurisdiction AQI differences; US EPA AQI is an outdoor named method with pollutant-specific time bases; EPA indoor guidance is source/pollutant oriented; GO AQS proposes distinct Starter/Ultimate limits and a real-time score with different semantics; WHO publishes pollutant-specific guideline and interim-target values with explicit averaging periods rather than a composite AQI. Rebranding the current short-window mixed-domain evaluator would overstate both health meaning and method compatibility. Separate projections let natural compatibility be useful without allowing an external scheme to distort the explanatory product model or make absent optional reference coverage look like broken station data. Exact adoption remains `Q-REF-001`. |
| DEC-113 | Name the project **Enenra** with the brief **Indoor environment monitoring station**. Apply the `enenra` identity consistently to current C++ namespaces and public include paths, Kconfig/CMake/profile symbols, the mandatory core and host-test targets, firmware image/build identity, and project-owned NVS partition/namespace. Preserve stable `AQI-*` requirement IDs and archived evidence because they are historical requirement identifiers rather than a product-name claim. Do not relabel Room condition as AQI. The owner performs the separate filesystem/repository-directory rename. | A distinct name removes the misleading generic AQI-station identity while keeping the product's assessment semantics honest. One complete migration prevents old and new technical prefixes from becoming competing conventions for future drivers and agents. This supersedes only the technical-name preservation clauses of `DEC-055` and `DEC-112`; their component/log-tag brevity and Room-condition/external-reference boundaries remain. Active initial development does not carry a compatibility alias for the old `aqi_inventory` namespace: an existing bench partition may require project-data reset and deterministic inventory re-enrollment, while the partition offset, size, and inventory schema remain unchanged. |
| DEC-114 | Make `indicator.brightness_level` the first accepted runtime-setting descriptor. It is an ordinary, non-secret, live enum with `off`, `dim`, `normal`, and `bright`; the current bench product profile defaults to `bright`, and `off` is an explicit user choice. The setting applies to the complete indicator-light chain rather than one physical pixel. Each product profile maps semantic levels to directly calibrated physical palettes and animation curves before interpolation; do not represent the user contract as a percentage or multiply an already quantized 8-bit frame. | Four meaningful choices remove false precision and permit later enclosure/diffuser calibration without migrating stored configuration. Merely mapping `0..3` to percentages after projection would preserve the observed low-brightness staircase: the current path first quantizes animation/color and then quantizes again during percentage scaling. Direct level-specific physical values retain one unavoidable WS2812 8-bit quantization and make `bright` exactly the already accepted unscaled bench behavior. This partially resolves `Q-CFG-002`; other setting categories and evaluator override bounds remain open. |
| DEC-115 | Select an owner-controlled minimal connected security profile. Persisted secrets use ESP32-S3 HMAC-based NVS encryption with one unique read-protected eFuse HMAC key; general Flash Encryption, hardware Secure Boot, JTAG/USB/UART restrictions, and firmware confidentiality remain disabled so an owner can inspect, recover, or replace the complete open firmware. The claim is limited to preventing plaintext secret recovery from a passive external-flash dump; firmware running on the controller remains able to use the NVS APIs. Serve the supported local Web UI over HTTP without TLS and record hostile same-LAN observation/modification as an unsupported deployment limitation. Identify captive access as `Enenra-XXXXXX` from the low 24 bits of the public base MAC, and protect each activation with a fresh uniformly random eight-decimal-digit WPA2 passphrase held only in RAM and shown locally. That passphrase is the bootstrap proof of possession; after enrollment, ordinary owner authentication still gates the complete captive Web UI. Future OTA may verify signed updates in software without hardware Secure Boot. | Enenra publishes both source and binaries and explicitly preserves owner authority, so anti-reverse-engineering, anti-owner reflash, and permanent debug lockdown produce disproportionate recovery and maintenance harm. Hardware-backed NVS encryption directly covers the accepted risk: accidental or preparatory raw-flash dumps must not expose passwords in plaintext. One irreversible HMAC key block is narrowly useful without restricting firmware replacement. The public MAC suffix distinguishes nearby devices but cannot authenticate one because Wi-Fi already advertises it and it can be spoofed. An eight-digit decimal code satisfies WPA2's minimum passphrase length and intentionally favors ordinary physical setup over resistance to a motivated local/offline brute-force attacker. This resolves `Q-SEC-001` and the PoP/transport portions of `Q-SEC-002`/`Q-NET-001`; exact owner verifier/session/recovery and AP lifetime/coexistence remain open. It narrows and supersedes the unresolved hardening wording in `DEC-111`. |
| DEC-116 | Select one locally built Preact/TypeScript/Vite Web client with plain project-owned CSS/design tokens and a pinned uPlot component for initial time-series charts. Keep source assets, build configuration, and the dependency lock file authoritative; generate minified/compressed firmware assets reproducibly and use no CDN. The bundled client communicates through one documented private, unversioned HTTP API shared by LAN and captive access. That API has no third-party compatibility/support promise: firmware handlers and the bundled client change and are tested together. Current state uses visible-page `fetch` polling at most once per second with entity validation, no overlapping request, hidden-page suspension, and bounded error backoff; SSE/WebSocket are unnecessary. Owner authorization is per state-changing transaction, not a login: no account name, cookie, token, or server session exists. A settings draft submits the largest coherent bounded dirty set with one password confirmation and one all-or-nothing registry transaction; network-disrupting, password, firmware, maintenance, destructive, and locally confirmed actions remain separate. An unset owner password intentionally leaves mutations open and produces a persistent warning. Read-only surfaces are secret-redacted and may remain public. JSON-only custom-header/origin-checked mutation routes provide cheap anti-forgery protection even before a password is set. | Browser rendering keeps tiles/chart CPU and heap off the MCU; the device owns only compressed assets, bounded HTTP work buffers, serialization, and service calls. Preact/Vite provides a small ordinary Web toolchain, while uPlot already covers bounded time-series lines, gaps, multiple scales, and high/low bands without a broad widget framework. Per-transaction password confirmation matches infrequent owner configuration and avoids recurring session state. Grouping coherent settings prevents the UI from demanding a password per field while preserving the configuration service's atomic generation. Because HTTP deliberately cannot resist a hostile same-LAN observer or replay, custom challenge-response cryptography would add complexity without authenticating served JavaScript; the accepted limitation remains explicit. This resolves `Q-WEB-001` and the session/anti-forgery part of `Q-SEC-002`; exact password verifier parameters, failed-attempt throttling, and locally confirmed owner recovery remain open. It supersedes the session and authenticated-read assumptions in `DEC-111`/`DEC-115` without changing their HTTP/NVS threat boundary. |
| DEC-117 | Original history scope. Current inclusion and capabilities are in `HIST-001` and `HIST-003`. Promote one build-selected volatile trend-history service into the connected iteration. It consumes only complete `StationModel` generations after publication and keeps exactly 288 five-minute buckets covering 24 hours for canonical CO2, PM2.5, PM10, TVOC, temperature, relative humidity, and atmospheric pressure. Each capability retains mean/minimum/maximum, accepted-sample count, and worst accepted quality/reason; repeated publication of the same canonical observation is not another sample, and absent/non-usable input is a gap. Monotonic time owns buckets; trusted wall time only annotates presentation. Fixed project storage including the active accumulator shall remain at or below 36 KiB internal RAM, use no project-owned allocation or PSRAM dependency, overwrite the oldest bucket, create no per-client backlog, and disappear completely on reset. Web and a later display own chart projection through bounded snapshots/private-API streaming; core, evaluators, and acquisition remain independent when the feature is disabled. | A useful graph must survive closing/reopening the Web page, so browser-only samples are insufficient, while raw one-second storage is unnecessary. The fixed profile provides 288 chart points and one-day context at an estimated roughly 34 KiB before implementation evidence, with constant work over seven capabilities per accepted model update. Keeping this service after `StationModel` preserves canonical source selection, quality, and device/presentation separation; keeping it outside core/evaluator retains `EVAL-009`/`STORE-005`. NVS is not used, so flash endurance and the power-loss contract remain unchanged. This supersedes the complete local-history deferral in `DEC-016`, `DEC-018`, `DEC-022`, and `DEC-109`, but not their rejection of unbounded/long-term/persistent history or external long-term storage. |
| DEC-118 | Represent the exact 8–64 UTF-8 bytes of an owner password, without trimming or normalization, as a versioned PBKDF2-HMAC-SHA-256 record with a cryptographically random 16-byte salt, 3,200 iterations, and a 32-byte verifier stored only through release-profile encrypted NVS. Use fixed-capacity request/KDF buffers, explicit zeroization, constant-time comparison, no pepper, and at most one verification in flight outside the station task. Keep one volatile global failure counter: failures 1–2 add no lockout, failure 3 schedules 1 second, failures 4–7 schedule 2/4/8/16 seconds, and failure 8+ schedules 30 seconds; active/busy verification returns `429 Retry-After` without another KDF, and success or five minutes without failure resets the state. Initial creation needs only the new password; replacement needs the current password and a separate atomic transaction. A malformed record fails closed. `DEC-135` removes ordinary remote password removal. Local password-only recovery requires a continuous three-second physical confirmation plus a second explicit confirmation and preserves all non-verifier project state; factory reset also clears it, while builds without local input require project-data erase/reflash. The captive eight-digit WPA2 passphrase remains a distinct volatile AP-association PoP. | ESP-IDF v6.0.2 PSA PBKDF2 measurements on the reference ESP32-S3 at 160 MHz were approximately 252 ms/2,000, 377 ms/3,000, 402 ms/3,200, and 503 ms/4,000 iterations; 10,000, 20,000, 50,000, and 100,000 took approximately 1.26, 2.51, 6.29, and 12.60 seconds, with repeated long calls able to trip the task watchdog. Therefore a generic server work factor is not credible on this MCU. The selected 3,200 iterations gives a deliberate 300–500 ms per-request bound under the already narrow passive-flash-dump threat model, encrypted NVS at rest, and explicit online throttling; it is not claimed to match server password-hashing strength. Recording algorithm and iterations permits deliberate migration after a materially changed CPU/toolchain/crypto backend, at which point target timing must be rechecked. Volatile global state avoids attacker-driven flash wear and unbounded/per-IP memory, while local recovery preserves owner control without a remote backdoor. This closes `Q-SEC-002` without changing the accepted hostile-LAN HTTP limitation or the separate `Q-NET-001` AP-lifecycle question. |
| DEC-119 | Use one minimal captive-AP activation model. Start AP only when no valid station profile exists or a local recovery action explicitly requests it. Give an activation no inactivity or maximum-lifetime timer while it is the available configuration path. Apply a candidate station profile concurrently in AP+STA mode, retain the prior accepted profile until association plus applicable IP configuration succeeds, keep AP and report the reason on failure, and stop AP 120 seconds after success or immediately after a separately confirmed stop. Later loss of an accepted station connection never starts AP automatically. Keep the activation's random passphrase across the ESP32-S3 single-radio channel transition. Bound the AP to two associated clients, the shared LAN/captive HTTP service to six open connections, and state-changing service work to one serialized transaction. | This preserves a reachable configuration surface without an activity-state machine, persistent captive-mode enum, network-reachability probe, or automatic AP policy driven by ordinary outages. The short successful handover exposes the new address before AP removal; local recovery remains available if the LAN cannot actually reach it. Two AP clients support an ordinary phone/laptop handoff, while six shared HTTP connections cover one compact asset/API load without tying memory to interface count. Fixed rejection beyond those limits is cheaper and more predictable than a queue. AP+STA is temporary coexistence on one radio, not a repeater. This closes `Q-NET-001`; DHCP/static validation and reconnect details remain `Q-NET-002`. |
| DEC-120 | Default station addressing to DHCP. Validate a static generation as one unicast host plus prefix 1–30, optional distinct same-subnet gateway, and at most two unicast DNS addresses. Derive `enenra-XXXXXX.local` from the public MAC suffix. Bound explicit SNTP to three endpoints and treat explicit, DHCP option 42, and `pool.ntp.org` as mutually exclusive policy tiers in that order. Reconnect immediately and then after 1/2/4/8/16/30 seconds, retaining 30 seconds thereafter. Reject structurally invalid candidates before radio work, finish explicit platform rejection immediately, and bound an inconclusive trial to 30 seconds; reserve the existing 120 seconds solely for post-success captive handover. | This gives the registry, Web client, target adapter, diagnostics, and host fake one exact policy without adding a network-reachability probe or an unexpected public-NTP fallback after the owner or LAN supplied a server. Fast validation and explicit failure avoid a needless wait; the 30-second bound still permits scan/association/DHCP on an ordinary 2.4 GHz LAN. The accepted profile remains authoritative until the candidate has usable IP configuration. This closes `Q-NET-002`. |
| DEC-121 | Keep exactly one accepted station profile: valid UTF-8 SSID 1–32 bytes, exact valid UTF-8 Personal passphrase 8–63 bytes, and a false-by-default hidden-SSID flag. Negotiate WPA2/WPA3 Personal automatically; do not expose a security selector or support open/WEP/WPA-only/Enterprise, raw PSK, BSSID pinning, or a saved-network list. Empty credentials mean unconfigured, while partial credentials are invalid. Treat the passphrase as write-only while retaining non-secret SSID/hidden/configured projections. | One household station does not need roaming policy, credential ranking, or Enterprise identity/certificate state. One automatic modern Personal profile keeps storage, diagnostics, captive editing, reconnect behavior, and testing bounded. Exact byte limits match the target adapter arrays without silent truncation, while valid UTF-8 preserves deterministic Web/display round trips. This resolves the station credential portion of `Q-CFG-002`; other configuration families remain open. |
| DEC-122 | Put a bounded secret-free network projection on the local system/diagnostics screen. It distinguishes build-disabled, unconfigured/captive, station trial, connected, reconnect/degraded, AP+STA handover, and typed-failure states; where applicable it may show the configured SSID, stable local hostname, current IPv4 address, and a relevant recovery/configuration action. The ordinary status page never reveals station, owner, or captive credentials; the volatile captive passphrase remains confined to the dedicated bootstrap/recovery presentation. | Network reachability and failure are product state a local maintainer must be able to inspect even when Web itself is unreachable. Keeping it on system/diagnostics preserves main-screen focus and progressive disclosure. Reusing the network runtime/diagnostic contract avoids presentation-side connectivity inference, while deferring exact icons/layout/signal-strength treatment prevents an unselected display from becoming an accidental hardware decision. |
| DEC-123 | Make one target-side `ProjectNvsPartition` the sole initialization/deinitialization/erase owner for `enenra_data`; configuration and inventory namespace adapters may open only after it reports ready. Keep the ordinary development profile explicitly plaintext. In the positive protected profile, preflight the build-selected ESP32-S3 key block for populated `HMAC_UP` purpose and hardware read protection, use ESP-IDF's HMAC provider only to derive a transient XTS configuration, secure-initialize only the project partition, zeroize the derived bytes, and fail closed with a typed status on any mismatch/error. Project code shall never generate/write the HMAC key or another eFuse, and factory reset shall erase project data without touching eFuse state. Treat plaintext-to-protected transition as explicit erase/re-enrollment; exact key block and owner-run target provisioning/readout remain `Q-SEC-003`. | ESP-IDF's default NVS-encryption convenience path may generate a missing HMAC key, which would make an irreversible hardware operation an implicit side effect of build/boot. The narrow manual provider path preserves owner control and makes missing/wrong hardware state observable before any namespace opens. One partition owner removes split initialization and erase authority from configuration/inventory adapters. Compile-time protected-profile evidence can therefore proceed safely, while maintained-release credential acceptance and its security claim remain blocked until the explicitly reviewed physical provisioning/readout procedure is accepted and run. `DEC-127` separately permits explicitly plaintext development credentials. |
| DEC-124 | Earlier practice required checking the SDK and registry and recording candidates before infrastructure work. [DEC-244](#engineering-judgment-dec-244) replaced that blanket step with [risk-based assessment](ENGINEERING_BASELINE.md#dependencies-and-reproducibility). | Existing policy audited manufacturer sensor implementations and governed dependencies after selection, but did not force a pre-implementation search for general facilities. The official `json_generator` example demonstrates both sides of the rule: its caller-owned flush buffer is relevant, while its unescaped string emission, non-failing callback, null-terminated input contract, and formatting semantics do not satisfy the current bounded Web serializer without substantial project-owned repair. The process must discover official candidates first without turning reuse into a checkbox or importing a less cohesive dependency. |
| DEC-125 | Keep station time-source selection independent from DHCP option 42. A non-empty bounded explicit SNTP list is the complete selected tier; otherwise use the firmware default `pool.ntp.org`. DHCP remains the default address/DNS mechanism but supplies no time-source policy. | A deterministic owner-visible time policy is simpler to configure and diagnose than accepting LAN-provided time servers with a separate priority/fallback tier. This narrows and supersedes the option-42 portions of `DEC-111` and `DEC-120` without changing DHCP/static addressing, explicit SNTP bounds, RTC synchronization, or monotonic scheduling. |
| DEC-126 | Replace the focused serial-only `system` sampler from `DEC-075` with one fixed-capacity presentation-neutral platform-diagnostics contract. Capture build/reset/uptime, internal heap, PSRAM, and the requesting task's stack high-water mark only when an enabled diagnostics client requests them. Retain scheduler lateness, serialized station-pass wall-time, and the station task's lifetime stack high-water evidence as one allocation-free 30-second accumulator updated at existing station-cycle boundaries and publish only completed volatile windows. The implemented Web client exposes this through a dedicated read-only Diagnostics view; a future selected main display may consume the same contract, while the completed temporary SSD1306 summary is unchanged. | The old DEBUG-only logger duplicated useful state in a human-unfriendly sink and made ordinary diagnostics less capable than development diagnostics. On-demand ESP-IDF capture removes periodic heap sampling, strings, and special `system` builds; the small station-loop accumulator retains the scheduler and station-task evidence that cannot be reconstructed in the Web request task. This does not add a task, timer, allocation, persistent record, sensor/evaluator metric, or CPU-utilization claim. It supersedes `DEC-075`; focused sensor/subsystem DEBUG selection under `DEC-067` remains unchanged. |
| DEC-127 | Keep connected feature composition independent from project-NVS protection selection. The ordinary local-development build uses the complete currently implemented Network, History, Web, sensor, and presentation graph, runs captive or station mode from its stored configuration, and may persist credentials in explicitly reported plaintext project NVS. It shall make no at-rest secret-protection or maintained-release claim. A maintained release/CI/OTA artifact shall use the same product functionality with the positive HMAC-backed storage profile and remains subject to `SEC-003` and `Q-SEC-003`. Development artifacts may be shared as such with the limitation intact. Treat `protected-storage` and `no-sensors` as engineering verification profiles, not additional user-facing product variants. | HMAC-backed NVS protects passive flash dumps; it neither enables nor authenticates Wi-Fi/Web operation. Coupling ordinary connected bring-up to irreversible release provisioning blocks useful target validation and multiplies product profiles without changing runtime behavior. Captive versus station mode is selected from valid stored network configuration, not from another build profile. The explicit plaintext status preserves the accepted threat boundary while allowing local development to exercise real network configuration. This clarifies `DEC-123`; `DEC-130` later makes the connected product graph mandatory without weakening the maintained connected release requirement in `SEC-003`. |
| DEC-128 | Permit an explicitly selected local `network` DEBUG build to emit the current volatile captive-AP passphrase once at activation under the dedicated network tag. Mark the record `sensitive=true`, compile it out of ordinary firmware, and never persist or expose the value through Web/API/diagnostics. | During physical bring-up the normal dedicated local bootstrap display may be absent, unreadable, or under test; a deliberate UART DEBUG profile is an owner-visible diagnostic path and avoids inventing another API or persistent fallback. Confining the exception to compile-time selected DEBUG preserves ordinary secret-free logs and makes accidental release disclosure materially harder. This narrows the absolute no-log wording in `DEC-115` without changing captive WPA2, owner authorization, or the volatile lifetime of the credential. |
| DEC-129 | Remove the HTTP-root use of DHCP option 114 and provide bounded legacy captive-discovery compatibility only while the AP is active: supported IPv4 DNS address queries resolve to the AP, and otherwise unknown HTTP requests redirect to the shared root with a non-empty non-cacheable response. Do not intercept HTTPS; keep direct-address access as the deterministic fallback and describe OS portal presentation as best effort. Adapt the pinned ESP-IDF v6.0.2 captive-portal example to fixed project-owned storage and the existing Web server instead of copying its dynamic task/heap ownership or adding a provisioning framework. | Target observation showed that option 114 alone did not open the phone's portal UI. RFC 8910 requires that option to identify an RFC 8908 CAPPORT API; RFC 8908 requires authenticated HTTPS and `application/captive+json`, so advertising this product's deliberately HTTP-only root was non-conforming and could legitimately be ignored. Espressif's official example confirms that wildcard DNS plus an HTTP redirect is the compatibility path for Android, iOS, and Windows, while also documenting that HTTPS cannot be redirected. This refines `DEC-119` and supersedes the option-114 portion of the existing services without changing WPA2 proof of possession, shared Web handlers, or the no-PKI decision. |
| DEC-130 | Make RGB, history, network, Web, diagnostics, configuration, inventory, and the other current product services one mandatory composition. Retain functional inclusion flags only for sensor-driver families and the temporary OLED adapter; retain HMAC-backed project-NVS protection as an independent security profile. Keep `no-sensors` as engineering evidence for driver/OLED exclusion and driver-derived capacity while compiling the same mandatory product shell. Add one safe repository clean command backed by pinned ESP-IDF `fullclean`. | These services are not supported product variants and are not expected to be disabled. Their switches multiply conditional code, dependency relationships, and profile assertions without representing owner-visible behavior. Driver exclusion remains useful for hardware choice and obsolete-family removal, while the temporary OLED is intentionally replaceable. ESP-IDF already validates and safely removes its CMake build trees, so project code adapts that action rather than implementing recursive deletion. `DEC-187` supersedes the former always-clean full-gate mechanics while retaining this cleanup boundary and mandatory composition. |
| DEC-131 | Make efficient host-tool execution and bounded output repository-wide workflow requirements. Independent work inside one tool shall use its native parallel scheduler by default when results remain deterministic, resource use is reasonable, and no shared mutable state or dependency ordering makes concurrency unsafe; dependent outer stages remain explicitly ordered, and constrained hosts retain a local worker-limit override. Routine successful automation shall emit a compact stage/result/resource summary rather than compiler, test, search, package-manager, or monitor progress. Complete native output shall be opt-in for diagnosis; failures retain the original status plus a bounded visible tail and a complete temporary log when practical. Agents shall aggregate or count broad searches before expanding exact files, IDs, or sections. | Host time and model context are engineering resources. Native Ninja, CTest, and `run-clang-tidy` scheduling reduce latency without adding another task graph, while parallelizing dependency-bearing stages can create races or oversubscription. Successful raw output provides little acceptance evidence yet is repeatedly paid as model input and can trigger context compaction; preserving complete failure evidence avoids trading debuggability for brevity. One orchestration boundary is more reliable than inconsistent child-tool quiet flags. This generalizes the implementation completed by `ENG-CHECK-OUTPUT-01`; it does not suppress target runtime diagnostics or authorize unbounded parallelism. |
| DEC-132 | Earlier context checks enforced word limits, queue labels and periodic review by task count. [DEC-235](#keep-context-size-advisory-dec-235) made size advisory and moved review to relevant events. [DEC-244](#engineering-judgment-dec-244) removed the queue label checks. See [current checks](../CONTRIBUTING.md#context-health-and-recurring-audit). | Bytes/words, links, queue state, and exact repetition are objective and cheap; semantic equivalence, conflicting authority, useful task routing, justified long tables, and the correct archive/split boundary require project understanding. Treating heuristic similarity or a model-specific token estimate as a hard gate would create false positives and metric-driven document damage. Event-based review is more reliable than a calendar interval, while continuous structural checks make those reviews less frequent and prevent known regressions between them. |
| DEC-133 | Support both macOS/BSD and Linux/GNU userlands in repository-owned host tooling while retaining Bash 3.2-compatible syntax. Use Python 3 standard-library facilities where common CLI flags diverge, require portable trailing-`XXXXXX` temporary templates, and reject a bounded list of known OS-specific command forms in the full gate under `DEC-220`. Require the full gate on both host families before release. | Enenra's workflow serves people and heterogeneous coding agents, so a wrapper that only works on its author's workstation is not a maintained workflow. Static checks cheaply prevent known `mktemp`, hashing, path, timestamp, and text-tool regressions, while two-host execution remains necessary because source inspection cannot prove runtime portability. |
| DEC-134 | Make WARN the ordinary firmware log threshold and classify successful periodic sensor, canonical, driver-input, evaluator, and station snapshots as DEBUG. Keep ESP-IDF runtime per-tag level machinery absent from the ordinary image. A separate diagnostic defaults layer raises the compile-time maximum to DEBUG, enables per-tag control only there, and selects one comma-separated project owner set or `all`; unselected project owners and ESP-IDF subsystems remain WARN. | Periodic success records are useful while investigating a pipeline but are not ordinary unattended product output. Compiling them out reduces UART traffic, flash strings/call sites, and captured agent context. WARN/ERROR still expose accuracy caveats and actionable faults without requiring DEBUG. The diagnostic image accepts a modest linked-list/RAM and image-size cost to permit mixed owner sets, while the ordinary image pays none. This refines `DEC-067`, supersedes the ordinary-INFO wording in `DEC-072`, and implements `DIAG-018`. |
| DEC-135 | Split network editing into a Wi-Fi-credential transaction and an IP/time-profile transaction. Credential replacement carries a complete new SSID/passphrase/hidden tuple and preserves the accepted IP/time profile; profile editing carries DHCP/static IPv4, gateway/DNS, and explicit/default SNTP while the device merges its internally held credentials without returning or requiring the station passphrase. Both remain station-owned generation-checked trial/commit/rollback operations when a station profile is configured; an unconfigured profile may be persisted before first association so static-only enrollment remains possible. Ordinary Web supports owner-password creation and replacement only. Removing its verifier is limited to the accepted locally confirmed recovery or complete project-data reset. Present these settings as one primary vertical flow rather than independent desktop columns. | A write-only Wi-Fi passphrase must be supplied only when it is intentionally replaced; forcing the owner to retype it for DNS, static addressing, or NTP is both confusing and unnecessary secret exposure. The device can merge the authoritative secret at its task boundary while preserving rollback and stale-generation checks. Separating the operations also communicates which change replaces network identity and which only changes addressing/time policy. Remote password removal would deliberately reopen every mutation to local clients and adds no routine configuration value when replacement plus owner-controlled recovery already exist. One vertical settings flow preserves reading order across phone and desktop and avoids implying unrelated simultaneous forms. |
| DEC-136 | Permit the same bounded station-candidate trial from active captive access or ordinary LAN operation. Record whether captive access existed before the trial: preserve it through failure and start its 120-second handover after successful commit, but never activate an AP or handover solely because a LAN request changed credentials or the IP/time profile. On LAN-origin failure, restart the previous accepted station configuration. Preserve typed runtime and platform causes in a synchronous start rejection, while explicit association, authentication, IP, and timeout failures remain terminal trial outcomes. | The shared Web routes promised equivalent mutation behavior over captive and LAN, but the first implementation gated `NetworkRuntime::begin_candidate()` on captive availability and therefore returned `runtime_rejected` before testing any LAN-submitted credential. Automatically starting AP would violate the accepted recovery policy. Remembering only the pre-trial captive state reuses one transaction and rollback owner, adds no network profile or persistent state, keeps failures precise, and prevents a LAN change from creating an undocumented provisioning mode. |
| DEC-137 | Keep all MCU, RTC, persisted, and exchanged absolute time in UTC and give one project-owned system time-zone setting to display, Web, weather, and later schedules. The common wall-clock service owns usable/invalid state, source, synchronization result, RTC seeding/writeback, and manual/SNTP updates; consumers do not infer validity from a formatted date. A Geocoding result may suggest an IANA zone, but applying it always requires an explicit configuration transaction. Do not choose the firmware timezone representation yet: first assess pinned ESP-IDF/newlib POSIX `TZ` facilities, official Component Registry candidates, reproducible IANA mapping options, and their bounded flash/RAM/update cost. | UTC removes daylight-saving and offset ambiguity from storage, synchronization, freshness metadata, and provider exchange, while one local policy prevents RTC, weather, and each presentation adapter from diverging. Open-Meteo's IANA identifier cannot be passed blindly to ESP-IDF's POSIX-rule interface, and silently accepting the location's zone would unexpectedly change every clock/schedule surface. Deferring only the mapping preserves an explicit prerequisite task instead of embedding an incomplete timezone database in the weather adapter. This narrows `Q-CFG-002`; the RTC's physical acceptance remains `Q-HW-014`. |
| DEC-138 | Compile one Open-Meteo adapter into the connected product but keep runtime weather disabled by default. Store ordinary editable enabled/location/display-label settings and an expert refresh enum of 15m/30m/1h/3h defaulting to 1h. Let the bundled browser query the official CORS Geocoding API only during location search, without browser geolocation, and prefill editable coordinates/label plus an explicitly accepted optional timezone suggestion; retain manual entry. Firmware alone owns Forecast requests, bounded retry/cache/freshness, and a presentation-neutral snapshot. Request current weather code/temperature/apparent temperature/humidity/precipitation/wind, 24-hour hourly weather code/temperature/precipitation probability and amount, and today's min/max temperature. Use UTC for current/hourly time and the system zone only for the local-calendar meaning of today. Treat provider data resolution as data metadata, not refresh advice. Retry no faster than 1m/5m/15m/30m and honor longer standard server delay hints. Current data is fresh/stale/expired at 0–3h/3–6h/>6h; forecast at 0–24h/24–48h/>48h. | Direct browser Geocoding makes interactive search inexpensive for the MCU and does not create a second runtime weather owner; manual fields keep captive configuration useful without Internet. A fixed request set and enum cadence bound storage, parser surface, API traffic, and UI expectations. Separate global station-network/wall-clock prerequisites from provider DNS/TLS/HTTP/payload failure so a weather outage cannot falsely mark the LAN down. Disabled weather performs no provider work and clears only volatile cache. Stale data remains explicit and expired numbers disappear. Weather stays presentation-only and cannot replace canonical local metrics or enter evaluation without a new decision. This closes the product behavior in `Q-WTHR-001`; `DEC-140` and `DEC-141` later resolve the exact timezone and label representation. `DEC-147` supersedes only Weather ownership of the location fields. |
| DEC-139 | Use only Open-Meteo's free non-commercial hosted profile in the maintained project configuration, with visible provider attribution wherever its data is displayed. A source or development-binary release may contain the adapter while it remains default-disabled and performs no request. Review current terms, attribution, and endpoint policy before public release. Do not claim that selling assembled stations or kits includes permission to use the hosted free endpoint: a commercial distributor must disable/replace it, obtain suitable provider permission/subscription, or self-host a compatible service. Keep this API-use policy separate from project licensing. | Shipping adapter code is not the same act as incorporating Open-Meteo's AGPL server implementation or automatically consuming its hosted service, but enabled access and commercial distribution remain governed by current provider terms rather than this project's intentions. Explicit attribution and a pre-release review handle policy drift without adding a paid key/profile or pretending to give legal advice. This resolves the usage-profile part of `Q-WTHR-001`. |
| DEC-140 | Store one ordinary, non-secret, live `system.time_zone` setting as an exact build-catalogue IANA identifier, bounded to 64 UTF-8 bytes and defaulting to `Etc/UTC`. Generate a deduplicated const IANA-to-POSIX catalogue from a pinned official IANA tzdb release, keep backward-compatible aliases, and apply the resolved POSIX rule through ESP-IDF `TZ` plus `tzset()`. The common local calendar handles the [pinned Cuba exception](audits/TZDATA_DEPENDENCY_PATCH_2026-11-10.md#havana-projection-limit) for both aliases because a recurring rule cannot skip a single rollback. Persist neither the derived rule nor a provider offset. Use official release archives and their SHA-256 values in an explicit update tool rather than compiling `tzcode`, adding a runtime timezone dependency, relying on an unversioned host zone database, or adding a Git submodule. Update civil-time rules only through a deliberate firmware/dependency update. | ESP-IDF supplies the correct SNTP and POSIX application mechanisms but no IANA database. The only matching Registry component has incompatible/reproducibility/error-contract problems. The initial IANA 2026c snapshot produced 597 accepted names and 93 unique future POSIX rules; deduplicated pools plus 16-bit offsets cost about 12.8 KiB const flash, zero persistent RAM, and logarithmic lookup only at boot/explicit configuration. Storing one stable name avoids duplicated stale rules and lets a future location lookup suggest a value without silently changing global civil-time policy. This resolves the timezone representation/default/update part of `Q-CFG-002`; manual synchronization remains an operation contract. |
| DEC-141 | Bound the ordinary, non-secret, live location-label setting to at most 96 bytes of valid UTF-8 with an empty default. Reject control characters and non-empty all-whitespace text. A disabled weather profile may retain an empty or valid label; enabling requires valid coordinates and a non-empty valid label in the same validated transaction. `DEC-147` later moves its ownership/key from `weather.location_label` to `system.location.label` without changing these value bounds. | Ninety-six bytes retain useful multilingual labels such as a city plus region while keeping every configuration snapshot, mutation scratch, and persistent record fixed. Allowing an empty disabled profile supports initial/default configuration and independent location drafting; the enabling cross-check prevents an active provider snapshot with no human-readable location. This resolves the weather-label part of `Q-CFG-002` and admits `WEATHER-OPEN-METEO-01`. |
| DEC-142 | Adopt an access- and ownership-based memory-placement policy. Keep the sensor/bus path, aggregation/evaluation, current `StationModel`, configuration/inventory/NVS transaction state, RTOS control and task stacks, ISR/DMA state, small hot buffers, the bounded significant-event ring, and transient credential handling in internal RAM. Place statically bounded bulk volatile storage in profile-declared PSRAM: first the trend bucket backing store, later the weather forecast/hourly cache and selected-display framebuffers/canvases/decoded-image or glyph caches; retain their hot metadata, transfer descriptors, and DMA/bounce buffers internally. Keep immutable generated Web assets, time-zone catalogues, fonts, and icons const in flash, and durable state only in its owned NVS domain. Do not move cold Web/API copies merely because they are large; require measured internal pressure and an explicit bounded split. A profile-required PSRAM allocation has no silent internal fallback. | PSRAM is capacity-oriented volatile RAM with weaker cache, flash-operation, and DMA guarantees, not a generic home for every infrequently accessed object. The current fixed trend object uses 32,256 bytes for bucket storage while the maintained target's 8 MiB PSRAM is nearly unused, so keeping that bulk array internal no longer improves core portability proportionally. The 32-record significant-event ring is bounded to about 2.1 KiB including metadata; moving it would save little internal RAM while making a useful diagnostic path depend on external memory. Separating trend storage from the history contract preserves host tests and permits a future explicitly measured internal-storage profile. This supersedes only `DEC-117`'s internal-RAM/no-PSRAM placement: its fixed capacity, content, cadence, volatility, and public behavior remain unchanged. N16R8 remains the development/reference profile rather than an accepted minimum product configuration; choose a smaller flash/PSRAM variant only after the final display, weather, Web, MQTT, OTA, and complete-feature resource evidence exists. |
| DEC-143 | Pin the maintained N16R8 profile's Octal PSRAM clock to 80 MHz and exclude 120 MHz. Compare station-loop latency only across equivalent post-start observation windows rather than treating the first 30-second maximum as steady state. | The module datasheet specifies an 80 MHz PSRAM maximum, and pinned ESP-IDF v6.0.2 exposes stable 80 MHz while documenting Octal 120 MHz as experimental and temperature-sensitive. The prior build inherited ESP-IDF's conservative 40 MHz default. External-BSS placement now makes PSRAM/cache behavior relevant to project history and owner-approved ESP-IDF network state, so leaving the maintained profile at half its specified clock has no compensating product benefit. Raising the clock is expected to affect cache-miss latency, not static size; it does not by itself explain or guarantee removal of a one-off startup blocking pass. |
| DEC-144 | Make weather a compact glance-oriented context rather than a comprehensive meteorological dashboard. Request model-current temperature/apparent temperature/humidity/precipitation/weather code, wind speed/direction/gusts, and visibility plus exactly six native-hourly temperature/precipitation-probability/precipitation/weather-code records. Remove the 24-hour and provider-daily projection, and do not request interpolated 15-minute data. Keep sunrise/sunset outside the provider adapter and weather cache; if needed later, derive it locally from coordinates and UTC date. | The physical display is the primary surface and has no useful place for week-scale detail; Web is a secondary mirror/configuration surface rather than a reason to acquire everything the provider offers. For the test location, the regional ICON-EU domain provides roughly 6.5–7 km native hourly output, while 15-minute values outside the much smaller ICON-D2 domain are interpolated and would add false temporal precision. A six-hour native series answers the near-term glance use case with less payload/cache/parser/UI surface. Local astronomical calculation does not depend on weather availability and therefore must not become provider state. This supersedes only the request-set, daily-calendar, and 24-hour portions of `DEC-138`; its configuration, pacing, freshness, ownership, and failure decisions remain intact. |
| DEC-145 | Add model-current dew point to the compact weather snapshot and presentation surfaces. Keep it provider-supplied, volatile, freshness-bound, and presentation-only; it does not become a local canonical metric, derived evaluator metric, or driver input. | Dew point gives a compact, directly interpretable moisture context alongside temperature and humidity without adding another forecast series or local recommendation rule. Using the selected provider field preserves one request/cache owner and avoids making presentation independently derive or retain weather state. |
| DEC-146 | The connection and publication prerequisite added by `DEC-203` applies. Model Enenra as one always-powered MQTT endpoint publishing a bounded versioned JSON projection of each selected complete `StationModel`, not as a sleeping mesh device or a collection of independently timed metric entities. Use `enenra/<device-id>/state` at QoS 0 retained and `enenra/<device-id>/availability` with exact `online`/`offline` payloads at QoS 1 retained. Register retained `offline` as Last Will, publish retained `online` only after a usable session, publish state immediately on connection and at a bounded cadence, coalesce superseded generations, replay no offline samples, expose no commands, and defer Home Assistant Discovery. Keep exact cadence/transition triggers, schema, stable device-ID derivation, and broker transport/trust settings open under the narrowed `Q-MQTT-001`. | A complete snapshot preserves the station's atomic environmental/quality/action semantics and avoids transient combinations assembled from per-metric topics. Retained state gives a newly subscribing client immediate current context, while separate availability and embedded freshness prevent the retained value itself from claiming liveness. QoS 0 is proportionate for replaceable periodic state; low-frequency availability merits QoS 1. This intentionally combines established patterns: Tasmota uses periodic aggregate sensor JSON and a retained LWT, ESPHome commonly uses retained QoS-0 state, and Home Assistant recommends availability while warning that retained state can outlive a failed device. One latest coalesced snapshot matches `ARCH-021` and does not turn MQTT into storage. |
| DEC-147 | Own WGS84 coordinates and the editable human label once as common `system.location.*` configuration, independent of Weather. Weather keeps only enabled/refresh settings, consumes this shared value, and requires a non-empty valid label when enabled. Advance the active-development configuration schema with clean `system_location_*` setting identities and no compatibility migration from the obsolete Weather-owned layout; the development target may explicitly reinitialize project configuration. Keep `system.time_zone` separate and require an explicit choice before adopting a Geocoding suggestion. Keep any later sunrise/sunset calculation local, driven by shared coordinates plus UTC date, and independent of Weather/provider availability. Classify any later ambient-light sensor as a board/system peripheral on local-system I2C1, not an environmental sensor, accepted-inventory member, canonical metric source, or Weather dependency. | Location is physical device context useful to Weather, local solar scheduling, and presentation; making Weather its storage owner would disable or duplicate those consumers. Coordinates do not determine the owner's civil-time policy at borders or by preference, so a lookup may suggest but cannot silently change IANA time zone. Active development has no release compatibility promise and retaining an obsolete owner in stable identifiers/migration code would create lasting accidental complexity. Ambient illuminance governs device behavior rather than the indoor-environment assessment pipeline and belongs to the separate fault/traffic domain already accepted by `HW-016`/`HW-017`. The current Web placement under Device preferences is deliberately provisional and does not freeze the final designer-led Settings layout. |
| DEC-148 | Organize production code by responsibility: hardware-independent domain contracts in `firmware/core/`, narrow multi-owner infrastructure in `firmware/shared/`, mandatory product capabilities in `firmware/services/`, output adapters in `firmware/presentation/`, physical sensor implementations in `firmware/drivers/`, driver-only protocol helpers in `firmware/drivers/common/`, and target composition/adapters in `firmware/main/`. Mirror those ownership groups in host tests. Remove private compatibility-only forwarding headers and do not retain development-data migration paths, legacy aliases, or fallback readers; keep explicit corruption and unsupported-version detection. | The former catch-all component directory hid dependency direction and placed a Sensirion-only CRC/protocol helper beside unrelated product services. Responsibility-based roots make routing and ownership visible without changing ESP-IDF component boundaries or runtime behavior. Private forwarding aliases and obsolete persistence paths add navigation and test branches without current product value. Unsupported-format detection is a safety property, not migration support, and remains necessary so arbitrary bytes are never reinterpreted as current state. |
| DEC-149 | Resolve the current MQTT contract with a 12-lowercase-hex full Wi-Fi-STA-MAC device ID and `enenra-<device-id>` client ID; clean MQTT 3.1.1 session, fixed 60-second keepalive and 10-second reconnect; runtime enabled/host/port/username/write-only-password/cadence settings; plaintext TCP only; exact v1 complete-StationModel JSON; 15/30/60/300-second cadence; and five-second coalescing for Room, metric quality/source, and device health transitions. Numeric-only changes wait for cadence. Use exact official `espressif/mqtt` 1.2.0 behind project configuration/projection/pacing/diagnostic seams. | Full MAC avoids turning the intentionally short human AP/hostname suffix into a collision-prone integration key. Clean session is sufficient because Enenra subscribes to nothing and replays no offline samples. Fixed keepalive/reconnect remove settings with no current user value. A short coalescing window keeps faults responsive without allowing flapping to publish at acquisition cadence. Plaintext matches the accepted local HTTP threat boundary; useful local TLS would require a separately designed custom-CA lifecycle rather than a misleading public-root-only switch. Official ESP-MQTT avoids reimplementing protocol, QoS, Will, reconnect, and network-task behavior while project code retains all product semantics and bounded state ownership. |
| DEC-150 | Superseded by `DEC-153`. The earlier decision proposed a common fixed-capacity source-conditioning stage between producer validation and canonical source selection. | Subsequent review found no demonstrated current source requiring the stage and showed that generic pre-aggregation smoothing would conflate current observation, assessment windows, historical reduction, and presentation stability. The retained row preserves decision history but no longer defines current behavior. |
| DEC-151 | Superseded by `DEC-154`. The earlier decision selected an application-owned active-high GPIO8 input with external pull-down, 100 ms debounce, release wait, and restart. | The owner subsequently selected active-low wiring for consistency with the board's BOOT/RESET controls, and review of pinned ESP-IDF found a complete bootloader-owned factory-reset facility. Retaining a parallel application state machine would duplicate that facility and keep unnecessary runtime reset authority. |
| DEC-152 | Permit persistent sensor-owned state only for explicit, slowly changed fixed configuration that has a concrete product need, such as an accepted installation/integration offset. Store it through the normal project configuration transaction and owned NVS domain; do not periodically persist measurements, filter windows, learned baselines, adaptive algorithm state, maintenance progress, or other automatically changing values. Prefer reapplying a stored project setting at initialization over writing sensor NVM unless a reviewed manufacturer contract requires the latter. This boundary does not by itself enable reference-dependent field calibration or any sensor command: each maintained family still needs an explicit safe allowlist under `Q-MAINT-001`. | Fixed integration parameters are configuration, not environmental history or algorithm checkpoints. Their infrequent user-controlled writes fit the existing transactional persistence model, while continuously changing baselines would create endurance, restore-age, compatibility, and power-fail obligations with little current benefit. Keeping the concrete allowlist open prevents a datasheet command or vendor-library method from silently becoming a product feature. |
| DEC-153 | Do not implement a common project-owned source conditioner in the current iteration. Each newly completed producer-validated physical observation enters aggregation unchanged and is processed at most once; a faster scheduler/readiness loop does not duplicate it. The selected canonical metric remains the latest eligible accepted observation with its original value, evidence time, quality, and provenance. Manufacturer-configured device filtering, evaluator-owned windows/hysteresis, trend-history reduction, and presentation rate limiting remain separate owners and do not feed hidden filtered state back into aggregation or driver inputs. Web current status uses fixed browser-owned sequential polling one second after each successful visible-page request completes, suspends while hidden, resumes immediately when visible, and uses entity validation to avoid replacing or repainting an unchanged generation; this is not a persisted setting. Any later source conditioning requires a new evidence-backed source-specific decision rather than a dormant generic framework. | The maintained sensors produce new observations at approximately one- or multi-second cadence, so a faster station loop is not a higher-rate measurement stream. No observed defect currently justifies added latency, storage, tuning, or another common stage. Generic averaging can attenuate peaks and shift response time; feeding overlapping averages into history can also change sample weighting. Existing PM assessment deliberately owns its five-minute window, transition hysteresis owns category stability, trend history owns non-overlapping reduction, and presentation can remain visually bounded by cadence and formatting without modifying environmental evidence. This is the smallest behaviorally complete design under `ARCH-017` and closes `Q-DATA-007`. |
| DEC-154 | Use the pinned ESP-IDF bootloader factory-reset facility with GPIO8 active low, its internal pull-up enabled during evaluation, and a continuous three-second hold. A momentary switch connects GPIO8 to ground. A confirmed hold erases only `enenra_data`; OTA-data erase remains disabled, and the bootloader continues directly into the selected application and first enrollment. Early release preserves data. Runtime `SystemControl`, Web, and diagnostics have no reset execution authority and may only explain the physical procedure. | GPIO8 is exposed, non-strapping, and unused by maintained peripherals, while GPIO0 is a boot-mode strapping input whose asserted low level selects the ROM download path before project code can run. The official bootloader path executes before corrupt project storage can matter, is watchdog-bounded, works for ordinary and protected NVS because it erases raw partition sectors, and avoids a second application-owned debounce/erase/reboot state machine. A three-second continuous hold is deliberate human confirmation and makes a separate debounce capacitor unnecessary for maintained development wiring. This supersedes `DEC-151` and closes `Q-RESET-001`. |
| DEC-155 | Permit owner-invoked SPS30 manual fan cleaning as the first explicit sensor maintenance operation. Route it to one positively identified instance, require ordinary per-transaction Web authorization plus client confirmation, and allow it only while the driver is operational in Measurement-Mode. Issue command `0x5607` once, exclude acquisition for ten seconds, retain no persistent state, and declare success only after the first new validated frame without restarting the 30-second measurement warm-up. A missing fresh frame at 15 seconds fails the operation and starts ordinary bounded recovery; a command transport failure is reported without blind retry. Cleaning itself creates maintenance rather than recovery/fault presentation and does not alter RGB/OLED output. Keep the manufacturer automatic interval untouched and expose no other SPS30 setting or command. | Sensirion documents a sub-5-ms Measurement-Mode-only start command, ten seconds at maximum fan speed, and no measurement updates during cleaning. The operation neither calibrates nor writes NVM and is useful for owner service, but it temporarily interrupts acquisition and therefore needs explicit lifecycle, authorization, progress, and recovery semantics. Reusing the driver scheduler, significant-event ring, owner verifier, and Diagnostics surface yields the complete operation without another task, queue, persistence domain, or generic command framework. Waiting for a new validated frame verifies that useful service resumed; avoiding blind retry handles an ambiguous transport outcome without accidentally restarting the cleaning cycle. This narrows `Q-MAINT-001` for SPS30 and supersedes the manual-cleaning deferral in `DEC-088` while leaving every other family/operation unresolved. |
| DEC-156 | Represent evaluator customization as one fixed-size expert/non-secret/live structured setting derived from immutable `indoor_attention_v1`, with no more than one active persisted generation. Validate the whole object coherently: finite canonical-domain thresholds in strict order; recovery margins that cannot invert an adjacent band; PM window of exactly 60, 180, or 300 one-second buckets within the unchanged 300-bucket backing capacity; 0..3600-second worsening/recovery dwell; one complete permutation of all eight factors; and for each factor only `none` or its factory-compatible registered action. Apply and exact-factory restore live through the existing configuration transaction, clearing evaluator windows/candidates but neither canonical measurements nor device state. Inventory-derived domain enablement remains separate and is never user-configurable. Persist only the profile, while diagnostic output identifies factory profile/version, active configuration generation, and modified/default state. | One structured value gives validation, commit, rollback, and restore the same atomic boundary visible to the owner instead of allowing partially updated bands. Reusing the fixed 300-bucket arrays lets shorter windows change live without another capacity, target profile, reboot path, or dynamic allocation. Semantic action allowlists preserve ventilation caveats and prevent nonsensical mappings while still allowing a recommendation to be disabled. Clearing transient evaluator state is necessary because old windows and dwell candidates were computed under a different profile; persisting them would violate `EVAL-013`. This resolves `Q-CFG-005` and corrects `DEC-050`'s premature historical claim that the still-undefined override contract was already closed. |
| DEC-157 | Make manual wall-clock synchronization a separate non-persistent system operation. Settings shows shared system time and offers one “Synchronize from this browser” action; the browser submits its current UTC Unix time within years 2000..2199 through ordinary per-transaction owner authorization. The station task invokes the common wall-clock service through the existing platform seam, publishes a separate secret-free operation result, and writes no NVS. A later new SNTP success supersedes `manual`; an already-consumed SNTP status must not be replayed after the manual operation. Do not add a free-form calendar editor. When a future accepted RTC exists, MCU-clock success followed by RTC write/clear/readback failure shall keep current-boot time usable as `valid/manual` and return `system_updated_rtc_failed` while RTC health remains separate. | Browser UTC avoids local-zone and daylight-saving input ambiguity, while the configured IANA zone remains presentation policy. A dedicated operation reflects an immediate side effect and failure result more accurately than persisted configuration. The broad Brookesia SNTP and schedule components duplicate Enenra's existing network/time ownership; pinned ESP-IDF already provides the required POSIX `settimeofday()` facility. Preserving usable MCU time on a later RTC failure gives the owner immediate recovery without hiding the failed peripheral or claiming persistent validity after another reset. This resolves the manual-time portion of `Q-CFG-002`; final display brightness/night settings remain open. |
| DEC-158 | Bound a continuous sequence of CRC-valid ready=false responses per sensor operating profile rather than treating transport communication as unlimited acquisition progress. SCD4x permits 15 seconds since mode start or the last accepted frame, SCD30 permits six seconds, and SPS30 permits 15 seconds; the inclusive boundary remains normal. Each later miss is a `timeout` acquisition failure whose lifecycle diagnostic retains `readiness` context, and the existing three-consecutive-error policy starts device-specific recovery. Accepted frames reset the progress origin. SGP30 and BME280/BMP280 need no analogous counter because their maintained acquisition paths issue a bounded command/read sequence rather than repeat an independently readable ready=false state. | A focused SCD41 target run accepted its last frame at 12 seconds, then remained `operational` with `last_error=ok` and zero consecutive errors for more than 12 minutes while no further frame arrived. Manufacturer ready flags describe whether a frame is currently available, not a product liveness guarantee; the official examples may wait indefinitely because they do not own Enenra's stale/fault contract. The selected bounds align with each source freshness/production cadence, while SPS30's 15-second allowance includes its documented ten-second automatic cleaning and the already accepted manual-cleaning deadline. Per-driver constants preserve device timing instead of introducing a false global timeout abstraction. |
| DEC-159 | Keep driver-input source selection, eligibility, coalescing, and minimum dispatch pacing in `DriverInputGraph`, but make each consuming driver own idempotence in its encoded device-command domain. SCD4x and SCD30 compare rounded whole-hPa words; SGP30 compares unsigned 8.8 absolute-humidity words. An equal word is successful `unchanged`, performs no bus write, and does not advance last physical application evidence; reinitialization invalidates the comparison. Use the manufacturer's documented in-band SCD30 pressure update only for changed words. Do not stop/restart continuous measurement for ordinary pressure changes; if target evidence still rejects the in-band path, evaluate an infrequent scheduled refresh before any disruptive sequence. Increase SGP30 source freshness from three to four seconds while retaining its three-second humidity-input age. | Comparing canonical floats in common orchestration would leak device quantization into the graph and still issue redundant commands for values that round identically. Per-driver comparison costs one word and flag and keeps safe command sequencing cohesive. The official SCD30 implementation documents that issuing start-continuous-measurement while already running updates ambient pressure, so stop/restart would add avoidable gaps and a 120-second product warm-up. The former three-second SGP30 freshness boundary expired roughly 60 ms before a successful third command/read attempt after two tolerated misses; four seconds covers that complete attempt while the third failure still enters recovery and subsequently ages the metric normally. |
| DEC-160 | Treat source freshness, acquisition cadence/command completion, tolerated consecutive errors, and recovery timing as one reviewed per-driver profile without deriving one value blindly from another. When freshness is intended to bridge tolerated transient failures, it must exceed the complete recoverable miss window including command completion and scheduler slack. Independently retain a saturating boot-lifetime acquisition-error count and the last typed acquisition cause/time in common lifecycle diagnostics; successful communication clears current consecutive state but not that volatile evidence. | SGP30's previous exact three-second freshness and three-attempt boundary caused a 60-ms canonical-source unavailable/selected flap after two misses followed by a successful third read. Merely looking at the current `last_error` after recovery lost the cause and made long-run diagnosis depend on serial capture. Four-second SGP30 freshness fixes the demonstrated boundary, while the common two-word diagnostic extension makes equivalent incidents attributable across all maintained drivers without persistence, per-error history, allocation, or another queue. |
| DEC-161 | Keep derived-metric orchestration in the generic core `IEvaluator`/`EvaluatorPipeline` contracts, but move the concrete absolute-humidity formula into `firmware/evaluators/absolute_humidity` under the `enenra::evaluation` namespace. Name its stable producer `absolute_humidity_magnus_v1`, compile/register it only when the enabled graph has the current SGP30 consumer, and keep SGP30's unsigned 8.8 conversion in the driver. | Absolute humidity is neither a physical sensor nor Sensirion-owned data: it is a vendor-neutral metric derived from canonical T/RH and may later feed another consumer. Leaving its concrete class in core and naming the producer after the current device conflated algorithm, orchestration, and wire ownership. A separate stateless evaluator leaf preserves the existing interface and provenance, removes the source from no-SGP30 builds, adds no task/allocation, and names the coefficient set rather than the consumer. This supersedes only the placement and producer-ID wording of `DEC-070`; the accepted formula and SGP30 compensation behavior remain unchanged. |
| DEC-162 | Add the exact compiler-provided `esp_app_desc_t` date/time strings to bounded firmware diagnostics without parsing a timezone or granting them wall-clock authority. In the bundled Web UI, give acquisition evidence dedicated responsive records and combine each driver input's typed `last_application` with retained `last_applied_ms`: distinguish never applied, physically applied, and previously applied/currently unchanged. | The driver-input and responsive-record decisions remain current. `DEC-186` supersedes only the compiler-label build timestamp after target evidence showed it could remain stale across an incremental relink. |
| DEC-163 | Make every concrete driver advance its existing non-blocking next-command deadline after a physical runtime-input write by the manufacturer's command-completion duration. The maintained values are 10 ms for SGP30 absolute humidity, 1 ms for SCD4x pressure, and the already implemented 10 ms for SCD30 pressure; an encoded-value `unchanged` no-op adds no delay. Extend the fixed common transport/error value with the attempted `probe`, `write`, `read`, or `write_read` operation and expose it through common logs, Diagnostics, events, maintenance, and MQTT without changing portable retry policy. | The pinned official Sensirion implementation waits 10 ms after `sgp30_set_absolute_humidity`. Enenra previously retained the physical application but could leave a measurement deadline only a few milliseconds later, so the subsequent command could receive the observed `ESP_ERR_INVALID_RESPONSE` NACK while the device was still busy. The same audit found a missing official 1 ms exclusion in SCD4x and confirmed SCD30 already enforced 10 ms. Reusing each driver's deadline preserves allocation-free scheduling and adds no field or task. Both `IoResult` and `OperationError` remain at most eight bytes; the I/O operation turns an opaque transaction NACK into command-versus-response evidence without retaining an event history or exposing ESP-IDF types. |
| DEC-164 | Retain the existing Preact/TypeScript/Vite client and uPlot chart boundary, but replace repeated project styling, after the shared-token task, with pinned build-time Tailwind CSS and pinned DaisyUI CSS. Tailwind scans only checked-in Web sources and contributes no browser runtime. DaisyUI uses `themes: false`, the visible `d-` prefix, and the implemented component-family ceiling `alert`, `badge`, `button`, `card`, `checkbox`, `fieldset`, `input`, `list`, `select`, `stat`, `status`, `tab`, and `textarea`; a family is removed when unused and additions require a concrete use. One project-owned human-readable token source generates the Daisy theme/CSS variables and future display C/C++ constants. Prefer direct stock components and layout utilities; introduce a project component only for data semantics, repeated behavior, accessibility, or formatting, never merely to rename Daisy classes. API/domain states map explicitly through one bounded presentation-tone vocabulary and never construct Tailwind utility names dynamically. Do not adopt Svelte/SvelteKit, the Arduino/PlatformIO ESP32-sveltekit backend, built-in DaisyUI themes, a runtime CSS service/CDN, or a custom cross-platform widget framework. | The former Web source had 27,247 bytes of project CSS and embedded 5,417 gzip bytes. The implemented exact Tailwind CSS/`@tailwindcss/vite` 4.3.3 and DaisyUI 5.7.28 pipeline reduces project CSS to 1,616 bytes and retains only families used by real markup; `textarea` is required by the two multiline DNS/SNTP fields, while unused `label`, `loading`, `table`, and `toggle` families were removed. The complete deterministic Web asset is 72,852 bytes, 7,439 bytes above the preceding shared-token build, with no new browser JavaScript, MCU state, task, request, or runtime styling service. The source palette shrank from 40 to 14 colors after legacy-only shades were removed. Responsive synthetic Chromium checks cover all three surfaces and ordinary/expert Settings at 390 and 1,280 px; physical-target LAN checks repeat the width/background assertions, while captive-browser acceptance remains connected-product evidence. This small static cost is proportionate to eliminating per-module form/panel/result CSS and giving people and agents one documented component grammar. Exact pins, the bounded source scan, family ceiling, retained MIT texts, deterministic double build, required base component classes and prohibition on combining Daisy list-row grid ownership with custom grid columns are repository-tested. Optional upstream authoring skills are neither repository/build dependencies nor product authority. This supersedes only `DEC-116`'s plain-project-CSS selection; its Preact/Vite/uPlot, local-asset, API, polling, authorization, and transaction decisions remain unchanged. |
| DEC-165 | Increase the maintained BME280/BMP280 forced-conversion deadline from 10 to 12 scheduler milliseconds and map the documented raw unavailable sentinel to common `not_ready`/measurement evidence while retaining it as an acquisition failure. Do not silently retry the frame or add a status-register transaction to every one-second acquisition. | Bosch's official calculation gives 9.3 ms for the selected x1/x1/x1 conversion, while Enenra's millisecond timestamp truncation allowed an apparent 10 ms deadline to be reached after only about 9 ms of physical time. The unchanged 24.034-hour image accumulated 50 BME280 `invalid_measurement` results after zero at 12 h 6 min, including bounded recovery episodes. Twelve scheduler milliseconds guarantee at least 11 ms with margin and add no recurring bus/CPU work. Separating sentinel evidence keeps a future physical or configuration defect observable if errors persist; the pre-fix aggregate status cannot prove timing was the cause. |
| DEC-166 | Move canonical-source preference out of every concrete driver descriptor into one ordered compile-time product-composition catalogue. Author order separately per capability; represent equal preference only as an explicit equivalent tier for alternatives that cannot coexist; resolve the enabled table once to compact private ordinals for the existing fixed-capacity aggregator. Do not persist, publish, configure, or assign stable numeric ranks. | Preference is a product choice, while a driver should describe only source facts. One table makes every metric's order reviewable and lets a future source be inserted without allocating gaps or editing unrelated drivers. Compile-time structural validation, focused full/subset catalogue tests, runtime missing-mapping rejection, and duplicate-rank rejection for coexisting instances prevent registration/discovery order from becoming an implicit tie-breaker. The steady-state aggregator still compares one stored `uint16_t` and adds no lookup, allocation, task, or persistence. This supersedes the driver/numeric ownership in `DEC-009`, `DEC-044`, `DEC-046`, and `DEC-104` without changing the accepted source order, eligibility, immediate fallback/failback, or no-fusion policy. |
| DEC-167 | Schedule an SGP30 `measure_iaq` response no earlier than 16 whole scheduler milliseconds after the timestamp captured before its command write. Retain the one-second command cadence and existing typed read-NACK/lifecycle behavior without a blind retry. | Sensirion specifies a 12 ms maximum measurement duration and its official blocking implementation sleeps 12,000 us after the command write returns. Enenra instead timestamps before the write and truncates microseconds to milliseconds; an exact 12 ms deadline can therefore read early. The maintained configuration permits a 10 kHz minimum bus speed, so 16 ms covers the 12 ms device maximum, up to 3 ms for the two-byte command transaction, and up to 1 ms timestamp truncation. The corrected runtime-input image still accumulated nine recovered response-read NACKs in about 56 minutes, while humidity application remained successful; this disproves the earlier humidity-window explanation for the residual errors and motivates the isolated guard. |
| DEC-168 | Exclude owner/service forced or field calibration and any calibration wizard from the maintained Enenra product. In particular, SCD30/SCD4x FRC shall not be exposed, and outdoor placement shall not be treated as proof of a known CO2 reference. Retain only read-only calibration/ASC diagnostics and a separately reviewed fixed per-family ASC policy. | Enenra is a non-metrological home/DIY station. Without a controlled reference or trusted reference instrument, a convenient wizard would turn an uncertain outdoor assumption into a persistent sensor correction and could silently reduce accuracy. This strengthens the iteration-limited exclusion in `DEC-084`; reopening FRC requires a new explicit product decision and complete reference, validation, failure, and recovery evidence rather than a generic maintenance control. |
| DEC-169 | Read SPS30's CRC-protected Device Status Register without clearing it every 60 seconds in Measurement-Mode as well as once when recovery begins. [DEC-247](#sps30-status-at-warm-up-dec-247) updates the first check. Keep a failed background status transaction outside acquisition counting, lifecycle, metrics, and recovery; emit only the first failure in a contiguous background episode and only a newly observed, changed, or post-clear recurring known fault mask. Publish the existing generic device-status snapshot for every station device, with unsupported drivers explicitly reporting `supported=false`. Do not add background self-tests or status traffic to SCD30, SCD4x, SGP30, or BME280/BMP280: their reviewed interfaces either expose no independent hardware-fault register, expose only ordinary acquisition/readiness state, or require a disruptive test. | An overnight incident produced CRC-valid but extreme SPS30 measurements before repeated SCD30 readiness stalls. Because accuracy-band excursions correctly remain accepted observations, the former recovery-only status read never captured SPS30's manufacturer-defined `SPEED`, `FAN`, or `LASER` evidence. One two-word command and six-byte response per minute is bounded and materially improves attribution without changing measurement semantics or adding a task, allocation, persistence, blind retry, or value heuristic. A common supported/unsupported projection keeps presentation and evidence tooling driver-independent; model-specific commands remain owned by each audited driver. |
| DEC-170 | Promote SHT40, SHT41, SHT43, and SHT45 through one project-owned family-level SHT4x driver. Positively identify only the family and complete 32-bit serial through the CRC-protected manufacturer command; report `model=SHT4x` and family-level source IDs because the protocol exposes no product ID and the serial has no documented variant encoding. Use allocation-free high-precision single-shot acquisition every two seconds, manufacturer conversion/cropping, five-second freshness, the common three-error recovery policy with device-specific soft reset and serial revalidation, no heater/input/maintenance/persistence, and one product-composition preference ahead of BME280 for temperature and humidity. | The supported variants share the maintained protocol, capabilities, source domain, and product position; their stated accuracy-class differences do not affect runtime quality or selection, so variant configuration would add false precision and unnecessary state. The connected module remains owner-reported as SHT45 physical hardware without turning that label into electronic evidence. Pinned ESP-IDF v6.0.2 and official Espressif registry sources contain no matching driver. Sensirion's official `embedded-i2c-sht4x` revision `1b6d7148a704618ff5fdedf3b13247f5cdc3f5e5` is the strongest implementation reference, while the current manufacturer datasheet additionally includes SHT43 in the same command family. The official blocking global HAL/buffer/address model does not fit Enenra's per-instance fixed-storage lifecycle, error, host-test, and exclusion contracts; the project adapts only its audited commands, CRC, conversion, and timing behind the existing seam. Automatic heater use would distort the selected quantity and has no accepted product need. |
| DEC-171 | Promote SGP40/SGP41 as one fixed-storage SGP4x family using the official pinned Sensirion Gas Index Algorithm. Publish VOC Index and, only on SGP41, NOx Index as distinct 1-500 index capabilities, never ppb. Keep lifecycle initializing only through conditioning/blackout; subsequently retain independent 1.5-hour VOC and six-hour NOx accuracy caveats without marking hardware failed. Schedule raw measurements on one absolute monotonic one-second phase: response completion cannot re-anchor the next sample, and a complete overrun skips expired slots without a catch-up burst. Use paired current canonical T/RH in measurement commands or both manufacturer defaults, with truthful staged-versus-physical application evidence. Prefer current VOC Index over tVOC in Room condition; retain tVOC fallback and separate NOx assessment. | The manufacturer event-control bands (VOC 150/250/400, NOx 20/150/300) are accepted product response anchors, not health/AQI/GO IAQS classifications. SGP30, SGP40/41, and coexistence remain supported by one compiled firmware without double counting. Sensirion's recursive estimator requires a constant configured sampling interval; absolute-deadline scheduling provides the no-accumulated-drift semantics of FreeRTOS `xTaskDelayUntil()` without violating `SGP4X-006` by adding a private driver task. One missed sample does not reset learning, is not replayed, and does not inject zero; full recovery does reset learning. State persistence remains excluded by DEC-087. Q-SGP4X-001 is resolved: nominal nine-second conditioning reserves margin below the ten-second maximum; late servicing or a failed transition attempts immediate local heater-off before recovery, without claiming a hardware deadline guarantee. Protocol-only manufacturer HAL adaptation and the exact dependency revision/fitness review are recorded in firmware/drivers/sgp4x/README.md. |
| DEC-172 | Preserve 24 hours of five-minute volatile history when adding VOC/NOx Index. Increase the nine-metric ring from 31.5 to 40.5 KiB and its complete construction guard from 36 to 48 KiB. Retain static PSRAM ownership, existing quality/gap semantics, and no measurement writes to flash. | Owner accepted the additional 9 KiB rather than shortening retention; the guard includes headroom for fixed hot metadata. Implements `HIST-003`, `HIST-005`, `TEST-028`, and `SGP4X-008`. |
| DEC-173 | Extend Room condition with current VOC Index before tVOC fallback and an independent topology-enabled NOx condition. Equal-level order is PM2.5, PM10, CO2, NOx Index, VOC Index, tVOC, then existing comfort factors. VOC uses the existing source-reduction action; NOx advises reducing combustion sources and ventilating if outdoor conditions allow. Extend the existing expert profile with index bands and recovery margins; retain common 30/120-second factory dwell and zero additional index recovery offset by default. Reset VOC transition state when changing between index and concentration so unrelated units never inherit a candidate. | Owner accepted Q-SGP4X-002. Use existing evaluator, codec, and Web controls, not a new framework or persistence stream. A missing optional source is not double-counted or converted into an environmental alarm. Factory generation changes without legacy migration during development. |
| DEC-176 | Expert profile checkboxes control factor participation, not recommendation-only muting. `none` in the compact fixed action table excludes both assessment and advice; the only other valid value includes the factor with its factory-compatible action. Exclusions never hide canonical measurements, history, compensation, or hardware health. Open-Meteo hourly data uses an explicit six-point UTC range beginning at the next whole hour after refresh start. | Prevent contradictory `FAIR` plus `No action needed`, preserve independent high/low and PM/VOC fallback semantics, avoid duplicate enablement storage, and keep weather tiles stable and future-facing between refreshes. |
| DEC-177 | Keep profile identity/modification/exclusion metadata available through diagnostics and configuration, but do not announce a custom profile on Web Status. Omit the recommendation panel when the available assessment has action `none`; retain real advice, loading/unavailable feedback, and independent system-health warnings. | Owner-requested reduction of Status-page noise. This supersedes only `DEC-176`'s disclosure placement, not factor participation, API data, assessment, or hardware-health behavior. |
| DEC-178 | Allow only explicit expert CO2 ASC/FRC and SCD4x full sensor reset under `MAINT-012`, preserving sensor-owned settings and using fake-only mutation validation. | Readback, persistence, and rollback differ by manufacturer; the detail below supersedes `DEC-168` for this narrow surface without adding periodic NVS writes or a calibration backup framework. |

### Removable-storage power-fault isolation (`DEC-183`)

The owner accepts a current-limited, hardware-default-off high-side power boundary for the selected display/removable-
storage domain. The Waveshare 29318 module shares its internal 3.3 V rail with the card slot and exposes no separate
card supply, so the final carrier may switch the whole module: loss of local presentation is preferable to a card fault
browning out acquisition, networking, RTC, or the MCU. Hardware-inactive chip selects and non-driving MCU pins prevent
back-power before the rail is valid. Exact switch/eFuse, limit, capacitance, discharge, and fault/PG wiring remain
`Q-HW-015` until valid-card startup and peak current are measured. A legacy card that failed low-level initialization,
heated, and disturbed the display is incident evidence for isolation, not a load-limit specification or reusable fault
fixture. A second valid card completed read-only SDSPI initialization and sector-zero access on the same wiring.

### Final-display UI toolchain (`DEC-184`)

The owner selects the positively verified Waveshare 29318 in portrait 320 by 480 orientation as the maintained local
display/input target and selects pinned LVGL 9 behind project display/input/screen-model boundaries. Target integration
uses the official `espressif/esp_lvgl_port` with the already verified ST7796S and FT6336U adapters. An exact-resolution
SDL simulator compiles the same screen/component sources and is the ordinary fast layout and input workbench; physical
`TEST-026` acceptance remains mandatory. This supersedes the former unselected-hardware/runtime statements in
`HW-020`, `HW-023`, and the engineering baseline without accepting the failed renderer experiment as evidence.

The UI uses stock LVGL widgets, layout, style, and event facilities plus a small Enenra semantic composition set such
as status, metric, chart, navigation, and hardware-alert components. It does not create a custom widget/event framework
or a browser runtime on the MCU. Existing human-readable design tokens and source assets generate both Web and display
constants/assets reproducibly; opaque hand-maintained binary arrays are not authoritative source. EEZ Studio may be
evaluated as an optional authoring aid, but its availability cannot be required for ordinary builds and generated code
receives the same review as handwritten code. LVGL Pro Editor is rejected as the maintained baseline because its
commercial-use and free-CLI limits do not fit an open reproducible workflow.

The first build tested the same LVGL widget tree in a landscape bring-up fixture and on the
physical target. The maintained portrait runtime uses two 320 by 20 RGB565 DMA-capable PSRAM buffers (25,600 payload bytes), places LVGL's 65,536-byte
built-in allocator pool in external BSS, and initially retained 2,368 of 6,144 GUI-task stack bytes after repeated input.
Current sizing follows the [runtime stack measurement](WORK_HISTORY.md#runtime-stack-and-heap). The
first observed partial flush took 569 us at the deliberately conservative 20 MHz SPI clock. The maintained adapter
then adopted the exact Waveshare mode-3/vendor-init sequence, removed the redundant panel and touch transforms, and
passed direct four-corner touch plus physical rendering at the separately introduced 40 MHz module-reference clock.
The ordinary image is
1,695,904 bytes, 265,712 bytes above the pre-LVGL ordinary image and within `NFR-008`. This resolves only Slice 1 staging;
`Q-HW-002` remains open for product-page caches/assets and final connected reserve evidence. Exact layout, palette,
typography, icons, brightness defaults, and screen-off behavior remain `Q-UI-001`, `Q-UI-003`, and `Q-UI-006` rather
than becoming accidental consequences of the runtime choice.

### Primary display summary projection (`DEC-185`)

The owner selects portrait 320 by 480 for the primary local screen and removes persistent Enenra/station branding from
its space-constrained summary. The summary uses four semantic groups rather than listing every canonical metric: CO2
with honestly labelled eCO2 fallback; paired PM2.5/PM10; preferred VOC Index with honestly labelled tVOC fallback and
independent NOx Index; and paired temperature/relative humidity comfort. Independent future pollutants remain explicit
group members or receive their own product decision; they are not silently made alternatives merely to fit the screen.
Normal `GOOD`/`LIVE`, absent action, and healthy hardware are omitted while adverse evaluator state, data caveats, age,
and persistent hardware fault remain visible.

One allocation-free selector owns these presentation alternatives for reuse by local display and later Web summary
work. It selects only among complete canonical `StationModel` values and never changes aggregation priority or source
provenance. The physical display receives a latest-only fixed view through a depth-one queue. Background trends reuse
at most the latest 36 existing five-minute history buckets (three hours); unsupported alternatives such as current
eCO2 simply have no graph. Fixed per-capability presentation ranges normalize the sparklines, gaps remain gaps, and
degraded bucket evidence changes trend tone without reclassifying Room condition. No second ring, flash write, raw
sensor access, or display-owned threshold evaluation is introduced. Exact artwork and later detail/diagnostic pages
remain under `Q-UI-001`/`Q-UI-003`.

### First Bosch raw-unavailable evidence (`DEC-188`)

The soldered sensor bus removed the other observed read faults but did not eliminate BME280 raw-unavailable
sentinels. Their source cannot be inferred from the current common `not_ready` error, because the driver does not
retain which raw field was unavailable or the sensor's configuration at that moment. Retain exactly the first such
event per Bosch driver instance in fixed volatile state: raw P/T/H, sentinel mask, elapsed trigger-to-read time,
and one best-effort `0xF2`--`0xF4` register read. Publish it through the existing station/Web diagnostics path,
without a new endpoint, ongoing polling, flash writes, or an automatic measurement-policy change. A diagnostic
read failure never supersedes the original acquisition error. This is evidence collection, not a claim that the
sensor or its local power is defective. Bosch SensorAPI 3.5.1 remains the register-semantics reference.

The first spontaneous capture showed temperature sentinel `0x80000` after 18 ms with x1 temperature
oversampling still configured. Six acquisition failures in the same boot exposed the first-only latch's
limitation: later signatures could not be compared. Expand it under `BOSCH-007` to first/latest detailed
captures, a compact last-eight ring and field counters. On faults only, repeat the complete raw burst
after a best-effort status/configuration read, retaining both transfer outcomes and the previous good
frame. This is diagnostic evidence only: a successful repeat cannot mask the original acquisition
failure, and normal sampling or recovery timing is unchanged. Keep fixed volatile storage; do not infer
power, I2C, or sensor failure from a single post-read register snapshot.

A later external-power run produced 49 temperature-only sentinels after more than 32 hours. Both retained
pre-fault raw temperatures sat directly below `0x80000`; matching immediate rereads and enabled x1
oversampling did not explain whether the next completed conversion crossed the value or the sensor
actually skipped temperature. Retain eight timestamped accepted raw bursts before and after each of the
first/latest fault captures, including the first accepted result after any recovery. A small fixed
fault-centered window is more useful here than a continuously written multi-day PSRAM log: it preserves
the decisive transition and costs under one KiB of driver-owned trace plus a small staging ring, with
no new bus traffic on successful acquisition. The present fault remains `not_ready` until evidence
supports a measurement-policy decision; neither the repeat nor a later success retroactively validates it.

### SFA40 observation before formaldehyde assessment (`DEC-189`)

The physically connected SFA40 replaces SGP30 in the current assembled test profile but does not remove
SGP30 support from the default firmware. Promote one SFA4x-family component with only positively supported
SFA40 behavior: a CRC-protected serial identity, autonomous continuous HCHO acquisition, the device's native
ready/within-specification bits, and an independent canonical `formaldehyde` ppb metric. Its local RH and
temperature are for internal device compensation, not interchangeable ambient sources. The output's
0–2000 ppb technical domain contains the narrower 0–200 ppb accuracy interval; observations outside
that interval remain usable with `accuracy_not_guaranteed` rather than becoming sensor failures. The
first-minute not-ready zero is never published. No HCHO threshold, Room-condition contribution, VOC
substitution, self-test maintenance or calibration operation is inferred merely from adding hardware.
The existing volatile 24-hour history includes HCHO for observation, increasing fixed PSRAM ring storage
from 40.5 to 45 KiB while retaining the 48 KiB construction guard and no flash measurement writes.
The owner's next observation run covers this new source and the already instrumented BME280; it does
not establish assembled-station accuracy or resolve the Bosch root cause.

### Web history choices follow observed data (`DEC-190`)

The fixed connected history schema describes supported capabilities, not which sensors are installed or
which measurements exist in the current assembly. Keep all ten columns and explicit gaps in the route,
but offer a Web trend only when its capability has a usable current canonical value or at least one real
aggregate in the retained window. A temporarily lost source may still have a useful historical graph;
label its missing current reading instead of hiding the series once the station model is ready. A
current-only series waits visibly for its first aggregate; a never-observed capability contributes no
empty choice. Store the selected capability ID in the browser, not its column position, and choose
another offered series if it disappears. This changes presentation only, not history storage, source
priority, aggregation, or the public API.

### Runtime evidence corrections (`DEC-191`)

Resolve four runtime defects through existing ownership boundaries. First, Bosch BME280/BMP280 pressure and
temperature code `0x80000` and BME280 humidity code `0x8000` are documented reset outputs for skipped/disabled
channels, but they are also ordinary points in the complete ADC code space. The maintained forced profile enables
every published channel, and the captured sequence crossed the temperature midpoint with configuration intact.
Production acquisition therefore passes every full-width raw code through Bosch compensation and validates the
resulting physical domain. Remove the temporary `BOSCH-007` trace and its Web/core copies; it diagnosed the false
predicate and no longer describes a real hardware fault. `DEC-188` remains historical evidence but is superseded
for current measurement behavior by this decision; the sentinel-mapping clause of `DEC-165` is likewise superseded,
while its 12 ms forced-conversion deadline remains active.

Second, retain SCD30's documented 0--40000 ppm output domain separately from its 400--10000 ppm guaranteed
accuracy interval. Values outside the latter remain numeric `degraded/accuracy_not_guaranteed` observations rather
than invalid frames; the same frame's valid temperature and humidity remain unaffected. Third, keep the complete
24-hour trend ring and full-range API default, but let `/api/history?buckets=N` stream only the newest bounded suffix.
The bundled Status page waits for a current model and requests 36 buckets, reducing its ordinary transfer from 288
to at most one eighth without another cache or history. The suffix participates in the entity tag.
`DEC-192` supersedes this three-hour/all-column Web projection while retaining the bounded suffix facility.

Finally, keep the existing isolated Weather worker and project HTTP parser, but give the pinned ESP-TLS asynchronous
connector the complete remaining 15-second request deadline in one native connection step. Its internal `select()`
mutates retained descriptor sets; returning from a short timeout and repeatedly re-entering it can otherwise leave
later calls watching empty sets until the outer deadline. DNS/connect latency and cancellation delay remain confined
to the worker; request-body progression stays non-blocking and generation/deadline checks remain authoritative. No
new task, allocation, persistent state, sensor transaction, or history storage is introduced.

### Lazy full-day Web history series (`DEC-192`)

Keep the complete 288-bucket/24-hour history in the Status UI, but never transfer every metric column for an
ordinary chart. A query-free `GET /api/history` returns only the ten fixed descriptors and whether each has a
real sample in the retained range. `metric=<stable-id>` returns one selected series, with the existing optional
`buckets=1..288` suffix available only alongside a metric; strict parsing rejects ambiguous projections and the
ETag binds revision, metric selection, and range. Each selected response repeats the compact catalogue from the
same captured range so disappearance/appearance remains coherent without another client cache contract.

After the first ready model, Status loads the catalogue, chooses the highest-ranked capability having a current
usable value or retained sample, and lazily fetches that full-day series. A selector change cancels the old request
and fetches only the new series; page exit/visibility suspension and the existing five-minute refresh bound remain.
Retain historical-only choices, current-only waiting feedback, uPlot, one response in browser state, the 256-byte
streaming chunk, and one copied bucket. This adds no route, task, dependency, persistent write, dynamic MCU
allocation, history storage, or alternate threshold interpretation. At most 288 buckets are read once per response;
catalogue work checks ten fixed aggregate headers per bucket but serializes no aggregate bodies. This supersedes
`DEC-191`'s three-hour ordinary request and `DEC-190`'s all-column route representation, not their source-presence,
gap, quality, fixed-schema, or bounded-suffix semantics.

### New environmental capability assessment gate (`DEC-193`)

Treat support for a new human-relevant pollutant, ventilation, exposure, or comfort capability as incomplete
until its Room-condition disposition is explicit. Existing-capability sensor alternatives remain open/closed
through source preference and need no model-specific evaluator branch. A genuinely new capability normally adds
one versioned semantic domain/factor with bands and time basis, quality/freshness behavior, window/hysteresis,
factor order and participation, typed action, presentation/configuration mappings, and deterministic tests.

Observation-only support remains legitimate for bring-up when interpretation evidence is missing, but only as an
owner-accepted temporary exception tied to a concrete rationale and blocking question/task. It must not become a
permanent omission merely because the driver, canonical metric, history, and UI already work. Conversely, this
gate does not force auxiliary values, diagnostics, alternate estimates, or every output of a multi-metric sensor
into Room condition; their non-participation must remain explicit in the SRS.

SFA40 is the current exception: `SFA4X-005` deliberately admitted HCHO observation before choosing defensible
bands, time basis, quality treatment, action, and tie order. Promote that missing profile to
`REQ-HCHO-ASSESSMENT-01`, blocked on `Q-AQI-007`. Formaldehyde remains an independent capability and shall never be
folded into the VOC signal merely to reuse existing code. This decision changes integration governance only; it
does not yet change `indoor_attention_v1`, its codec, target behavior, or the current SFA40 measurement path.

### Formaldehyde Room-condition profile (`DEC-194`)

Promote SFA40 formaldehyde from the temporary observation-only exception into one independent Room-condition
domain. Factory profile generation 3 classifies a fixed trailing 30-minute mean at 40/80/100 ppb into the common
`good`/`fair`/`poor`/`very_poor` levels. The evaluator owns exactly 30 one-minute monotonic buckets; it emits a
provisional `degraded/warming_window` result immediately, becomes ready only after 30 minutes of continuous
coverage, ignores duplicate observations, inserts no zero for a miss, and resets after a gap beyond the four-second
source freshness deadline. A 10 ppb recovery margin and the common 30/120-second dwell apply.

Health Canada's residential 40 ppb eight-hour and 100 ppb one-hour limits, plus the WHO 0.1 mg/m3 30-minute value,
are evidence anchors rather than copied compliance categories. Enenra deliberately uses one 30-minute product
window and intermediate 80 ppb band; it does not claim WHO, Health Canada, occupational, medical, certified-safety,
or exposure-limit conformance. SFA40 values above the 0–200 ppb guaranteed-accuracy interval remain usable but
degraded, and startup/within-specification quality propagates independently from concentration level.

Add `formaldehyde_condition`, factor `formaldehyde`, and typed action
`reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows`. Equal-level priority places it after PM10 and
before carbon dioxide. Expert configuration may change the three ppb thresholds, 10 ppb recovery margin, complete
factor order, and participation, but not the fixed 30-minute window. Absence from accepted topology omits the domain
rather than creating false missing coverage. This resolves `Q-AQI-007` and supersedes only the observation-only
portion of `SFA4X-005`/`DEC-189`; HCHO remains separate from VOC Index and tVOC. The incompatible structured profile
raises the active-development configuration schema from 8 to 9 and is rejected without migration.

### Selectable weather providers and normalized contract (`DEC-195`)

The owner accepts one common weather contract, explicit provider selection, and maintained adapters for
Open-Meteo, WeatherAPI.com and Yandex Weather, with other providers considered before fixing the seam.
Keep `IWeatherProvider` and the single weather owner; normalize units/conditions, independent field availability,
time/period semantics and provenance before presentation. Preserve useful optional fields instead of requiring
all providers to return Open-Meteo's complete field set. Six hours remains the bounded view, with explicit gaps
or coarser periods rather than invented hourly data. Rain, snow and any-precipitation probabilities are distinct.

Provider/access-profile descriptors own capabilities, authentication, attribution and timing/retention policy.
Use one active adapter, one static network worker and one operational snapshot, with generation-safe switching
and provider-scoped write-only credentials. The initial Yandex target is its personal Smart Home API, consistent
with the requested free-service comparison, rather than an assumed entitlement to its commercial API.
MET Norway, Pirate Weather, Visual Crossing, Met Office, OpenWeather and QWeather inform extension cases;
this decision does not add those adapters to the current implementation scope. Dated source evidence and
requirement-to-stage mapping are in [the provider contract note](research/WEATHER_PROVIDER_CONTRACT.md).

Enenra's volatile snapshot serves its own local presentation, with no caching proxy,
archive or onward data-distribution service. Do not treat Yandex's general cache clause as a concluded prohibition
of this use or block adapter development on that inference. The clause's applicability to operational retention
and the exact branding obligations remain an explicit pre-public-distribution review under `WTHR-012`; this
decision does not claim provider permission or reinterpret the terms as applying only to proxies. WeatherAPI's
explicit retention ceilings are represented by profile policy rather than inherited Open-Meteo values.

The owner fixed the Yandex Smart Home refresh interval at one hour. Its profile also limits
retention to one hour, so a longer user interval would leave a gap after every successful fetch.
Web expert settings show the fixed value. The shared saved preference remains editable for
Open-Meteo and WeatherAPI.com and survives selection of Yandex. Provider retry and quota rules
can still delay requests.

WeatherAPI.com's published visibility codes add haze, dust, sandstorm, smoke and smog to the
normalized condition vocabulary. Group intensity variants into the corresponding category.
Keep these distinct from fog and from the station's measured indoor air quality.
[WeatherAPI.com condition catalogue](https://www.weatherapi.com/docs/weather-icons/).

Development Web uses one source link formed from the provider's name and attribution URL. The
owner removed separate credit and notice text from the development implementation. Before
serving WeatherAPI.com data to end users, address its visible disclaimer requirement. Review
the additional Yandex branding obligations before distribution.
[WeatherAPI.com terms](https://www.weatherapi.com/terms),
[Yandex personal API terms](https://yandex.ru/legal/apib2c_weather_agreement/ru/).

This revises the single-provider and complete-field assumptions in `DEC-138`, `DEC-144` and `DEC-176`, extends
Weather configuration ownership beyond `DEC-147`'s enabled/refresh pair, and generalizes attribution/profile
handling from `DEC-139`. Presentation-only isolation, shared system location/time, default-disabled operation,
and `DEC-179` worker bounds remain unchanged. The SRS is the normative contract;
implementation and live-provider verification are queued separately, not established by this documentation change.

### Exact image timestamp (`DEC-186`)

Replace ESP-IDF's translation-unit compilation labels with one project-generated UTC image timestamp exposed through
the existing bounded `compiled_date`/`compiled_time` fields as `YYYY-MM-DD` and `HH:MM:SSZ`. Generate it only when an
active project image input, configured defaults, or build graph changes; a true no-op incremental build retains the
timestamp, ELF, and binary unchanged. Disable `CONFIG_APP_COMPILE_TIME_DATE` because Enenra owns the exact identity.
The timestamp remains image metadata and cannot establish operational wall-clock validity.

ESP-IDF's descriptor is still the preferred owner of version, SDK identity, and ELF SHA, but its date/time source is
the compilation of `esp_app_desc.c`, not the final dependency-aware project image. A small generated header adds no
runtime clock, allocation, persistence, or parsing and avoids both stale labels and needless rebuild churn. This
supersedes only the build-label part of `DEC-162`.

### Incremental development and remaining feature profiles (`DEC-187`)

Ordinary development uses the native incremental `idf.sh build`, and `check.sh full` keeps the ordinary target
incremental. Extra protected-storage and inverse driver/OLED profiles reuse configuration while their
profile-sensitive fingerprints match. Incremental builds refresh source-level evidence on every pass. `check.sh full
--clean` remains the one-command fresh end-to-end gate for release/sign-off and stale-output diagnosis, while
`check-build-profiles.sh measure` remains the explicit paired clean size measurement.

The ordinary profile disables the obsolete temporary SSD1306 adapter. One inverse no-sensors profile disables every
sensor driver while enabling SSD1306, so the two remaining functional flag families are covered without another
profile or an exponential matrix. Web asset dependencies list top-level manifests explicitly and recurse only through
owned source/token directories; generated `node_modules` content is never a build input. This prevents `npm ci` from
invalidating its own output and makes a no-change target build a real no-op while preserving deliberate flag-boundary
coverage.

### Connected audit correction boundaries (`DEC-182`)

The owner accepts the complete triaged correction batch before final target acceptance, with an intermediate
flash permitted only when needed to resolve a hardware uncertainty. `ARCH-028` additionally isolates MQTT SDK
locks/lifecycle in one static CPU0/priority-4 worker with a 6,144-byte internal stack, bounded control/events and
one immutable 12 KiB PSRAM transport payload. Model selection, cadence and reconnect policy stay station-owned.
Acknowledging retained offline is bounded to five seconds; native MQTT-task transport closure preserves the
Will if acknowledgement fails. SDK resolver/teardown delay cannot re-enter the station task.

Weather retains its existing static worker but uses pinned native ESP-TLS asynchronous reads and HTTP parser
callbacks to enforce the complete 15-second budget, including progressing input and pre-success checks. This
replaces the internally looping HTTP-client convenience API, not the MQTT/HTTP/TLS protocols with project parsers.
Synchronous resolver delay remains the explicit worker-only exception. No project allocation or extra Weather task.
Target reserve enforcement uses the SDK's dynamic TLS record-buffer option, not a custom allocator or external
secret placement. Consumed RX/TX storage is released by native mbedTLS; record limits and certificate policy stay
unchanged. The measured 48-hour 16.2% heap low-water result activates `DEC-142`'s bounded exception for cold Web
copies: exactly 21,000 bytes of non-secret station/diagnostic request snapshots move to static PSRAM, while
configuration, credentials, mutation bodies, RTOS state and synchronization stay internal. Heap/stack reserves still
require measured connected concurrency, not just compile-time estimates.

HTTP retains native server/session ownership and adds six static session budgets through supported transport
hooks: five seconds covers headers, body and response, and unread rejected bodies close rather than drain. API
authority must be the receiving IPv4 address or device name/`.local` at the listening port; captive navigation
redirects to that address. No arbitrary DNS aliases, reverse-proxy promise, TLS/PKI or stronger KDF policy is added.
Browser API reads get a ten-second header/body deadline, independent of visibility pacing; healthy reads are not
aborted on brief visibility changes. New same-UTC clock observations re-anchor monotonic time, exact duplicates do not.

Implementation, focused tests and outstanding target checks are tracked in the
[correction evidence](audits/AUDIT_CORRECTIONS_2026-09-05.md); compilation is not connected fault acceptance.

### SDK security patch adoption (`DEC-181`)

Adopt ESP-IDF v6.0.3 through the existing EIM/native frontend and exact manifest/lock pins, superseding the
version only in `DEC-027`/`DEC-036` and `HW-002`. Keep development/release storage policy, task ownership and
per-route request capacities unchanged. `DEC-217` supersedes this SDK selection. The installed release fixes 64-to-32-bit HTTP Content-Length narrowing
and includes Mbed TLS 4.1.1 / TF-PSA-Crypto 1.1.1 with the audited ECC/EMS corrections. Despite the upstream
release-note text, this exact SDK has no `HTTPD_MAX_REQ_BODY_LEN_KB` symbol; do not add an ignored setting or
modify managed sources. Existing application request bounds remain mandatory, and whole-request timing/teardown
is still `WEB-REQUEST-BOUNDS-01`. Build and target acceptance are recorded separately in `STATUS.md`.

### Scheduled dependency maintenance (`DEC-180`)

Review pinned dependencies every 30 days during active work and at the earlier exposure,
security-advisory, phase and release triggers defined in the engineering baseline. Keep one dated checkpoint in
`docs/audits/README.md`; use small reviewed patch batches, exact pins, and existing validation gates instead of
network checks on every build or automatic upgrades. Assess actual configured exposure and bundled fork fixes,
not version numbers alone. This implements the owner's request for routine maintenance without a new scheduler
or competing dependency catalogue. The initial ESP-IDF 6.0.3 candidate is adopted by `DEC-181`; acceptance remains
tracked in `DEPENDENCY-PATCH-01`. Existing threat boundaries and release gates do not change.

### CO2 expert maintenance detail (`DEC-178`)

The owner accepts the narrow `MAINT-012` exception to `DEC-168`: read actual ASC state; permit explicit
expert ASC/FRC for SCD30/SCD4x and full sensor factory reset for SCD4x only. Keep the existing maintenance
route, authorization and fixed ownership. Preserve sensor-owned settings by default, writing a changed
ASC selection once rather than maintaining a second project-NVS desired-state copy. This is a narrow
exception to `DEC-152`'s preferred project-storage ownership, not a baseline checkpoint mechanism.

SCD30's correction survives power loss; the last reference getter does not. Its power-on 400 ppm
readback cannot prove a factory calibration. SCD30 has no documented factory-calibration rollback.
SCD4x has a full settings/history reset, not an undo operation. Neither result proves restored accuracy
or repairs aging/damage. Preconditions require a trusted reference and controlled conditions; Enenra
cannot certify these. Validate changing commands only on fakes, never on the owner's physical sensors.

Sources: [SCD30 interface](https://sensirion.com/media/documents/D7CEEF4A/6165372F/Sensirion_CO2_Sensors_SCD30_Interface_Description.pdf),
[SCD4x datasheet](https://sensirion.com/media/documents/48C4B7FB/67FE0194/CD_DS_SCD4x_Datasheet_D1.pdf).
These manufacturer documents and the pinned implementations in the driver READMEs take precedence over
forum claims about volatile calibration.

### Comparative MQTT evidence for DEC-146

- [Tasmota MQTT](https://tasmota.github.io/docs/MQTT/) publishes aggregate `SENSOR` telemetry at a configurable
  `TelePeriod` (300 seconds by default), retains its LWT, and leaves sensor/state retain disabled by default.
- [ESPHome MQTT](https://esphome.io/components/mqtt/) defaults component state publication to QoS 0 and retain
  enabled, with per-entity topics and separate birth/Will configuration.
- [Home Assistant MQTT](https://www.home-assistant.io/integrations/mqtt/) describes Birth/Will availability as
  best practice, can restore retained state immediately, and warns that retained messages can survive device or
  broker restarts and create stale/ghost state without explicit lifecycle handling.

### Source-preference evidence for DEC-046 and DEC-166

- SCD30 remains the preferred true-CO2 source because its specified response is faster and its accuracy is at least competitive with the SCD4x options in the main indoor range. SCD43 follows with `±(30 ppm + 3% of reading)` over 400–5000 ppm, then SCD41. SCD42's legacy profile and SCD40's cost-oriented profile occupy the lower reserved alternatives; exact errors cross in parts of their ranges, so their order is a stable product preference rather than a universal statement.
- BME280 is the maintained profile's ambient temperature/humidity source. SCD30 and all SCD4x environmental outputs remain valid fallback sources, but the datasheets warn that module integration, self-heating, airflow, and temperature offset affect ambient interpretation. The ordering is therefore an explicit product preference, not a universal metrology claim.
- BME280 and BMP280 publish essentially equivalent headline pressure performance. The pressure-only BMP280 receives the stable higher pressure preference as a deterministic product tie-break; this does not assert superior assembled accuracy.
- SPS30 and SGP30 are currently the only accepted sources for their respective capabilities. Their one-entry lists
  express no comparison; a later source is inserted directly at its accepted product position.

### Driver-input evidence for DEC-062

- The SCD4x command set permits ambient-pressure compensation during periodic measurement. Its
  temperature-offset operation instead represents a device/integration calibration parameter and is not
  a generic live external-temperature feed.
- SCD30 exposes ambient-pressure compensation while measurement is running.
- SGP30 exposes humidity compensation using absolute humidity, which the station can derive from the
  selected canonical temperature and relative-humidity metrics while preserving both inputs' provenance.
- These manufacturer interfaces justify a common typed input seam. They do not justify direct
  driver-to-driver access, automatic persistent calibration writes, or bypassing canonical source
  priority and quality/freshness checks.

### Bosch and SCD41 pressure evidence for DEC-063

- The Bosch BME280/BMP280 specifications define the supported chip identifiers, both I2C addresses,
  forced mode, `x1` oversampling, filter-off configuration, calibration blocks, and compensation
  formulas. The fixed 10 ms read delay exceeds the documented worst-case forced-conversion time for the
  selected `x1` profile.
- The Sensirion SCD4x command set permits ambient-pressure compensation during periodic measurement,
  accepts 700 through 1200 hPa, and defines 1013 hPa as the default when no external value is supplied.
  The command is ephemeral and distinct from temperature-offset or altitude configuration.
- The 3-second input freshness limit keeps the pressure reference within the Bosch source's accepted
  freshness window. The 60-second application interval bounds I2C work while retaining the most recent
  eligible pressure through coalescing; it is a product pacing choice rather than a Bosch sampling limit.

### Local ambient-light implementation boundary (DEC-174)

The owner-selected VEML7700 is a build-selected local-system driver, not an environmental provider
(`LIGHT-001` through `LIGHT-005`, `DEC-147`). First deliver diagnostic acquisition only. Use a fixed
low-gain setting suitable for indoor device behavior and report saturation explicitly; do not silently
turn it into an AQI capability or automatic-brightness setting. Environmental capacity/registration
checks do not apply to this driver, but source exclusion, host tests, and reference auditing still do.
The implementation follows current Vishay register/ID and conversion documentation rather than the
older integer-lux/community bus wrapper. Final optics, range policy, and automatic dimming remain separate.

### Dual-core task placement (DEC-175)

Owner accepted on 2026-09-03 (`ARCH-028`, `DIAG-015`). CPU0 owns network servicing; CPU1 owns the
lifetime station task and, once implemented, a separate lower-priority local GUI task.

| Execution context | Core | Priority / policy |
|---|---|---|
| Lifetime station/main task | CPU1 | 6; existing task, no per-sensor tasks |
| Future GUI and touch processing | CPU1 | 4; one GUI-runtime task, not implemented in the affinity test |
| Weather transport worker | CPU0 | 4; one static task, added by `DEC-179`, blocked without polling while idle |
| HTTP server | CPU0 | 5 |
| ESP-MQTT client | CPU0 | 5 |
| lwIP TCP/IP, including SNTP callbacks | CPU0 | 18 |
| Wi-Fi, default event loop, esp_timer, mDNS | CPU0 | Preserve pinned SDK priorities |
| Other SDK tasks, including FreeRTOS timer service | Upstream defaults | No unrelated affinity/priority changes |

Use the pinned SDK's Kconfig/runtime controls, not task recreation or a custom scheduler. Explicit
placement also avoids incidental FPU-triggered affinity for initially unpinned tasks. Interrupt placement
must be reviewed at peripheral initialization; affinity does not isolate shared flash/PSRAM/buses or
make synchronous work non-blocking. GUI publication copies/coalesces a bounded complete snapshot and
releases its lock before rendering or DMA waits. Rendering/driver/buffer details remain display work.

`DEC-179` supersedes the original station-owned Weather transport progression after pinned-source review
proved that its calls are not bounded station work. Affinity remains neither a promised fix for sensor NACKs
nor a whole-device/per-core CPU utilization measurement.

### Weather transport isolation (DEC-179)

Pinned ESP-IDF v6.0.2 source shows that `esp_http_client_perform()` in asynchronous mode first performs
synchronous hostname resolution and passes its configured timeout into connect/read state-machine steps. The
existing station-task polling can therefore delay every local sensor and output despite the `is_async` flag.
Keep `WeatherService` pacing, retry, freshness, cache, and publication on CPU1, but place provider DNS, socket,
TLS, HTTP, and parse progression behind one static CPU0 task at priority 4. Two one-record static queues and a
monotonic generation form the non-blocking station boundary; the worker alone owns the HTTP handle and discards
cancelled or superseded results. It sleeps indefinitely while idle, uses bounded asynchronous steps under one
15-second request deadline, and exposes its stack high-water and execution placement.

This adapts the official client rather than replacing it. The official client/example provides transport but no
task-isolation owner; no official registry component supplies this narrower facility. Reviewed third-party REST
and C++ wrappers either remain blocking, are incomplete, or add unrelated dependency/ownership cost. The fixed
estimate is 6,144 bytes of internal task stack plus less than 1 KiB of TCB, queues, and control state, with no
duplicate payload/cache and no periodic idle work. Target acceptance after the active soak must retain the common
25% stack/heap reserves (superseded by `DEC-234`). Resolver latency may delay cancellation of that
worker, but cannot delay station work.

### Assessment participation and future weather hours (DEC-176)

The owner replaces recommendation-only suppression with factor participation (`AQI-019`). `none` in
the existing fixed factor-action table now excludes the factor from assessment as well as advice;
its only other allowed value enables assessment with the factory-compatible action. This avoids a
redundant second toggle/table and needs neither a storage-layout change nor a migration. High/low comfort
factors remain independent. Excluded inputs are not missing inputs, all-excluded assessment is unavailable,
and canonical measurements/history/compensation/device health stay unchanged. Exclusions remain available
as diagnostic/configuration metadata; `DEC-177` removes their notice from the Web Status page.
This supersedes the recommendation-only semantics of `DEC-156`, not inventory-owned topology.

Weather keeps six records and one cache. The official [Open-Meteo Forecast parameters](https://open-meteo.com/en/docs)
define `forecast_hours` relative to the inclusive current hour. Use explicit UTC `start_hour`/`end_hour`
instead, from the next whole hour after refresh start through five hours later. Standard UTC calendar
formatting handles date rollover without a project calendar implementation. Acquisition freshness still
starts when the response completes; an hour crossing during transfer does not silently relabel cached data.

### Shared presentation icon sources (`DEC-196`)

Use MDI 7.4.47 and Erik Flowers Weather Icons 2.0.12 as selected SVG sources under
`firmware/presentation/icons/`. Prefer available outline variants and retain custom adaptations separately.
One catalogue owns semantic names, source integrity/provenance and required display sizes.
Generate the local Web SVG sprite and const LVGL A8 masks from the same artwork.
Keep the source licences and mark modified third-party files. Colours remain design-token/presentation policy.
This closes the icon-source part of `Q-UI-003`; final artwork placement and physical readability remain open.

### Display-aligned Web Status (`DEC-197`)

Reuse the shared primary-summary selector for Web's four groups. Keep NOx and formaldehyde independent,
retain expected unavailable capabilities and honestly label eCO2/tVOC alternatives. Publish the evaluator's
existing per-reading PM/comfort results before domain combination, with their existing windows/dwell;
the browser never classifies Room condition. Assessment badges, source-quality caveats and hardware
faults remain separate. Show at most 36 existing five-minute aggregates per selected supported pollutant
series through sequential cancellable reads, and retain the selected full-day chart. Use existing
Preact/daisyUI/uPlot facilities without another history, polling service or chart dependency (`WEB-012`).

### Shared metric presentation catalogue (`DEC-198`)

Under `UI-040`, one const catalogue keyed by `CapabilityId` owns broad metric classification and
`show_in_summary` for both Web Status and the primary display. It lives in presentation, alongside the
existing summary selector, rather than in drivers or measurement/history records. The selector applies
eligibility before its existing fallback and expected/unavailable handling. Broad groups are gases,
particles, microclimate and auxiliary; they do not prescribe visual tile composition. Initial flags
preserve current summary choices. Diagnostics, history, assessment and MQTT remain independent, and
there is no runtime configuration or persisted schema change. This is project-only metadata, not a
new registry, widget framework or source-priority mechanism.

### Catalogue-driven primary summaries (`DEC-199`)

The owner requests both Web and display to consume the catalogue rather than retain fixed metric
memberships. `UI-040` now owns generic catalogue-order selection/grouping, preserving the two existing
alternative chains and independent pollutants. CO2 joins the gases group; HCHO must be represented on
both outputs. A bounded collection replaces named per-metric slots. Display capacities derive from the
catalogue, with native LVGL flex/vertical scrolling for content that exceeds the portrait viewport.
Web uses stock responsive cards and maps group names explicitly. Existing hardware faults, source
quality, assessment and history contracts remain separate. No migration, user setting or new framework
is needed; this supersedes only the fixed memberships in `DEC-185`/`DEC-197`.

### Read-only display and navigation prototype (`DEC-200`)

The owner defers main-screen composition and requests a navigable mock-up of the other local pages.
`UI-041` makes settings Web-owned: no network, brightness, night-mode or other configuration forms on
the physical display. Factory reset remains the existing physical procedure; no display reset is added.
Read-only system/network/device context can be designed now. Existing separately approved operational
contracts are not expanded by a prototype. Native LVGL horizontal swipes may duplicate visible buttons;
there is no custom gesture recognizer or gesture-only navigation. Initial fixtures are simulator-only
and synthetic, with no target flash, live service calls, real credentials or configuration writes.

### Circular read-only display navigation (`DEC-201`)

The owner replaces Home and bottom navigation menus with a circular root carousel: Status, System,
Network, Devices, then Status again; reverse swipes traverse the same circle in reverse. Use native
LVGL gesture events and stock widgets, with a compact non-interactive position cue. Nested details keep
a visible Back route rather than joining the root circle. Read-only views return to Status after the
existing 60-second inactivity interval. Only actual input renews activity; background model publication
does not. Settings/reset/action scope remains unchanged. Reuse existing complete subsystem snapshots,
fixed latest-only value ownership and the existing GUI task; do not add a recognizer or polling task.

After confirming live data/input on the panel, the owner selects a short slide after gesture recognition,
not finger-following dragging. Use native screen-load animation and automatic old-screen deletion;
temporary two-tree peak must stay within the existing fixed LVGL pool. Freeze/coalesce publication
application during the bounded slide. Suppress unchanged diagnostic text/style/visibility writes to
avoid needless layout/invalidations. Keep SPI 40 MHz for this comparison; clock experiments are separate.

### Fixed screens on the physical display (`DEC-202`)

The owner found scrolling noticeably better with larger buffers and chose to design the physical UI
around screens that fit the viewport. In the [20- versus 48-row comparison](archive/DISPLAY_BUFFER_SIZE_2026-11-18.md),
median refresh rate during manual scrolling rose from 8 to 11 FPS. Use direct screen changes and keep
root swipes as discrete navigation. Split long device lists into pages or details and keep every required
reading or diagnostic reachable. Small elements may animate if the effect is smooth on the physical panel.

`UI-023` and `UI-040` supersede the earlier slide and overflow scrolling in `DEC-201` and `DEC-199`.
Exact page grouping and controls remain under `Q-UI-001`. `TEST-026` covers overflow and any optional
element animation. The current firmware demonstrates the previous interaction and is the comparison baseline.

### MQTT waits for valid station time (`DEC-203`)

On 2026-11-25 the owner confirmed that the station must keep measuring and showing values offline.
MQTT waits for both usable IP and valid shared UTC before connecting. A valid clock seeded by an
accepted source is sufficient. A later SNTP failure alone does not invalidate an already usable clock.
After the broker session becomes usable, publish availability and the latest complete snapshot with
its UTC publication time. Generations produced during the wait are coalesced under `MQTT-006`.
Wi-Fi, LAN Web and the synchronization paths remain available throughout.

### BMP58x barometer (`DEC-204`)

Integrate the owner-connected BMP580 with the common BMP580/BMP581 register profile. Bosch assigns
the same chip ID to both, so publish the shared BMP58x model and a stable endpoint-based identity.
Prefer its atmospheric pressure for the existing CO2 compensation inputs. Use temperature as a
fallback behind the existing room sources. Apply `BMP58X-001` through `005` and leave the populated-bus
electrical acceptance under `Q-HW-005`/`Q-HW-008`.

### Devices list and detail paging (`DEC-205`)

The owner accepts the four-row fixed Devices mockup and the separation between local page controls
and native root swipes. Previous and Next page within the open list or readings. Re-entry from a root
screen starts at page one. Back from a device restores its originating list page. A fault summary
opens diagnostics for the first affected device in inventory order. Details keep all selected
canonical readings reachable locally. Other screen layouts and physical acceptance remain open.

### Gases trends on physical Status (`DEC-206`)

The owner selected the mockup with a muted trend in each reading cell. Each line uses that reading's
existing five-minute history, with gaps and a dashed line when the displayed history includes limited
accuracy. Values and quality labels lead at a glance. `TEST-026` covers readability on the physical panel.

### Measurement detail on the physical display (`DEC-207`)

The owner selected Status as a glance-only summary with passive measurement group cards. Devices →
Readings provides the measurement, age and quality under the selected source device. This supersedes
the separate physical domain pages from `DEC-092`; it preserves the standalone investigation journey
in `PROD-012`. Canonical integer readings such as VOC Index and NOx Index use the same device detail
path as floating-point readings.

### Web 24-hour history on request (`DEC-208`)

The owner selected the collapsed 24-hour chart from the designer's second Web concept. Status still
loads the compact catalogue and its existing three-hour summaries. It loads a single full series
when the owner opens 24-hour history, and stops its requests when closed. This bounds the initial
load on the shared HTTP task while keeping the same selection, retained data and export contract
under `HIST-008`.

### Fixed trend windows and per-metric disclosure (`DEC-209`)

The designer's 24-hour Web accordion presents one initially closed row per available measurement.
Only the open row loads a full series. The Web and display plots use fixed windows of 36 and 288
five-minute slots for three and 24 hours respectively. The newest slot is at the right. Empty time
stays empty, and isolated samples do not form a line. Compact plots flag a range that includes
limited-quality samples while keeping adjacent measurements connected (`UI-038`, `WEB-012`, `HIST-008`).

### Compact tiles and history point inspection (`DEC-210`)

The compact Web and display plots omit grid lines. Web adds the station's canonical pressure to
Microclimate and shows its trend alongside temperature and humidity. The physical display keeps
its shared selection. Keep source identity in Diagnostics. Replace the 24-hour Web table with a
tooltip for observed intervals, using the existing aggregate (`UI-038`, `UI-040`, `WEB-012`, `HIST-008`).
The compact pressure selection was later revised in `DEC-215`.

### Stable primary navigation and section headings (`DEC-211`)

[DEC-250](#web-navigation-and-disclosures-dec-250) supersedes the section links.

Keep the primary tabs at the top of the Web client, above changing content. Diagnostics and Settings
use same-level text links and focus their heading or disclosure label. Settings reads from top to
bottom in one column, with Network and access, Device and services, then the optional Expert profile
(`WEB-004`, `PROD-012`). When a hidden tab becomes visible, Status revalidates the visible compact
series once and resumes the ordinary five-minute cadence under `WEB-012`.
The 24-hour value axis fits observed means, with finite padding for a constant series, so narrow
pressure changes remain visible (`HIST-008`).

### Compact reading headers and segmented trend quality (`DEC-212`)

Web Status groups the metric artwork, current reading quality cue and evaluator result in the header.
An interactive hint replaces the persistent quality text. Compact trends use the retained quality
of each bucket, with a dashed warning stroke for limited intervals. The same monotone curve spans
adjacent buckets regardless of quality. Source selection stays with aggregation. The 24-hour tooltip
discloses a recorded source change without assigning it a quality level (`WEB-012`, `HIST-008`).
Web summary icon placement was later revised in `DEC-216`.

### Shared three- and 24-hour chart styles (`DEC-213`)

The Web accordion uses the same per-bucket strokes and monotone curve as the compact chart.
Metric artwork identifies each row. The inspection cursor and tooltip reflect the selected
historical bucket's quality. A deterministic synthetic fixture covers a full ring, gaps, quality
changes and a source transition (`HIST-008`).
Accordion row artwork was later revised in `DEC-215`.

### Anchored reading and chart tooltips (`DEC-214`)

Add the pinned DaisyUI `tooltip` family to the `DEC-164` allowlist for reading-quality hints and
history point inspection. The application still owns pointer, touch, and keyboard behavior. uPlot
1.6.32 supplies cursor geometry and marker rendering. Its demo plugins require separate placement
and content handling and are unnecessary with the bundled component. Under `WEB-012`, align the
reading rows within each summary card and choose the three-column layout from the card width.

### Compact Microclimate and plain history rows (`DEC-215`)

Use the shared temperature and humidity selection for compact Microclimate on Web. Pressure
remains selectable in the 24-hour history when available. History row headers show the metric
name and native disclosure marker. This revises the compact pressure addition in `DEC-210`
and the accordion row artwork in `DEC-213` (`WEB-012`, `HIST-008`).

### Group artwork in the Web Status summary (`DEC-216`)

Place one catalogue icon in each Gases, Particles and Microclimate heading. Reading headers
keep their existing quality hints and evaluator results. Weather artwork continues to identify
weather conditions. This revises the Web summary artwork placement in `DEC-212` (`WEB-012`).

### Updateable SDK baseline (`DEC-217`)

Use the firmware manifest as the authoritative exact ESP-IDF release and resolve the native target,
formatting and static-analysis tools from its prescribed toolchain. The owner approves migrating to
6.1.1 with the current dependency review. Future release changes follow `DEC-180`; the supported
frontend and reproducible pins remain required. This supersedes the fixed version selection in
`DEC-181` and updates `HW-002`. Storage layout and deployment boundaries remain governed by their
existing requirements.

### Reassess reliability requirements during investigation (`DEC-218`)

Revisit each affected requirement as evidence accumulates. Identify the failure, its effect on
the person using the station and how to verify recovery. Update the SRS and dependent checks
when the required outcome changes. Keep unresolved choices explicit. An older requirement
alone is insufficient justification for adding recovery machinery.

For `REC-001`, a reported loss of an optional function can be acceptable when independent
functions continue and no specific automatic recovery contract applies. The fixed observation
period in `DEC-090` is reopened under `Q-NFR-011`. The previous 72 hours is a reference for
comparison. No replacement duration or successful acceptance run has been established.

### Simplify maintained features and settings (`DEC-219`)

The [owner review](audits/SIMPLIFICATION_2026-12-09.md) sets the target in SRS 0.154.
See the [implementation and verification record](WORK_HISTORY.md#dec-219-simplification).

- Retire the temporary SSD1306 and its dependency now that Waveshare is the maintained panel.
  Keep the no-sensors build. Move sector reads out of ordinary startup. The card test served
  bring-up and the electrical isolation requirement still applies. Prefer Web for new engineering
  detail while preserving existing panel journeys and offline recovery.
- Use the diagnostics overview for assessment, MQTT and light. Check known tooling before removing
  those private routes. Preserve partial results. A settings form should keep confirmation when it
  reloads its own revision. The four ordinary configuration forms share that rule.
- Keep all nine threshold groups and factor participation editable (`Q-AQI-008` resolved).
  Retain editable PM windows, transition delays, recovery margins and tie order under `AQI-019`
  (`Q-AQI-009` resolved). Fixed margins would restrict valid threshold choices. Keep the existing format.

### Match verification to the change (`DEC-220`)

The owner removed routine repeat checks. Follow the [scope table](../CONTRIBUTING.md#required-checks).
During `DEC-219` work, retrying all translation units took about 50 seconds per attempt. Retrying
the affected display source with the same checks took 2.8 seconds. Reuse evidence while its inputs
remain valid. Tool checks move from `quick` to `full` and still apply directly to tooling changes.
This revises the timing of `DEC-133` checks. Release coverage under `TEST-008` stays intact.

### Keep a resumable record and reuse ordinary builds (`DEC-221`)

Under `DEC-244`, check Plan and Status at handoff and edit only changed facts. Record the next step
once. Link to test results as described in the
[recording rules](README.md#recording-rules). Report net size and expand on significant growth.
This updates the handoff in `DEC-219`. Consult the `DEC-180` checkpoint when due or triggered.

Under `DEC-187`, a matching ordinary build can prove driver inclusion. Reserve isolated paired
size attribution for explicit measurement and release. Keep configuration and protected-storage
checks. Project source paths and internal symbol spellings are free to change.

The owner also accepted preserving device preference drafts on Expert disclosure under `WEB-007`.
Cross-form changes on a new revision remain outside this decision.

### Use coordinates alone for weather location (`DEC-222`)

Remove the editable location label from the configuration registry, Web UI and Weather snapshot.
Place names in geocoding suggestions help select coordinates and are discarded after selection.
The unset default is an empty coordinate pair. Explicit zero coordinates remain valid.
This supersedes the label portions of `DEC-141` and `DEC-147`. Development settings schema 11
requires explicit reinitialization of settings from earlier schemas, under `DEC-148`.

### Current-profile bands in Web trends (`DEC-223`)

Compare each plotted five-minute mean with the enabled thresholds for its metric in the current
profile. The selected history response carries those thresholds and their configuration revision.
The Web tooltip calls the result a current-profile band. Applying another profile may recolor
retained history. The station owns Room condition, including windows and dwell. A solid
stroke denotes valid data, a dash denotes limited quality, and a gap denotes no usable samples.
The Web charts require neither a legend nor a range selector. This revises the color encoding
in `DEC-212` and `DEC-213` (`HIST-008`, `WEB-012`).

### Step through recorded Web history intervals (`DEC-224`)

Keep the full 24-hour time scale when the available readings occupy only a few pixels. On narrow
or primary-touch layouts, initially select the most recent bucket containing samples. An inline
readout below the plot keeps previous and next controls in the same position while inspecting one
recorded interval at a time. A tap can inspect a time in the plot and gaps show no aggregate. Keep the
cursor tooltip for wide pointer layouts. Use one shared hint for the accordion (`HIST-008`).

A short press steps once. Holding an arrow for 500 ms starts repeating the same recorded-bucket
step at 120 ms intervals. Release, cancellation, or exhaustion of recorded buckets stops the repeat.

### Pace RGB fades by color change (`DEC-225`)

The owner wants comparable apparent speed across room colors. This revises the fixed duration
for later environmental changes in `DEC-097` (UI-025). Keep the first 1.2-second fade, startup
breaths, calibrated brightness levels and maintenance cadence.

The owner found that a smooth change midway through the second magenta pulse still obscured
the signal. Complete the whole recovery or fault pattern through its return to the current base.
Without a dwell, adjacent signals appeared to blend together. The owner selected 1.2 seconds
of live room color after the final fade, three times the 400 ms gap inside a pair. This qualifies
immediate entry in `DEC-097`. A different signal can wait up to 2.4 seconds for recovery or
3.8 seconds for a fault pair. Apply only the latest state then. If the original
condition persists or returns before completion, preserve its repeat clock. Explicit brightness
control remains live. The later shared scale in `DEC-237` removes the off setting.

On the bright bench palette, orange to red has only six single-channel steps. Spreading them
over 1.2 seconds left pauses up to 270 ms. The owner still found a 210 ms transition abrupt
and saw fewer individual steps in the quarter-level trial. Allow a settling interval even for
nearby colors. Distribute progress across channels and use four physical samples for fractional
levels on the single pixel. This revises the no-dithering choice in `DEC-097` for transitions.
Keep exact steady levels and the directly sampled startup curve, including stable zero.
See [RGB output](ARCHITECTURE.md#rgb-current-state-output) and the
[bench comparison](WORK_HISTORY.md#rgb-transition-trial).

### Briefly darken the room color for sustained Wi-Fi loss (`DEC-226`)

The owner accepted the [bench rhythm](WORK_HISTORY.md#configured-wi-fi-reminder).
A brief absence of light leaves the existing colors available for room and maintenance
signals. Continuous darkness still requires explicit off. This qualifies the off rule
in `UI-025`. Wait two minutes through connection retries, then repeat once per minute.
Allow 600 ms to fade out, 400 ms at zero and 800 ms back to the current room color.
Apply the final pause and completion rules of `DEC-225`. Maintenance takes precedence.

Only loss of a configured station link qualifies. Ignore disabled, unconfigured and
candidate states. Local IP connectivity is sufficient. Keep MQTT, time and weather
details in diagnostics. Station composition passes the link flag with the existing
system flags. This keeps network policy independent of RGB timing and preserves
`StationModel` as the sole source of environmental and sensor health state.

### Share the connection reminder across services (`DEC-227`)

The owner extended `DEC-226` to configured MQTT and weather failures and delegated the
timing choice. Keep the approved rhythm and one repeat clock. Detailed causes remain in
diagnostics. See `UI-042` and the [verification record](WORK_HISTORY.md#shared-connection-reminder).

MQTT tracks the session independently of scheduled publications. Five minutes allows
reconnect attempts even on the shortest publication setting. Weather availability depends
on the acquisition schedule. Require a failed request so a normal refresh in progress, an
intentional wait or a provider retention limit alone cannot trigger the light. Allow one
effective interval after the first failure without data. With prior data, two intervals
allow a missed refresh and retries. Loss of freshness can justify an earlier reminder.
Recalculate against the effective provider interval when settings change.

### Use one centered status indicator (`DEC-228`)

The owner wants one station state across at most five pixels, including DIY builds.
Use 1, 3 or 5 so a linear strip has one center and zero, one or two mirror pairs.
This narrows the enclosure options in `DEC-096`. Individual pixels carry no independent
measurement, threshold or alert schedule. A steady room state stays still.

The old 1–64 range came from the initial Kconfig (2026-08-21).
Only one pixel has bench evidence. Keep the numeric build key and reject unsupported
counts during configuration so an old DIY value cannot silently select a different layout.
The [enclosure trial](ROADMAP.md#deferred-enclosure-lighting) owns future spatial effects.
The current three- and five-pixel builds still broadcast one rounded color.

### Stack Web gas readings in narrow cards (`DEC-229`)

For three or four readings, below a 27 rem content width show each gas in a separate row with its
three-hour trend to the right of the measurement. This keeps both indices in sequence and avoids an
unpaired tile. At 27 rem use three columns for three readings and two columns for four. At 40 rem
four readings fit in one row. The wider grid keeps the trend under the value. Preserve reading order,
quality details and the existing layouts for one or two readings (`WEB-012`).

### Show the Room condition cause before the action (`DEC-230`)

Use the station evaluator's dominant factor (`AQI-005`, `AQI-006`) as the first line of the Web
Status message beneath Room condition. Put its suggested action below it when available. Give
the corresponding displayed reading a quiet in-place emphasis. Keep the text reason visible and
retain the separate quality indicator and device alerts.

Keep the reading order from the shared catalogue and summary selection. The accepted inventory
sets the expected capabilities and the card width determines their arrangement. A change in the
dominant factor changes the emphasis. The prototype switched between PM2.5 and CO2 with all eight
measurement positions fixed. Its pressure row illustrates the role of an informational value.

### Keep the physical Status open and legible (`DEC-231`)

Use the large Room condition heading and reason, with two lines of evaluator-specific panel advice.
Keep the existing group order and separate the groups with headings and space. Give each trend its
own strip below the reading. Emphasize the current dominant reading and reserve a footer for a
persistent hardware fault (`UI-026`–`UI-028`, `UI-032`, `UI-040`).

Reuse the Web quality glyphs for limited accuracy, warming, stale, invalid, and unavailable readings.
Reserve a fixed position for each glyph beside its value. Use tabular digits for large values.
Keep units, the stale age cue and the independent dashed treatment of limited history. Devices →
Readings provides detailed quality and source text. Physical readability, night mode and the final
sizes of supporting labels remain under `TEST-026` and `Q-UI-003`.

### Keep captive redirects on the AP address (`DEC-232`)

Keep the device Host check from `DEC-182` for LAN and captive clients. Apply absolute captive
redirects only to the active AP endpoint. On the station endpoint, allow a valid Host and external
port for a TCP peer outside the station subnet and local IPv4 ranges. Use the actual peer address.
This restores source-preserving forwarding for owner experiments without a domain setting.
The existing HTTP and mutation controls, including per-operation authorization, remain applicable.
Owner-managed Internet exposure remains outside the supported deployment profile.

### Use the same reading rows in every narrow Web group (`DEC-233`)

Extend `DEC-229` to every Web Status group, including those with one or two readings (`WEB-012`).
Below 27 rem of card content width, align all three-hour trends on the right. This makes peaks
at the same time easier to compare across rows. The number of readings sets the wider layout.
One to three readings each get a column. Four use two columns until 40 rem, then four.
Groups with more than two readings span the outer grid. Keep the existing catalogue order.

### Size resources for the supported workload (`DEC-234`)

Revisiting `Q-NFR-005` under `DEC-218` supersedes the image, heap and task-stack percentage
criteria in `DEC-090` and the weather worker reserve in `DEC-179`. The two independent slots
and separate OTA metadata in `STORE-011` preserve the planned update layout. An additional
unused quarter of each slot has no identified role in that layout.

The [GUI stack observations](WORK_HISTORY.md#runtime-stack-and-heap) showed the same 4,984 bytes
used at two configured sizes. The [connected experiment](WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
showed a timed-out weather read even when the sampled heap cleared the former threshold.
Evaluate task peaks, allocation needs, fragmentation and recovery against the actual workload.
Keep fixed capacities, memory placement, timing and overflow checks. Platform diagnostics
report availability and measurements without a percentage-based health verdict. The firmware
and bundled client ship together. No independent consumer requires a compatibility field.

### Keep context size advisory (`DEC-235`)

This revises `DEC-132`. A full queue can grow with real work. A task count predicts neither
size nor duplication. Keep visible growth warnings and [event-driven reviews](ENGINEERING_BASELINE.md#developer-and-agent-workflow).
See [DEC-244](#engineering-judgment-dec-244) for the remaining checks. Never drop pending tasks to meet a word count.

### Time after boot (`DEC-236`)

On 2026-12-13 the owner dropped the external DS3231 from the station. This supersedes the
RTC provisions of earlier decisions, including `DEC-083`, `DEC-101`, `DEC-102`, `DEC-137` and
`DEC-157`. Retire `HW-040`, `HW-042`, `HW-043` and `TEST-027`. Close `Q-HW-014` without
module acceptance. Keep populated I2C1 verification under `HW-017`.

History is volatile and measurements use monotonic time. No current record requires the time
spent powered off. After each boot, SNTP or explicit browser synchronization establishes UTC
(`TIME-002`). Until then local measurements continue and MQTT waits (`DEC-203`). Revisit clock
retention if a future use case needs autonomous timestamps immediately after power loss.

### Brightness modes (`DEC-237`)

RGB is the primary distance cue. Replace the independent RGB setting and its off option
in `DEC-114` with one shared Web scale. Each step has its own LCD and RGB calibration in
firmware so diffuser adjustments need no new settings. Intentional signal pauses remain.
The policy returns one continuous position. Each output owns its calibration and easing.
RGB brightness changes move the palette while the active color and signal keep their own
timelines. Blending a frozen frame back into the animation shortened fades and dark holds
even when the two room colors rounded to unchanged physical codes.

| Web level | LCD perceptual target (thousandths) | RGB palette |
|---|---:|---|
| Night | 100 | Dim |
| Low | 300 | Halfway between Dim and Normal |
| Medium | 600 | Normal |
| High | 1000 | Bright |

Fixed defaults to High. Scheduled defaults to Night at 23:00 and High at 07:00 local time.
Use the configured night level while local time is unavailable to avoid a bright start
in a dark room. Apply the schedule as soon as local time is valid.
Automatic uses the same endpoints as bounds, ignoring
the clock. The previous 1,000 lx ceiling left the panel too dim around 50 lx. Map
0–200 lx logarithmically through the intermediate pairs. Saturation selects the upper
bound. Keep the VEML7700 conversion independent of this indoor response.

Use the first valid sample immediately. Ignore changes below three percentage points of
the light fraction except at the endpoints. Require fresh readings on the brighter side
for 2 s before fading up over 2 s. Require 5 s on the darker side before fading down
over 4 s so a passing shadow has no effect. These delays also apply at the endpoints.
A reversal starts a new wait. Missing or stale light cancels the wait and holds the last
accepted fraction, initially halfway. The curve and timing are fixed in firmware.
Only explicit preference changes are stored. Room evaluation and sampling are unchanged.

### Project license and warranty (`DEC-238`)

Use [GPL version 3 only](../LICENSE)
for Enenra's original software, artwork and documentation. This permits commercial use while
requiring distributed derivatives of the covered work to remain under GPLv3. Keep the
[copyright and license notice](../README.md#license) separate from the standard license text.
The [disclaimer](../DISCLAIMER.md) explains the experimental use limits and the warranty and
liability provisions of sections 15–17. These apply to the extent permitted by law.

Third-party terms and weather service access remain separate. Decide terms for PCB and enclosure
design files when those files are introduced. Binary distribution and OTA remain deferred.

### Reading distances (`DEC-239`)

Apply the physical type targets in DEC-094 to the room-level glance hierarchy. Judge measurement
labels, wide numbers, units, quality, age and diagnostic detail at 50 cm under UI-027.
The [font preflight](WORK_HISTORY.md#panel-readability-preflight) put the former uniform
secondary minimum at 17 px of lowercase x-height. On the 320 × 480 panel this would require
roughly 32 px Montserrat even for units, crowding out the eight readings and their trends.
Keep the summary together, increase supporting text where it fits and test the actual reading
tasks on hardware. Record failures and measured sizes. Touch and contrast minima still apply.

### Assessment colors (`DEC-240`)

Use the [shared palette](../firmware/presentation/design_tokens/tokens.json) for Web and LCD.
Good is green (`#6BD89A`), Fair gold (`#F3BD65`), Poor orange (`#FF9A68`) and Very poor red
(`#F07878`). Turquoise remains a service and control accent. Previously Good used that accent,
and Poor and Very poor shared red in text. On LCD, using sensor quality for the line could
make a reliable but poorly rated reading look good. Use its current assessment for the single
trace. On Web, each five-minute mean can differ from the current assessment because the
evaluator uses its own window and transition delay. Preserve that distinction and the existing
RGB indicator mapping. As on the [panel](#panel-status-line-dec-241), highlight the dominant
metric's label on Web and leave all numeric readings neutral. Two metrics with the same
assessment should not look different in severity just because one sets the room condition.

### Panel Status line (`DEC-241`)

On the 320 × 480 display the two-line recommendation crowded the readings. The owner
selected the prototype with a fixed local clock, an outdoor or status slot and more space
between rows and columns. Keep the assessment and cause visible at a glance. Specific
advice remains in Web, including any conditions on ventilation. This updates the action
and reading tasks in `DEC-231` and `DEC-239`. The two reading distances still apply.

On Status the assessment itself identifies the room condition. Omit the redundant caption
so longer assessments retain the same large, bold type. Use the assessment color for
the level and lighter, neutral text for its cause. Enlarge the clock and weather together.

Use the assessment color on the dominant metric's label. Keep the number and unit
neutral because large colored digits drew attention away from the assessment on the
panel. Keep the quality icon in a fixed position. For a stale reading, show the age
immediately to the left of the clock icon. In Devices → Readings, color the quality
and age line independently of the measurement so a sensor warning stays distinct
from a room condition.

The earlier text notice displaced both the weather and network status. Keep the clock
on the left, fresh weather centered and the network icon on the right. Show a separate
warning triangle for a device fault, including during setup or fallback. Setup replaces
the connection icon while active. A right swipe opens Devices, where the summary shows
the affected count and links to the first fault even when its row is on a later page.
Keep credentials on Network and the weather provider under System → Services.
Release attribution remains open under `WTHR-012`.

### Inventory rescan (`DEC-242`)

A closed browser must not leave the station waiting indefinitely with measurements stopped.
Keep the accepted record authoritative. Pause affected acquisition for discovery and reconstruction,
then resume the matched subset using the existing identity rules. Hold only the complete proposed
inventory and its differences in RAM for five minutes. Rejection and expiry require neither a write
nor a reboot. Only explicit acceptance can replace the record. Initial enrollment is unchanged.

This refines `DEC-089` and `DISC-018/019`. Two scans can have the same accepted generation.
A delayed decision must therefore identify the specific proposal as well as its base.
The existing verified commit and restart path remains available after acceptance.

### Measurement and service contracts (`DEC-243`)

- `MAINT-012`. The SCD4x upper limit is a product guard against input beyond the sensor output
  range. It does not certify every value as a suitable reference. Keep the SCD30 manufacturer limit.
- `SPS30-007`. Separate a failed diagnostic read from a positive fault. A valid frame checksum
  cannot establish airflow or laser operation. Apply the agreed quality limits while retaining
  the diagnostic cadence and deduplication in `DEC-169`. See [DEC-247](#sps30-status-at-warm-up-dec-247) for FAN recovery.
- `AQI-011`. Normal acquisition jitter may skip a second. Preserve the existing three-second
  freshness limit and the mean of populated seconds. No interpolation or zero filling.
- `TIME-002`. The SDK's post-update event arrives too late to reject an invalid clock change.
  Check the lower bound shared with manual entry and the actual SNTP conversion ceiling before
  applying the candidate. ESP-IDF 6.1.1 uses a signed 32-bit offset from 2036-02-07 06:28:16 UTC,
  so the last representable second in that era is 2104-02-26 09:42:23 UTC. The manual upper
  bound in `TIME-004` remains 2199.
- `WTHR-005/010/018`. Validate location and required credentials in the enabling transaction.
  A missing key prevents activation. A rejected key is a provider result. No separate
  `unconfigured` lifecycle state is needed.

### Engineering judgment (`DEC-244`)

The owner sets product goals and accepts consequential changes and subjective results.
Engineers can revisit internal choices when the original rationale no longer holds.
Sharing meaningful options early lets the owner influence a design without a routine approval
step. See [decision boundaries](../AGENTS.md#authority).

Repeated checkpoints and fixed status labels added work without proving the record was current.
Keep the full queue and update only changed records (`DEC-132`, `DEC-221`, `DEC-235`).
Scale component research (`DEC-124`) and resource estimates (`ARCH-017`) to the risk.
Keep scheduled reviews (`DEC-180`) independent of unrelated work and preserve release checks.

### Expert network profile (`DEC-245`)

Keep Wi-Fi credentials available in ordinary Settings. The complete IP and time profile
uses the registry's expert disclosure on both LAN and captive access. Addressing, DNS and
SNTP form one transaction. Hiding the entire editor avoids submitting hidden changes
or maintaining a second policy for individual fields. This does not change authority.

### Inventory control in Web Diagnostics (`DEC-246`)

Keep rescan, review of the complete proposal, acceptance and rejection in Web
Diagnostics on LAN and captive access. This gives the owner room to compare
identities and avoids a second confirmation flow on the small panel.
Devices remains read-only. This resolves INVENTORY-UI and supersedes the
panel control wording in `DEC-093`. Initial enrollment and the five-minute
proposal lifetime in `DEC-242` are unchanged.

### SPS30 status at warm-up (`DEC-247`)

Resolve Q-MAINT-001 with the existing maintenance allowlist (`DEC-155`, `DEC-178`).
FAN stays set even if rotation resumes (Sensirion SPS30 datasheet §4.4).
Clearing the register would also discard other evidence. Keep the read-only
status command and move the first check in `DEC-169` to the end of each
30-second warm-up. Keep the 60-second cadence thereafter and retain known
faults on read failure. A clean status alone cannot rehabilitate an old frame.

A transition from initializing to degraded can occur while a warm-up sample
is still fresh. Keep frames marked `warming_up` during initialization out of
canonical selection even after a state change. Operational sources such as
SCD41 may still report usable readings with that caveat.

### Station progress watchdog (`DEC-248`)

An [eight-second pause](WORK_HISTORY.md#station-progress-while-http-responds)
left both idle tasks and HTTP responsive while the published data stopped
advancing. Subscribe the existing main task to the shared five-second ESP-IDF
task watchdog. Enable panic and restart for all subscribers, including both
idle tasks. Keep the existing reset diagnostics and avoid periodic flash writes.
Use publication as the normal checkpoint. One sensor may fail or warm up while
the system continues publishing. Discovery and diagnostics-only recovery have
their own progress points in REC-003. An unintended restart still fails NFR-011.

### Adapter blocking limits (`DEC-249`)

Close Q-NFR-006. Keep the last snapshot visible during a brief station stall
without a separate pre-reset warning. Quality and freshness reflect the last
published snapshot. HTTP 304 confirms connectivity only.

Use the [shared watchdog](#station-progress-watchdog-dec-248) interval as a
combined limit on station work. Separate allowances per adapter could add up
to a reset. ESP-IDF can apply one I2C timeout to several waits. Verify elapsed
time between checkpoints under load. The [bench trial](WORK_HISTORY.md#adapter-blocking-trial)
covers delayed sensor failures on one assembly.

NVS operations have no caller timeout. In ESP-IDF 6.1.1 `nvs_set_blob` writes
the data and may reclaim a page. `nvs_commit` checks the handle. Measure the
entire `InventoryRepository::commit`, including verification of both slots.
Do not retry uncertain writes in a loop or acknowledge progress inside them.
Successful acceptance ends in a planned restart before the next publication.

### Web navigation and disclosures (`DEC-250`)

Keep the primary navigation from [DEC-211](#stable-primary-navigation-and-section-headings-dec-211).
Use each row to show the current state and open its details. This removes a second list
of destinations and puts sensor faults before maintenance actions. Show sensors and services
side by side when space allows. Technical diagnostics still load on demand.

On wide screens keep the Settings list on the left and show one form on the right.
This keeps section positions stable and leaves enough width for the Expert controls.
On phones the same rows expand inline. Both layouts keep forms mounted to preserve
drafts and operation feedback. Expert controls remain opt-in.

While Technical details is open and visible, repeat the four reads in sequence
to keep uptime and resources current without overlapping cycles. Closing it
stops that poll. An inventory operation already in progress keeps its own observer.
See the [Web API](WEB_API.md) for scheduling and retry behavior.

## Open decisions

See [Open Questions](OPEN_QUESTIONS.md) for choices that still need an answer and the
[roadmap](ROADMAP.md) for deferred candidates.
