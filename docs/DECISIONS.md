# Design decision log

See `SRS.md` for current requirements.

Sources:

- [AI-S3 carrier pinout and schematic](https://github.com/Xylopyrographer/BitsNThings/tree/main/AI-S3%20ESP32-S3%20Dev%20Board)
- [Open-Meteo official forecast API documentation](https://open-meteo.com/en/docs)

Keep unresolved proposals with the open questions.

## Accepted decisions

| ID | Decision | Consequence in the specification |
|---|---|---|
| DEC-001 | Replace the original ESP32-H2/Zigbee concept with ESP32-S3 and Wi-Fi; MQTT is the primary external data transport. | Zigbee is outside the initial release; Home Assistant is only an optional MQTT consumer. |
| DEC-002 | Use an ESP32-S3 N16R8 board with ESP-IDF 6.x for development. | Superseded in detail by `DEC-027`; pinout remains a board-profile engineering selection. |
| DEC-003 | The station works independently. Other build profiles can reuse the firmware. | Local acquisition, assessment, and display do not depend on Home Assistant, MQTT, or weather availability. |
| DEC-004 | Initial environmental sensors use I2C only. Adding a sensor means adding a statically compiled driver implementing the shared contract. | Alternative sensor buses and runtime driver downloads are outside scope. |
| DEC-005 | Existing/selected bring-up hardware is SCD30, SPS30, a BME280/BMP280-family breakout, SGP30, and SCD41. SHT45 and SVM41 are excluded for now. | The broad initial bring-up/test set has no production BOM; exact Bosch capability support depends on positive chip identification. |
| DEC-006 | An I2C address scan only identifies responding addresses. The matching driver must perform a device-safe positive probe before an instance is registered. | Address-only identification is forbidden; device identification and serial number are used where available. |
| DEC-007 | Previously accepted device inventory is stored and compared with startup discovery. New, missing, or replaced devices are shown to the user instead of silently accepted. | Inventory mismatch and explicit acceptance/rescan are part of discovery behavior. |
| DEC-008 | Capability describes what a driver can provide; a raw metric is a concrete measurement. The aggregator selects one canonical source; evaluators only create new metrics. | Capability, raw/canonical/derived metric, aggregator, and evaluator are distinct contracts. |
| DEC-009 | Drivers declare one default priority per capability. The aggregator selects the highest-priority usable source; it does not select a different source per UI/MQTT/evaluator consumer. | Multi-purpose weights and per-consumer source selection are rejected as unnecessary complexity. |
| DEC-010 | A sensor uses its own manufacturer-supported internal measurements for compensation. Generic cross-sensor compensation is not part of the initial release. | Dedicated ambient sensors may outrank internal compensation readings for presentation, without feeding them back into another driver. |
| DEC-011 | Metrics are not modified or deleted after aggregation; evaluators append derived/assessment/recommendation metrics according to a dependency DAG. | The evaluator graph is built at startup and evaluator outputs remain traceable. |
| DEC-012 | Units are static contract metadata using conventional EU/Russian units and are not repeated in transmitted metric data. | MQTT/schema consumers must obtain units from the versioned metric contract. |
| DEC-013 | Raw competing measurements are for diagnostics/debugging, not normal MQTT publication. Canonical telemetry may include selected source name and serial number. | External telemetry carries canonical/derived results and provenance, not driver-specific raw structures. |
| DEC-014 | UI and publishers do not determine air-quality thresholds or recommendations. Evaluators create status/recommendation metrics; presentation metadata maps them to color, icon, format, and visual priority. | The fixed layout lets users check the room at a glance. |
| DEC-015 | The initial local UI is English and favors pictograms, severity colors, and compact indicators. Stale external information is removed from normal display. | Localization and richer adaptive layouts remain future work. |
| DEC-016 | A bounded web interface is part of the product for setup and configuration. It must remain microcontroller-appropriate and must not grow into local history/graphing software. | Web UI scope is limited to status, configuration, inventory/maintenance, update, and diagnostics. |
| DEC-017 | Open-Meteo is the first weather-provider implementation behind an abstraction. | Provider choice is closed; location, requested fields, cadence, licensing profile, and recommendation rules remain open. Official documentation currently describes worldwide best-match forecasts and a no-key non-commercial API, with separate commercial terms. |
| DEC-018 | There is no general local environmental-history subsystem. An evaluator may keep only bounded state needed by its own algorithm. | Long-term history belongs in external systems; short windows are evaluator-local. |
| DEC-019 | The project is a mono-repository. Optional drivers/evaluators/publishers/providers are selected at build time; core registries and pipeline infrastructure are mandatory. | Runtime plugins are rejected; deprecated drivers can remain in source while being excluded from maintained release profiles. |
| DEC-020 | Firmware shall be recoverable/flashed by USB and shall support autonomous Wi-Fi update distribution through GitHub Releases. | Exact manifest, signing, channel, compatibility, and rollback policy remain open. |
| DEC-021 | The project is an open-source personal/DIY station for home enthusiasts. Commercialization, serial production, certification, and medical/regulatory claims are not planned. | The SRS no longer treats production markets, regulatory claims, or a production BOM as release blockers. |
| DEC-022 | The current milestone is a standalone PoC focused on sensor drivers, acquisition/assessment algorithms, local display, and settings. External services and optional integrations can wait. | MQTT, Home Assistant, weather, OTA distribution, backup battery, and trend/history features are post-PoC and do not block implementation of the local core. |
| DEC-023 | The currently available display is temporary but sufficient for PoC work; it will later be replaced by a more suitable module. | Display and board integration must remain replaceable behind explicit interfaces; selection of the final display is not a PoC blocker. |
| DEC-024 | All available SCD30, SCD41, SPS30, BME280/BMP280-family, and SGP30 hardware may be used for driver development and testing. The project should support accessible alternatives, while profiles may disable older or inferior choices later. | There is no single production BOM. The supported-driver matrix is intentionally broader than any one assembled station, and development may exercise competing sources. |
| DEC-025 | The PoC is not throwaway Arduino-style firmware: it must establish maintainable component boundaries, contracts, and tests suitable for continued open-source development. | Bring-up shortcuts must not bypass the driver/data architecture, and implementation tasks require tests and requirement-linked handoff. |
| DEC-026 | The proposed initial UI hierarchy is accepted for PoC and will be detailed later: summary attention, dominant factor, per-domain cards, separate diagnostics, and evaluator-owned action text. | The main screen is not a flat number grid or an unsupported universal indoor AQI; environmental state and sensor/data health remain separate. |
| DEC-027 | The PoC reference controller is ESP32-S3-WROOM-1-N16R8 and the framework is pinned to ESP-IDF v6.0.2. | The profile has 16 MiB flash and 8 MiB PSRAM. Carrier GPIO assignments remain to be selected and recorded during bring-up. |
| DEC-028 | The temporary PoC display is the available 3.5-inch 480 × 320 SPI ILI9488 module with integrated touch. It will be replaced later. | ILI9488 support is required for PoC, while display and touch remain behind replaceable interfaces. Touch-controller detail is completed by `DEC-031`. |
| DEC-029 | PoC sensors share one I2C bus, are connected before power-up, and do not require hot-plug or multiple instances of the same sensor model. | Multiplexers and per-sensor power switching are out of PoC; different supported sensor models may coexist when electrically compatible. |
| DEC-030 | The physical PoC is an open breadboard/development-bench assembly. The pictured ESP32-S3 Super Mini is only an optional experimental board. | No enclosure-specific accuracy or environmental rating is claimed, and the Super Mini does not create a second required build/test profile. |
| DEC-031 | The touch controller integrated into the PoC display module is XPT2046. | The PoC input profile uses an SPI XPT2046 resistive-touch implementation. Pin assignment, coordinate calibration/orientation, and calibration persistence remain engineering selections. |
| DEC-032 | The hardware physically available for the PoC is SCD41, SCD30, SPS30, SGP30, and a breakout marked/sold as BME280/BMP280. | The Bosch-family driver shall positively identify BME280 versus BMP280 and expose humidity only for BME280; photography or breakout silkscreen is not sufficient identification. |
| DEC-033 | The proposed project simplification is accepted: keep the normative SRS PoC-only, preserve post-PoC work in a separate roadmap, and implement through early hardware and SCD41 walking skeletons with a host-testable core. | Post-PoC requirements/questions no longer inflate the active baseline, and the delivery plan brings display/touch and a real sensor into the feedback loop before horizontal framework expansion. |
| DEC-034 | The accepted engineering direction is C++20 without exceptions/RTTI, monotonic internal time, a bounded diagnostic event ring, bounded steady-state structures, host fakes/tests, and reproducibly pinned dependencies. | These constraints live in `ENGINEERING_BASELINE.md`; metric freshness does not depend on wall-clock synchronization and dependency/tool commands must be proven by the scaffold. |
| DEC-035 | The UI shall use an established embedded GUI/runtime stack rather than a custom widget framework; visual code generation may assist authoring but shall not own product logic or become a build dependency. | ESP-IDF `esp_lcd` plus LVGL v9 is the leading runtime candidate. Lopaka may be used as optional reviewed code generation. PlatformIO versus native `idf.py` remains an explicit tooling decision. |
| DEC-036 | Native ESP-IDF `idf.py` pinned to v6.0.2 is the sole canonical build/test frontend for the first scaffold. | The repository has one CMake/component-manager configuration and dependency graph. PlatformIO is not added unless a later explicit decision replaces or proves equivalence with the canonical workflow. |
| DEC-037 | The PoC carrier is the board marked AI-S3, identified by the owner as an ESP32-S3-DevKitC-1-compatible design with matching header pinout. | The single reference profile may use the AI-S3/DevKitC-1 header layout, but AI-S3-specific schematic connections and conflicting published pin labels must be verified before assigning affected GPIOs. |

## Explicitly not resolved by the chats

The discussions have not yet established:

- the final AI-S3 GPIO/wiring map, later preferred display, and XPT2046 calibration/orientation details;
- exact sensor polling, warm-up, stale, retry, calibration, or accuracy requirements;
- a capability/metric catalog and air-quality/AQI formulas;
- MQTT topics, payload encoding, QoS, retain, and command contract;
- weather location, selected API fields, cache/stale periods, or commercial-use model;
- web/MQTT authentication and the production security profile;
- battery hardware and backup-power behavior;
- numeric performance/resource budgets and release acceptance thresholds.
- final pinned UI component versions.
