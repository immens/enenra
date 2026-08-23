# Project status

Last updated: 2026-08-23

Stage: phase 7 implementation

Active item: none. `CFG-REGISTRY-01` is complete; the next connected-product prerequisite remains to be
selected.

## Current outcome

The project is now **Enenra — Indoor environment monitoring station**. Current source namespaces and
includes, Kconfig/build identifiers, component and test names, firmware artifacts, NVS namespace, and
project-data partition label use `enenra`. Stable `AQI-*` requirement IDs and archived/historical evidence
remain unchanged. The former `aqi_inventory` namespace has no compatibility alias: the renamed firmware
performs a fresh inventory enrollment while old records remain inert until project storage is erased.

The station-owned `overall_attention` is named **Room condition** and is explicitly not AQI/IAQI or a WHO
result. GO IAQS and pollutant-specific WHO AQG comparisons remain optional external projections that
cannot affect canonical data or Room condition and cannot be labelled until exact versioned contracts are
accepted under `Q-REF-001`.

The owner has promoted Wi-Fi, a local Web interface, MQTT telemetry, and external weather from deferred
PoC candidates into the next connected standalone product iteration. The device remains fully useful
offline. Local display remains the primary glance-oriented presentation and exposes only bounded local
controls/diagnostics, while one local Web application becomes the complete configuration client plus a
read-only main-status projection. It is served unchanged through LAN or captive access so the product
remains fully configurable with no external network. Ordinary/expert Web modes are progressive disclosure,
not separate authorization roles. The connected requirements baseline is complete; no networking
implementation or target security provisioning has started.

`SYSTEM-CONTROL-01` is complete. One fixed-capacity `SystemControl` contract holds a rescan proposal and
typed state/results without owning I2C, NVS, presentation, or scheduling. The station task quiesces the
pipeline, scans all compiled providers, keeps changed hardware non-authoritative until explicit verified
A/B acceptance, and uses restart to rebuild one coherent topology after accept/reject/unchanged/failure.
Confirmed factory reset closes and erases only project-owned `enenra_data`, then restarts. The command path is
dormant until a future local system/diagnostics input adapter invokes it.

The maintained sensor set, source-range semantics, inventory/control contracts, temporary 25-column OLED,
and RGB output remain complete and verified. Current details and historical evidence live in the task
archive rather than this disposable status summary.

`CFG-REGISTRY-01` is complete. One fixed-capacity, presentation-independent configuration registry and
service validates exact setting descriptors, applies live updates, rolls back failed persistence, and
stores one complete versioned CRC record in project NVS. The first concrete setting is the optional RGB
`indicator.brightness_level` with semantic values `off`, `dim`, `normal`, and `bright`. Each level uses a
directly calibrated palette/curve before interpolation; percentage post-scaling is gone. RGB-off builds
remove the descriptor, capacity, and linked configuration path. First boot persists defaults; later boots
load the stored generation; corrupt or incompatible storage produces explicit safe defaults without
destroying diagnostic evidence.

The established station path remains otherwise unchanged: fixed-capacity orchestration publishes
complete `StationModel` generations with canonical metrics, derived/input feedback, evaluator attention,
and independent accepted-device health. Final display/input remains deferred under the existing hardware/UI
questions. RGB current-state output remains owner-accepted and reopens only for a correlated defect.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3 target, project C++20 without exceptions or RTTI.
- Reference controller: ESP32-S3-WROOM-1-N16R8 on the AI-S3/DevKitC-1-compatible carrier.
- Physically observed sensors: SCD41, SCD30, BME280, SGP30, and SPS30 on I2C0 GPIO5/GPIO6.
- Supported software families/products: SCD40/SCD41/SCD42/SCD43, SCD30, BME280/BMP280, SGP30, SPS30.
- Local-system I2C1 is active on GPIO15/GPIO7 at 400 kHz for the temporary OLED; RTC remains pending.
- Maintained storage layout: separate system/project NVS, OTA metadata, coredump reserve, and two 4 MiB
  application slots.
- Fresh default image: 295,728 bytes, up 3,552 bytes from the preceding 292,176-byte baseline; 93% of each
  4 MiB application slot remains free. No-sensors/RGB-off remains 134,368 bytes. The enabled
  dependency-closure delta is 161,360 bytes; disabled images contain no sensor-driver/configuration symbols.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on `Q-HW-005`/`Q-HW-008`; endpoint profiles are not the final populated-bus
  electrical/timing/recovery contract.
- RTC implementation remains blocked on physical `Q-HW-014` acceptance of the delivered module.
- Final display/input hardware and runtime remain unselected; the SSD1306 adapter is temporary.
- The remaining network, Web, MQTT, weather, time/display, and evaluator setting registry remains open
  under `Q-CFG-002`/`Q-CFG-005`; only indicator brightness is accepted for the current slice.
- Release still requires final actual-assembly evidence, resource reserves, and a 72-hour run.

## Current validation

- `./tools/check.sh quick` passes all 18 host executables, all five optional-driver integration checks,
  formatting, embedded/context policy, shell syntax, and patch whitespace.
- `./tools/check.sh full` passes normal and sanitized host tests, Clang-Tidy, fresh default/no-sensors
  target builds, capacity derivation, and the resource report. The generated application is `enenra`, its
  artifacts are `enenra.bin`/`enenra.elf`/`enenra.map`, and the partition table contains `enenra_data`.
- SPS30 protocol/driver tests cover exact accuracy thresholds, unchanged value propagation, warning
  suppression and recurrence, absence of recovery for accepted degraded output, and retained recovery for
  hard failures. Aggregator/evaluator tests cover common-domain rejection and degraded numeric propagation.
- Native-USB target verification passes with the current 295,728-byte image. On clean project storage,
  configuration defaults persist as generation 1 before RGB initialization; after reset, the same record
  loads as stored and applies `brightness_level=3`. The Enenra inventory namespace is now `enenra_inv`
  because the earlier renamed spelling exceeded ESP-IDF's 15-character NVS namespace limit; compile-time
  checks protect both configuration and inventory namespace/key lengths. Inventory generation 1 then
  reconciles 5/5 exact matches, the OLED initializes at 400 kHz, and all five sensor paths start without a
  storage, watchdog, or reboot fault.

## Exact next action

Select the next bounded connected-product prerequisite. The recommended next task is to resolve the
minimum security/bootstrap and UI-stack decisions needed for the first Wi-Fi/local-Web vertical slice;
implementation must still exclude real saved secrets until the protected-at-rest release profile is
accepted. RTC work remains blocked on the delivered module.
