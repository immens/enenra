# Third-party notices

Last reviewed: 2026-08-21

This file records third-party software that is incorporated into this repository or is a pinned direct
build/runtime dependency. It does not relicense that material. The corresponding upstream or retained
license terms govern each item. See the [project license](README.md#license) for Enenra's own work.

## ESP-IDF 6.0.2

- **Use:** external target SDK, build framework, and runtime dependency.
- **Source:** <https://github.com/espressif/esp-idf/tree/v6.0.2>
- **Pin:** `firmware/main/idf_component.yml` and `firmware/dependencies.lock` require exactly `6.0.2`.
- **Location:** installed separately; ESP-IDF source is not vendored in this repository.
- **Terms:** the ESP-IDF top-level distribution uses the Apache License 2.0, while included components
  may carry their own license notices. See the
  [upstream ESP-IDF 6.0.2 license file](https://github.com/espressif/esp-idf/blob/v6.0.2/LICENSE) and the
  license metadata/notices accompanying the installed SDK and its components.

## doctest 2.5.3

- **Use:** host-test-only single-header test framework; absent from the ESP32 target graph.
- **Source:** <https://github.com/doctest/doctest/tree/v2.5.3>
- **Pin and integrity:** [`firmware/tests/host/third_party/doctest/README.md`](firmware/tests/host/third_party/doctest/README.md)
  records the release and file hashes.
- **License:** MIT; the required text is retained in
  [`firmware/tests/host/third_party/doctest/LICENSE.txt`](firmware/tests/host/third_party/doctest/LICENSE.txt).
- **Copyright:** Copyright (c) 2016-2023 Viktor Kirilov.

## Bosch Sensortec BME280 SensorAPI-derived formulas

- **Use:** BME280/BMP280 calibration and compensation formulas adapted in the optional `bme280_bmp280`
  driver; no Bosch type is exposed through the project core contracts.
- **Source:** Bosch Sensortec BME280 SensorAPI, as recorded in
  [`firmware/drivers/bme280_bmp280/README.md`](firmware/drivers/bme280_bmp280/README.md).
- **License:** BSD-3-Clause; the required attribution and disclaimer are retained in
  [`firmware/drivers/bme280_bmp280/LICENSE-BOSCH-SENSORAPI`](firmware/drivers/bme280_bmp280/LICENSE-BOSCH-SENSORAPI).
- **Copyright:** Copyright (c) 2020 Bosch Sensortec GmbH. All rights reserved.

## Maintenance rule

When third-party code is added, removed, or updated, the same change shall update this register, retain
the required license/notice text, record a reproducible version or source pin, and keep the material
outside the firmware graph when it is development-only. Manufacturer datasheets and external projects
used only as implementation or product research are references, not incorporated software, and are not
listed here unless their material is copied or distributed with the project.
