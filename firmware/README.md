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
    platform/                private ESP-IDF I2C/NVS/physical adapters plus target network/Web/MQTT components
    diagnostics/             target-only resource diagnostics and shared cycle-log layout
core/
    enenra_core/             mandatory hardware-independent contracts and processing
evaluators/
    absolute_humidity/       stateless vendor-neutral derived-metric leaf, consumer-gated in target graph
shared/
    json_codec/              allocation-free complementary JSON reader/writer
services/
    network_service/         mandatory host-testable network configuration/runtime policy
    owner_auth/              owner-credential policy and codec
    system_location/         shared location configuration and validation
    system_time/             UTC wall clock, IANA catalogue, and time-zone configuration
    trend_history/           mandatory fixed 24-hour volatile canonical-metric ring
    weather_service/         bounded weather state and private forecast provider protocols
presentation/
    design_tokens/           shared screen palette and deterministic token generation
    icons/                   selected SVG sources, semantic catalogue and host-only rasterization
    display/                 shared LVGL portrait UI and display view projection
    rgb_status/              mandatory presentation projection and physical RGB adapter
    mqtt_telemetry/          mandatory runtime-optional complete-state MQTT projection and pacing
    ssd1306_summary/         optional temporary 128x64 summary/bootstrap projection
    web_status/              mandatory host-tested JSON projection and target-neutral Web seam
drivers/
    common/sensirion_i2c/    shared Sensirion word/CRC protocol support used only by drivers
    <family>/                optional sensor-family components and private protocol/runtime code
web/                         pinned Preact/uPlot sources and deterministic embed generator
profiles/                    additive maintained Kconfig variants
tests/host/                  host graph using the same core, protocol, driver, and projection sources
```

The directory names describe ownership, not call order. Runtime data flow and concrete class relationships
are documented in [`../docs/ARCHITECTURE.md`](../docs/ARCHITECTURE.md); driver addition touchpoints are in
[`../docs/DRIVER_INTEGRATION.md`](../docs/DRIVER_INTEGRATION.md).

Do not create another top-level source root merely to mirror a C++ namespace. Core, shared infrastructure,
services, presentation, optional device families, product composition, and target adapters already have
distinct build/dependency boundaries above. Split a file only when the extracted unit has a cohesive owner
or reduces cross-concern context without exposing private state or adding runtime indirection.

## Project NVS protection profiles

The default development image opens `enenra_data` as plaintext and must not be used to claim at-rest
credential protection. `ENENRA_STORAGE_HMAC_PROTECTION=y` compile-selects the fail-closed protected path;
`ENENRA_STORAGE_HMAC_KEY_ID=0..5` identifies a key that must already exist as a read-protected `HMAC_UP`
eFuse key. The firmware verifies and consumes that key but never creates or writes one. The maintained
protected-storage profile selects key ID 0 only to compile and link this path; do not treat that profile as a
provisioning command or flash it to an unprovisioned board expecting storage to open.

Production block selection, owner-run irreversible provisioning, project-data erase/enrollment, and
readout evidence remain `Q-SEC-003`. Until that procedure is accepted, do not designate a credential-bearing
build as a maintained release. An explicitly plaintext local-development build may persist development
credentials and may be shared as a development artifact, but it provides no at-rest secret protection.
Confirmed factory reset always erases `enenra_data` only; it cannot reset or replace an eFuse key.

Both builds include networking, history and the Web app. Development builds use plaintext
project NVS. The release build uses HMAC protection. The network adapter manages ESP-IDF's default `nvs` partition for
Wi-Fi. Project settings stay in a separate partition.
`protected-storage` verifies the security path. `no-sensors` verifies only sensor-driver/OLED exclusion
and derived sensor capacity; neither is a user-facing product variant.

## Local Web application and API

The Web service uses networking, in-memory history and the ESP-IDF HTTP adapter in
`main/platform/web/`. Reads and protected changes share a [private API](../docs/WEB_API.md).
Client sources are in `web/`. Git ignores Vite output, npm packages and generated C++ arrays.

When captive access is active, the network adapter advertises the AP as DNS and services a bounded
wildcard IPv4 responder from the shared network loop. The Web adapter redirects otherwise unknown HTTP
paths to `/`; it does not intercept HTTPS or add a second provisioning server. Client auto-opening is
best effort, while the AP address remains the supported fallback.

Run the focused Web gate from the repository root to verify types and reproducible assets:

```sh
./tools/check-web-assets.sh
```

The default, no-sensors and protected-storage builds all link the Web service and HTTP adapter.
The last build also checks that they link with HMAC-backed storage.

## MQTT telemetry

The connected build always includes `presentation/mqtt_telemetry` and the ESP-MQTT adapter in
`main/platform/mqtt_adapter`. MQTT is off by default. Enable it in settings. The state machine
encodes only complete `StationModel` snapshots as JSON. It uses a monotonic
clock, groups significant changes over five seconds and sends only the latest snapshot on
reconnect. Broker activity waits for usable station IP and valid shared UTC.
The target adapter owns the pinned official component and MQTT
session/QoS/Last-Will operations. The 12 KiB encoding scratch and the 12 KiB worker handoff buffer are
statically placed in PSRAM. Control state, credentials, and event handling remain internal.

The local Web Settings page owns the write-only broker-password interaction, while
`/api/diagnostics/mqtt` exposes only secret-free runtime state and counters. MQTT publishes no commands,
per-metric topics, configuration, offline history, or Home Assistant Discovery in the current profile.
