# ![Enenra](brand/readme.svg)

<p align="center">
  <strong>Firmware for a DIY indoor air quality monitor</strong>
</p>

<p align="center">
  <a href="STATUS.md"><img alt="Status: Alpha" src="https://img.shields.io/badge/Alpha-965b12"></a>
  <a href="https://github.com/immens/enenra/actions/workflows/ci.yml?query=branch%3Amaster"><img alt="CI on master" src="https://github.com/immens/enenra/actions/workflows/ci.yml/badge.svg?branch=master"></a>
  <a href="firmware/main/idf_component.yml"><img alt="ESP32-S3 with ESP-IDF" src="https://img.shields.io/badge/ESP32--S3-ESP--IDF-23434c"></a>
  <a href="LICENSE"><img alt="GPL-3.0-only" src="https://img.shields.io/badge/GPL--3.0--only-08776c"></a>
</p>

<p align="center">
  <a href="#hardware">Hardware</a> ·
  <a href="#build">Build</a> ·
  <a href="#first-boot">Setup</a> ·
  <a href="docs/README.md">Docs</a>
</p>

<p align="center">
  <a href="docs/images/panel.png"><picture>
    <source media="(max-width: 700px)" srcset="docs/images/panel.png" width="47%">
    <img src="docs/images/panel.png" width="23%" alt="Status showing Fair, high humidity and eight indoor readings">
  </picture></a>
  <a href="docs/images/panel-system.png"><picture>
    <source media="(max-width: 700px)" srcset="docs/images/panel-system.png" width="47%">
    <img src="docs/images/panel-system.png" width="23%" alt="System health, time, services and uptime">
  </picture></a>
  <a href="docs/images/panel-network.png"><picture>
    <source media="(max-width: 700px)" srcset="docs/images/panel-network.png" width="47%">
    <img src="docs/images/panel-network.png" width="23%" alt="Network connection, local address and Wi-Fi recovery">
  </picture></a>
  <a href="docs/images/panel-devices.png"><picture>
    <source media="(max-width: 700px)" srcset="docs/images/panel-devices.png" width="47%">
    <img src="docs/images/panel-devices.png" width="23%" alt="Devices with sensor models, health and I²C addresses">
  </picture></a>
</p>

Swipe left or right through four touchscreen pages. Live readings and three-hour
trends work without Wi-Fi.

