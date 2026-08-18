# PoC hardware profile

Status: draft implementation record

Last updated: 2026-08-18

The hardware list includes open choices. See `SRS.md` for requirements.

## Reference controller

| Item | PoC selection |
|---|---|
| MCU module | ESP32-S3-WROOM-1-N16R8 |
| Flash | 16 MiB Quad SPI |
| PSRAM | 8 MiB Octal SPI |
| Development carrier | Generic DevKitC-style carrier visible in the supplied hardware photo; exact vendor/revision is not established |
| Framework | ESP-IDF v6.0.2 |
| Power | Stationary USB power |
| Mechanical setup | Open breadboard/development bench; no enclosure |

The N16R8 memory configuration is confirmed by the [official Espressif module datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf). The auxiliary ESP32-S3 Super Mini visible in the photo may be used for an isolated experiment, but it is not a required PoC build target and shall not acquire its own supported board profile without a concrete need.

## Temporary display and input

| Item | PoC selection |
|---|---|
| Product reference | [AliExpress item 1005001999296476, selected SKU 12000018365356573](https://aliexpress.ru/item/1005001999296476.html?sku_id=12000018365356573) |
| Display controller | ILI9488 |
| Size and resolution | 3.5 inch, 480 × 320 pixels |
| Display interface | SPI |
| Role | Temporary PoC display; later replacement is expected |
| Touch | Integrated into the display module |
| Touch controller/type | XPT2046 resistive touch controller, confirmed by the project owner |
| Touch interface | SPI; exact CS/IRQ pins and sharing with the display bus remain to be recorded |
| Touch calibration | Raw-coordinate transform, orientation mapping, calibration method, and persistence remain to be selected (`Q-HW-014`) |
| microSD socket | Present on the module; not required by PoC scope |

Display, touch, and UI layout shall be separated so that replacing this module does not affect sensor, metric, evaluator, or screen-model contracts.

## Sensor bus topology

- One shared I2C bus is used for the PoC sensor set.
- Sensors are connected before power-up; runtime hot-plug support is not required.
- Multiple physical instances of the same sensor model are not required for PoC.
- Different supported sensor models, including SCD30 and SCD41, may coexist on the development bus when their addresses do not conflict.
- GPIO assignments, bus clock, timeout, pull-up ownership, and any software bus-recovery sequence shall be selected and recorded in the board profile before hardware bring-up.
- Per-sensor power switching and multiplexers are not part of the current hardware.

## Available sensor test matrix

The table lists hardware available for compatibility tests. There is no production BOM. Each run can use a subset.

| Device | Availability | PoC role / identification note |
|---|---|---|
| Sensirion SCD41 | Confirmed | First real sensor walking skeleton; true CO2, temperature, and relative humidity |
| Sensirion SCD30 | Confirmed | Alternative true-CO2 implementation and overlapping-source test coverage |
| Sensirion SPS30 | Confirmed | Particulate-matter driver and hardware acceptance coverage |
| Sensirion SGP30 | Confirmed | TVOC and equivalent-CO2 driver coverage; equivalent CO2 must remain distinct from measured CO2 |
| Bosch BME280/BMP280-family breakout | Confirmed | The breakout marking and photograph do not identify the fitted die. Bring-up shall read and validate the Bosch chip ID; humidity is exposed only when the device is positively identified as BME280. |

Before accepting an I2C board profile, record each breakout's supply/logic-voltage assumptions and on-board pull-ups, then measure or calculate the effective parallel pull-up resistance for the populated bus. Start with conservative bus timing and raise the clock only after the full populated topology is stable.

## Configuration and development access

The project owner has no required PoC configuration surface yet. The working default, pending implementation selection, is:

- Kconfig and a checked-in board profile for hardware/build selections;
- a minimal touch UI for runtime settings that a device user genuinely needs;
- USB serial console for developer diagnostics;
- no web UI dependency in PoC.

USB flashing, monitoring, and recovery shall use the capabilities actually exposed by the selected carrier. A custom USB application protocol or DFU mode is not required merely because the ESP32-S3 can support one.

## Remaining bring-up selections

These are engineering tasks, not unanswered product-concept questions:

1. Record the exact carrier/revision or a verified GPIO availability table.
2. Assign non-conflicting SPI, touch, I2C, backlight, and optional interrupt GPIOs.
3. Verify XPT2046 CS/IRQ wiring and select the calibration/orientation procedure and storage policy.
4. Select safe SPI/I2C clocks and timeouts from the module/sensor specifications and bench tests.
5. Record which USB connector/path provides flashing and serial monitoring.
6. Decide whether the on-board RGB LED is debug-only or unused; it is not currently a product status indicator.
7. Read the Bosch sensor chip ID and record whether the available breakout contains BME280 or BMP280.
