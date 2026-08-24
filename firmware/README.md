# Firmware source map

This directory is the repository's single ESP-IDF project. Use the root `tools/` wrappers; they select
this project automatically, so contributors and coding agents do not need to change directory or maintain
a second command graph.

```text
CMakeLists.txt, sdkconfig.defaults, partitions.csv
    ESP-IDF project, maintained target defaults, and flash ownership
main/
    app_main.cpp             minimal process entry point
    station/                 product composition, startup/discovery, scheduler, and fixed profile data
    platform/                private ESP-IDF I2C/NVS, physical-output, and network adapters
    diagnostics/             target-only resource diagnostics and shared cycle-log layout
components/
    enenra_core/                mandatory hardware-independent contracts and processing
    sensirion_i2c/           shared Sensirion word/CRC protocol support
    rgb_status/              optional presentation projection and physical RGB adapter
    ssd1306_summary/         optional temporary 128x64 summary/bootstrap projection
    network_service/         optional host-testable network configuration/runtime policy
drivers/<family>/            optional sensor-family components and private protocol/runtime code
profiles/                    additive maintained Kconfig variants
tests/host/                  host graph using the same core, protocol, driver, and projection sources
```

The directory names describe ownership, not call order. Runtime data flow and concrete class relationships
are documented in [`../docs/ARCHITECTURE.md`](../docs/ARCHITECTURE.md); driver addition touchpoints are in
[`../docs/DRIVER_INTEGRATION.md`](../docs/DRIVER_INTEGRATION.md).

Do not create a new top-level component root merely to mirror a C++ namespace. Mandatory reusable code,
optional device families, presentation components, product composition, and target adapters already have
distinct build/dependency boundaries above. Split a file only when the extracted unit has a cohesive owner
or reduces cross-concern context without exposing private state or adding runtime indirection.

## Project NVS protection profiles

The default development image opens `enenra_data` as plaintext and must not be used to claim at-rest
credential protection. `ENENRA_STORAGE_HMAC_PROTECTION=y` compile-selects the fail-closed protected path;
`ENENRA_STORAGE_HMAC_KEY_ID=0..5` identifies a key that must already exist as a read-protected `HMAC_UP`
eFuse key. The firmware verifies and consumes that key but never creates or writes one. The maintained
all-optional profile selects key ID 0 only to compile and link this path; do not treat that profile as a
provisioning command or flash it to an unprovisioned board expecting storage to open.

Production block selection, owner-run irreversible provisioning, project-data erase/enrollment, and
readout evidence remain `Q-SEC-003`. Until that procedure is accepted, use only compile checks and never
persist a real credential. Confirmed factory reset always erases `enenra_data` only; it cannot reset or
replace an eFuse key.