The worst rating among enabled checks sets the [room condition](docs/SRS.md#76-indoor-environment-attention-model).
In the [simulator](#simulator) above, humidity (63.4%) explains the **Fair** rating even
though CO₂ is 642 ppm.
Enenra doesn't calculate an official AQI or check compliance with WHO guidelines.

Open the web interface on your LAN or the setup network. Select a time on any chart
to compare five-minute averages. In this simulation, CO₂ drops as PM2.5 peaks.

<p align="center">
  <a href="docs/images/history.png"><img src="docs/images/history.png" width="600" alt="Web history at 08:05. CO₂ has fallen to 759 ppm while PM2.5 has risen to 22.9 µg/m³."></a>
</p>

The station keeps up to 24 hours of history in RAM. A restart clears it.
For longer records, log the [MQTT feed](firmware/README.md#mqtt-telemetry) on another machine.
MQTT and outdoor weather are off by default.

> [!WARNING]
> Enenra is an experimental, uncertified monitor. Readings can be wrong or missing.
> Do not rely on it for safety, medical decisions, workplace exposure, emergencies,
> regulatory compliance or automatic control. Read the [full disclaimer](DISCLAIMER.md).

## Hardware

The breadboard prototype uses an AI-S3 board (ESP32-S3-WROOM-1-N16R8,
16 MiB flash, 8 MiB PSRAM) and a [3.5-inch Waveshare 29318 touchscreen](docs/HARDWARE_POC.md#connected-waveshare-29318-bring-up-wiring).

Wire the backlight to **GPIO18**. The Waveshare example uses GPIO6, which carries
the I²C sensor clock on this board.

### Supported sensors

The [default build](firmware/sdkconfig.defaults) includes all the drivers below.
Connect only the sensors you need. The firmware supports one device per driver family.
For example, SCD30 can run alongside one SCD4x, while BME280 and BMP280 share a
driver and only one can be used. If an SHT4x uses address `0x46`, set the BMP58x to
[`0x47`](docs/HARDWARE_POC.md#active-sensor-bus).

| [Sensors on I²C0](docs/HARDWARE_POC.md#active-sensor-bus) | Readings |
| --- | --- |
| SCD30, SCD40, SCD41, SCD42, SCD43 | CO₂, temperature and relative humidity |
| SPS30 | PM1, PM2.5, PM4 and PM10, particle counts and typical size |
| SGP30 | Total VOCs (TVOC) and equivalent CO₂ (eCO₂) |
| SGP40 | VOC index |
| SGP41 | VOC and NOx indices |
| SFA40 | Formaldehyde |
| SHT40, SHT41, SHT43, SHT45 | Temperature and relative humidity |
| BME280 | Pressure, temperature and relative humidity |
| BMP280, BMP580, BMP581 | Pressure and temperature |

The **VEML7700** measures ambient light for automatic brightness. It shares
[I²C1](docs/HARDWARE_POC.md#active-local-system-bus) with the touchscreen.

[Supported drivers](docs/SRS.md#61-driver-support-matrix) · [Tested hardware](docs/HARDWARE_POC.md#available-sensor-test-matrix) · [RGB indicator options](docs/HARDWARE_POC.md#diy-status-indicator)

<details>
<summary>Sensor selection and compensation</summary>

Tap a sensor in **Devices** for diagnostics. **Readings** shows the measurements
the station selected from that sensor.
Enenra reports the SHT40, SHT41, SHT43 and SHT45 as **SHT4x**, and the BMP580
and BMP581 as **BMP58x**.

In a [bench test](docs/WORK_HISTORY.md#physical-inventory-change), Enenra took
temperature readings from the BMP58x while the SHT4x was missing. After a rescan
and restart, the reconnected SHT4x supplied both temperature and humidity.

For [cross-sensor compensation](docs/ARCHITECTURE.md#recurring-sensor-and-data-flow),
an SCD41 can use pressure from a BMP58x to correct its CO₂ readings.
An SGP41 can use temperature and humidity from an SHT4x.

</details>

## Build

Clone the repository or extract the source ZIP. Run the commands below from the
directory containing `tools/` and `firmware/`.

Install the [pinned ESP-IDF release](firmware/main/idf_component.yml) for `esp32s3`,
Git, CMake, Ninja and [a supported Node.js version](firmware/web/package.json) with npm.
The first build downloads firmware components and Web dependencies.

<details>
<summary>Install ESP-IDF on macOS with Homebrew</summary>

```sh
brew tap espressif/eim
brew trust espressif/eim
brew install eim cmake
eim install -i "$(./tools/idf.sh --pinned-version)" -t esp32s3 -n true --do-not-track true --cleanup true
```

</details>

`./tools/idf.sh` checks the SDK version and runs `idf.py`. If you installed ESP-IDF
outside the default Espressif Installation Manager directory, activate the release
shown by `./tools/idf.sh --pinned-version` first. PlatformIO is unsupported.

```sh
./tools/idf.sh --version
./tools/idf.sh build
```

### Simulator

To run the [touchscreen simulator](firmware/ui_simulator/README.md) without a board,
install SDL2 and `pkg-config`. If you skipped the firmware build, run
`./tools/idf.sh reconfigure` once to fetch LVGL.

```sh
./tools/display-simulator.sh run
```

## First boot

> [!IMPORTANT]
> The default build stores settings and credentials in [unencrypted flash](firmware/README.md#project-nvs-protection-profiles).
> Use test credentials on a trusted network.

Replace `PORT` with the new board's USB serial port.

```sh
./tools/idf.sh -p PORT flash monitor
```

1. Check **Devices** on the touchscreen. Enenra saves this sensor list on first boot.
2. Open **Network → Wi-Fi setup**. Use the password on the screen to join the
   temporary network, then open the displayed address in a browser.
3. Set a device password in **Settings**. Under **Wi-Fi**, connect the station to
   a 2.4 GHz network. Open its new address from the same network.

Power off before adding or replacing sensors. On the next boot, open
**Diagnostics → Technical details → Rescan hardware** in the browser.
Review the sensor list before accepting it.

## Development

The firmware uses C++20 with exceptions and RTTI disabled. The
[host tests](firmware/tests/host/README.md) run the firmware's sensor drivers,
source selection and room assessments without a board.

```sh
./tools/check-host.sh normal
./tools/check-host.sh sanitized
```

The `sanitized` run adds AddressSanitizer and UndefinedBehaviorSanitizer.
For the repository checks below, use a Git clone. Save local changes to
`firmware/sdkconfig` before using `--clean`, which restores the project defaults.

| [Checks](CONTRIBUTING.md#required-checks) | Command |
| --- | --- |
| Routine changes | `./tools/check.sh quick` |
| Changes across components | `./tools/check.sh full` |
| Clean build and size report | `./tools/check.sh full --clean` |
| Protected storage | `./tools/check-protected-target.sh clean` |

Run both clean builds before [release sign-off](CONTRIBUTING.md#required-checks).

AI agents design, write and test the firmware and web interface. The maintainer
[decides what to build](AGENTS.md#authority) and tests the physical station.

[Source map](firmware/README.md) · [Architecture](docs/ARCHITECTURE.md) · [Design decisions](docs/DECISIONS.md) · [Test results](docs/WORK_HISTORY.md)

[Contributing](CONTRIBUTING.md) · [Adding a sensor](docs/DRIVER_INTEGRATION.md) · [Updating dependencies](CONTRIBUTING.md#updating-dependencies) · [Target diagnostics](CONTRIBUTING.md#target-diagnostics)

## License

Copyright 2026 Enenra contributors

Enenra's original firmware, web app, tools, tests, artwork and documentation are licensed
under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`).
Commercial use and modification are welcome. If you distribute a modified version,
keep the covered work under GPLv3. If you distribute binaries, provide the corresponding
source as described in section 6. [Third-party materials](THIRD_PARTY_NOTICES.md)
retain their own licenses.

The GPL covers Enenra's weather adapters. [Open-Meteo](https://open-meteo.com/en/terms),
[WeatherAPI.com](https://www.weatherapi.com/terms) and
[Yandex Weather](https://yandex.ru/legal/apib2c_weather_agreement/ru/) each set their
own terms for API access and use of their data.

Enenra is provided **as is, without warranty**. See sections 15–17 of the
[license](LICENSE) and the [safety and use disclaimer](DISCLAIMER.md).
