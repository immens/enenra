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
