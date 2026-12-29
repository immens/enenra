# Firmware source map

Run the [build commands](../README.md#build) from the repository root.
The scripts in `tools/` select `firmware/`, the only ESP-IDF project in this repository.

```text
CMakeLists.txt, sdkconfig.defaults, partitions.csv
    ESP-IDF project, maintained target defaults, and flash ownership
main/
    app_main.cpp             minimal process entry point
    station/                 product composition, startup/discovery, scheduler, and fixed profile data
    platform/                ESP-IDF adapters for I2C, NVS, credentials, time, weather, display, network, Web and MQTT
    platform/diagnostics/    target resource capture, build identity and UTC timestamp generator
    diagnostics/             shared cycle-log layout
core/
    enenra_core/             mandatory hardware-independent contracts and processing
evaluators/
    absolute_humidity/       stateless vendor-neutral derived-metric leaf, consumer-gated in target graph
shared/
    binary_codec/            bounded little-endian byte cursors for persisted records
    json_codec/              allocation-free complementary JSON reader/writer
services/
    network_service/         mandatory host-testable network configuration/runtime policy
    owner_auth/              owner-credential policy and codec
    system_location/         shared location configuration and validation
    system_time/             UTC wall clock, IANA catalogue, and time-zone configuration
    trend_history/           mandatory fixed 24-hour volatile canonical-metric ring
    weather_service/         bounded weather state and private forecast provider protocols
presentation/
    brightness/              shared LCD and RGB settings, schedule and ambient-light policy
    design_tokens/           shared screen palette and deterministic token generation
    icons/                   selected SVG sources, semantic catalogue and host-only rasterization
    environment_summary/     metric presentation catalogue and summary selection for display and Web
    display/                 shared LVGL portrait UI and display view projection
    rgb_status/              mandatory presentation projection and physical RGB adapter
    mqtt_telemetry/          mandatory runtime-optional complete-state MQTT projection and pacing
    web_status/              mandatory host-tested JSON projection and target-neutral Web seam
drivers/
    common/sensirion_i2c/    shared Sensirion word/CRC protocol support used only by drivers
    <family>/                optional environmental sensor providers, protocols and drivers
    veml7700/                optional local ambient-light peripheral on the touch bus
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

The [protected-storage check](../tools/check-protected-target.sh) builds the HMAC path with
the maintained driver selection in [sdkconfig.defaults](sdkconfig.defaults). Local ordinary
builds can override the driver selection. Both profiles include networking, history and Web.
The network adapter manages ESP-IDF's default `nvs` partition and selects `WIFI_STORAGE_RAM`
for the Wi-Fi driver. The station persists its accepted network settings in `enenra_data`.

## Local Web application and API

The Web service uses networking, in-memory history and the ESP-IDF HTTP adapter in
`main/platform/web/`. Reads and protected changes share a [private API](../docs/WEB_API.md).
Client sources are in `web/`. Git ignores Vite output, npm packages and generated C++ arrays.

When captive access is active, the network adapter advertises the AP as DNS and services a bounded
wildcard IPv4 responder from the shared network loop. The Web adapter redirects unknown non-API
GETs without a body on the AP address to its HTTP root. The same paths on the station address
return 404. HTTPS traffic is untouched. Client auto-opening is
best effort, while the AP address remains the supported fallback.

Run the focused Web gate from the repository root to verify types and reproducible assets:

```sh
./tools/check-web-assets.sh
```

The ordinary and protected-storage builds both link the Web service and HTTP adapter.

## MQTT telemetry

The connected build always includes `presentation/mqtt_telemetry` and the ESP-MQTT adapter in
`main/platform/mqtt_adapter`. MQTT is off by default. Enable it in settings. The state machine
encodes only complete `StationModel` snapshots as JSON. It uses a monotonic
clock, groups significant changes over five seconds and sends only the latest snapshot on
reconnect. Broker activity waits for usable station IP and valid shared UTC.
The target adapter owns the pinned official component and MQTT
session/QoS/Last-Will operations. The 12 KiB encoding scratch and the 12 KiB worker handoff buffer are
statically placed in PSRAM. Control state, credentials, and event handling remain internal.

Web Settings owns the write-only broker password. The `mqtt` section of `/api/diagnostics/overview`
exposes secret-free runtime state and counters. MQTT publishes no commands,
per-metric topics, configuration, offline history, or Home Assistant Discovery in the current profile.
