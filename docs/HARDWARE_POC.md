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
| Development carrier | AI-S3 dual-USB development board, identified by the owner as ESP32-S3-DevKitC-1 header compatible |
| Framework | ESP-IDF v6.0.2 |
| Power | Stationary USB power |
| Mechanical setup | Open breadboard/development bench; no enclosure |

The N16R8 memory configuration is confirmed by the [official Espressif module datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf). Carrier evidence comes from the [AI-S3 board directory](https://github.com/Xylopyrographer/BitsNThings/tree/main/AI-S3%20ESP32-S3%20Dev%20Board), including its published pinout and schematic. The auxiliary ESP32-S3 Super Mini visible in the photo may be used for an isolated experiment, but it is not a required PoC build target and shall not acquire its own supported board profile without a concrete need.

### Verified carrier constraints

- The [AI-S3 schematic](https://github.com/Xylopyrographer/BitsNThings/blob/main/AI-S3%20ESP32-S3%20Dev%20Board/AI-S3%20ESP32-S3%20Dev%20Board%20Schematic.pdf) exposes native ESP32-S3 USB D- and D+ on GPIO19 and GPIO20 respectively, and a separate CH343P USB-to-UART path on UART0 GPIO43/GPIO44. These four GPIOs are reserved by the reference profile.
- GPIO0, GPIO3, GPIO45, and GPIO46 are ESP32-S3 strapping pins and are not assigned to PoC peripherals, following the [official ESP32-S3 GPIO restrictions](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32s3/api-reference/peripherals/gpio.html).
- GPIO35, GPIO36, and GPIO37 are not assigned because the N16R8 module uses octal PSRAM and these pins are part of the in-package memory interface, as documented by the [ESP32-S3-DevKitC-1 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
- GPIO39 through GPIO42 are left available for JTAG/debug rather than consumed by the first breadboard map.
- The AI-S3 [published pinout](https://github.com/Xylopyrographer/BitsNThings/blob/main/AI-S3%20ESP32-S3%20Dev%20Board/AI-S3%20ESP32-S3%20Dev%20Board%20Pinout.jpg) labels the on-board RGB data connection as GPIO47, while the published schematic connects the WS2812B data input to GPIO48. Both pins remain unassigned until the actual board is probed; `Q-HW-013` remains open.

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
| Touch interface | SPI; proposed to share SPI2 signals with the display and use separate CS/IRQ pins, pending owner/bench acceptance |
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

## Proposed PoC wiring profile

The following map is a review proposal, not yet an accepted or bench-verified board profile. It preserves native USB, UART0, strapping, octal-PSRAM, debug, and the ambiguous RGB pins while keeping the display and touch on one SPI2 bus.

The table is keyed by the display PCB silkscreen. The pin numbers follow the documented 14-pin interface for the matching [LCDWiki MSP3520 ILI9488/XPT2046 module family](https://www.lcdwiki.com/index.php?title=3.5inch_SPI_Module_ILI9488_SKU%3AMSP3520); verify each silkscreen label before applying power rather than relying on header position alone. That source specifies a 3.3–5 V module supply and 3.3 V logic.

### Display module to AI-S3 connection

Use the labels printed beside the AI-S3 contacts, as shown in the owner-provided [AI-S3 pinout](https://github.com/Xylopyrographer/BitsNThings/blob/main/AI-S3%20ESP32-S3%20Dev%20Board/AI-S3%20ESP32-S3%20Dev%20Board%20Pinout.jpg). A numeric board label such as `10` denotes GPIO10. Positional header numbering is intentionally not used below.

| Display pin | Display label | AI-S3 contact marking | Firmware signal | Purpose / note |
|---:|---|---|---|---|
| 1 | `VCC` | `5V` | — | Module power. Use the AI-S3 USB 5 V rail; do not load its 3.3 V regulator with the display. |
| 2 | `GND` | `G` / `GND` | — | Common ground; this connection is mandatory. |
| 3 | `CS` | `10` | `GPIO10` | ILI9488 chip select, active low. |
| 4 | `RESET` / `RST` | `14` | `GPIO14` | ILI9488 hardware reset, active low. |
| 5 | `DC` / `RS` | `9` | `GPIO9` | ILI9488 command/data selection. |
| 6 | `SDI(MOSI)` | `11` | `GPIO11` | SPI2 controller-to-display data. |
| 7 | `SCK` | `12` | `GPIO12` | SPI2 clock; a separate wire from display pin 10 terminates on this same AI-S3 contact. |
| 8 | `LED` / `BL` | `3V3` | — | Always-on backlight for the confidence spike. Either of the two adjacent `3V3` contacts may be used; do not connect directly to GPIO21. |
| 9 | `SDO(MISO)` | **do not connect** | **NC** | Leave physically disconnected. The PoC uses write-only LCD transactions and follows the [ILI9488 shared-bus warning in TFT_eSPI](https://github.com/Bodmer/TFT_eSPI/blob/master/User_Setup.h) to avoid display/touch MISO contention. |
| 10 | `T_CLK` | `12` | `GPIO12` | XPT2046 clock, shared with ILI9488 `SCK`. |
| 11 | `T_CS` | `8` | `GPIO8` | XPT2046 chip select, active low. |
| 12 | `T_DIN` | `11` | `GPIO11` | XPT2046 input, shared with ILI9488 `SDI(MOSI)`. |
| 13 | `T_DO` | `13` | `GPIO13` | XPT2046 output; the only device connected to SPI2 MISO. |
| 14 | `T_IRQ` | `7` | `GPIO7` | XPT2046 touch interrupt, active low. |

`SCK` and `T_CLK` therefore require two display-side wires that meet at the AI-S3 contact marked `12`. `SDI(MOSI)` and `T_DIN` likewise require two wires that meet at the contact marked `11`. Do not bridge display pin 9 (`SDO`) to touch pin 13 (`T_DO`). Keep every separate microSD-header signal disconnected for the PoC.

GPIO21 remains reserved for possible later backlight PWM through a suitable transistor/driver; it has no connection in the confidence-spike wiring above.

### Sensor-bus connection

| Function | Connect to AI-S3 |
|---|---|
| I2C SDA | `GPIO5` |
| I2C SCL | `GPIO6` |

The proposed default developer path is the CH343P USB-to-UART connector for flashing, serial monitoring, and recovery, while leaving the native USB connector available for ESP32-S3 USB Serial/JTAG experiments or fallback recovery. The physical connector identification and both recovery paths still require a bench check before `Q-HW-011` is closed.

## Remaining bring-up selections

These are engineering tasks, not unanswered product-concept questions:

1. Approve or revise the proposed display/touch and I2C connections, then verify them on the breadboard.
2. Verify safe initial SPI/I2C clocks, timeouts, and populated-bus pull-up resistance.
3. Select the XPT2046 calibration/orientation procedure and storage policy.
4. Verify which physical USB connector is the CH343P UART path and demonstrate flashing, monitoring, and ROM recovery.
5. Probe whether the on-board RGB LED is connected to GPIO47 or GPIO48, then decide whether it is debug-only or unused; it is not currently a product status indicator.
6. Read the Bosch sensor chip ID and record whether the available breakout contains BME280 or BMP280.
