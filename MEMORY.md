# Project memory

Search by ID, component or symptom. See [Status](STATUS.md) for what runs on the station,
[Plan](PLAN.md) for open work and [Work History](docs/WORK_HISTORY.md) for earlier deployments.
Follow the [recording rules](docs/README.md#recording-rules) when updating this index.

## Product, Web, display, and trends

- **Room condition, overall_attention, UI-023, WEB-012.** The panel and local Web share measurement
  and assessment semantics. Environment state, data quality, and device faults are independent.
  The [product brief](PRODUCT.md) describes the two audiences. Read the matching UI or Web
  requirements in the [SRS](docs/SRS.md).
- **HIST-008, uPlot, aggregate, tooltip.** The chart shows five-minute aggregates and real gaps.
  See the [history contract](docs/WEB_API.md#trend-history-representation) for full and suffix reads
  and [Decisions](docs/DECISIONS.md) for accepted presentation choices.
- **WEB-004, Preact, LVGL, captive Web.** Check [Display and UI](docs/ENGINEERING_BASELINE.md#display-and-ui)
  for constraints, the [primary display runtime](docs/ARCHITECTURE.md#primary-display-runtime) for panel
  ownership, and [Web API](docs/WEB_API.md) for the ordinary and captive paths.

## Sensors, drivers, and diagnostics

- **StationModel, canonical source, fallback, degraded, compensation.** Drivers acquire and validate,
  the aggregator selects canonical observations, evaluators derive conditions, and presentation
  consumes complete generations. Compensation takes declared canonical or derived inputs.
  See [sensor and data flow](docs/ARCHITECTURE.md#recurring-sensor-and-data-flow) and the
  [driver integration guide](docs/DRIVER_INTEGRATION.md).
- **BMP58x, pressure, SCD30, I2C, inventory.** Check the relevant driver requirements and
  [hardware profile](docs/HARDWARE_POC.md) for supported hardware, and current target observations
  for installed or active sensors.
- **Q-HW-005, Q-HW-008.** Check REQ-I2C-01 in the [work queue](PLAN.md#current-work-queue) for
  physical acceptance and final bus constraints before assuming the bench configuration is final.

## Configuration, storage, and network

- **Time, SNTP, RTC.** See [wall-clock ownership](docs/ARCHITECTURE.md#wall-clock-ownership)
  and [DEC-236](docs/DECISIONS.md#time-after-boot-dec-236) for startup without an external clock.

- **NVS, schema, inventory, credentials, Wi-Fi recovery.** Start with the matching configuration,
  security or network IDs in the [SRS](docs/SRS.md). Find the responsible component in
  [Architecture](docs/ARCHITECTURE.md) or [Network Runtime](docs/NETWORK_RUNTIME.md), and exposed
  response fields in the [Web API](docs/WEB_API.md). Read the exact current schema in source.

- **DISC-019, rescan, NVS write timeout.** See the [rescan contract](docs/ARCHITECTURE.md#controlled-rescan-and-physical-reset-flow)
  and [slot visibility after restart](docs/WORK_HISTORY.md#inventory-write-uncertainty).

## Build, target, and evidence

- **NFR-008/009, TEST-020, heap, stack, JSONL.** Use [build and monitor comparisons](CONTRIBUTING.md#build-and-monitor-comparisons)
  and the [resource analysis skill](.agents/skills/enenra-resource-analysis/SKILL.md) for experiments.

- **ESP-IDF, flash, toolchain, profiles.** Use the checked-in entry points and requirements in the
  [contributing guide](CONTRIBUTING.md) and [engineering baseline](docs/ENGINEERING_BASELINE.md#source-organization-and-build-profiles).
  Compare the running image ID with the build.
- **Short target check, browser fixture, sustained acceptance.** Search [Work History](docs/WORK_HISTORY.md)
  by task ID or date. Check which build and hardware each test covered.
