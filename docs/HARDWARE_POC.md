# PoC hardware profile

Status: active sensor-first reference profile

Last updated: 2026-12-29

Use this profile for wiring and identification. The [SRS](SRS.md) defines requirements.

## Reference controller

| Item | PoC selection |
|---|---|
| MCU module | ESP32-S3-WROOM-1-N16R8 |
| Flash | 16 MiB Quad SPI |
| PSRAM | 8 MiB Octal SPI at 80 MHz |
| Development carrier | AI-S3 dual-USB development board, identified by the owner as ESP32-S3-DevKitC-1 header compatible |
| Framework | Native ESP-IDF pinned in the firmware manifest (`DEC-217`) |
| Power | Stationary USB power |
| Mechanical setup | Open breadboard/development bench; no enclosure |
| Current presentation | On-board RGB and Waveshare 29318 LCD with touch. Physical acceptance remains open under `TEST-026`. |

The N16R8 memory configuration and 80 MHz PSRAM maximum are confirmed by the [official Espressif module datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf). Pinned ESP-IDF's stable Octal 80 MHz mode is selected explicitly; its conservative 40 MHz default and experimental Octal 120 MHz mode are not maintained profiles. Carrier evidence comes from the [AI-S3 board directory](https://github.com/Xylopyrographer/BitsNThings/tree/main/AI-S3%20ESP32-S3%20Dev%20Board), including its published pinout and schematic. The auxiliary ESP32-S3 Super Mini may be used for an isolated experiment, but it is not a required PoC target.

### Verified carrier constraints

The [board profile](../firmware/main/platform/board_profile.h) defines the
`PoC` wiring revision. The manufacturer revision of this AI-S3 is unknown.
The profile name and I2C and RGB pins are fixed. Earlier `sdkconfig` overrides
for those fields no longer apply. Check any custom wiring before flashing.
Kconfig still selects the sensor bus clock, internal pull-ups and RGB pixel count.

The build checks pin conflicts, reserved pins, controller separation, reset and
console wiring, flash size and PSRAM mode and speed. ESP-IDF detects PSRAM size
at boot. A mismatch with the expected usable capacity produces a warning
(8 MiB by default, 7.5 MiB if ECC is enabled).

- The [AI-S3 schematic](https://github.com/Xylopyrographer/BitsNThings/blob/main/AI-S3%20ESP32-S3%20Dev%20Board/AI-S3%20ESP32-S3%20Dev%20Board%20Schematic.pdf) exposes native ESP32-S3 USB D- and D+ on GPIO19 and GPIO20 and a separate CH343P UART0 path on GPIO43/GPIO44. These four GPIOs are reserved.
- GPIO0, GPIO3, GPIO45, and GPIO46 are strapping pins and are not assigned to PoC peripherals, following the [official ESP32-S3 GPIO restrictions](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32s3/api-reference/peripherals/gpio.html).
- GPIO35, GPIO36, and GPIO37 are not assigned because the N16R8 module uses octal PSRAM, as documented by the [ESP32-S3-DevKitC-1 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
- The display module uses GPIO39–42 for LCD CS, reset, DC and SPI MISO respectively.
  These pins are unavailable for external JTAG while the module is connected.
- GPIO8 is reserved for the dedicated active-low project-data factory-reset input. It is a
  non-strapping exposed GPIO and is not used by the current buses, USB/UART, PSRAM, or RGB profile.
- A visually distinct two-candidate probe on the actual reference carrier established that the on-board
  WS2812B-compatible RGB pixel is driven by GPIO48. GPIO47 produced no LED response. The maintained
  profile therefore reserves GPIO48 for this mandatory local `StationModel` output and leaves GPIO47
  unassigned (`DEC-096`).
- The native ESP32-S3 USB connector is the verified flashing, monitoring, and ROM-recovery path. The CH343P connector is optional (`DEC-040`).

### DIY status indicator

Set `CONFIG_ENENRA_RGB_PIXEL_COUNT` at build time to the total number of serial pixels on
the indicator output. The allowed values are **1, 3 or 5**. Older configurations with any
other value must select a matching supported assembly before rebuilding. If a saved
`sdkconfig` still contains an old count, preserve local overrides and regenerate it
with the intended profile as described in [Required checks](../CONTRIBUTING.md#required-checks).

The verified AI-S3 profile uses one on-board pixel on GPIO48 with fractional fades. Three
and five are DIY build options. Both show the same rounded color on every pixel.
External strips remain unverified.

## I2C controller allocation

ESP32-S3 provides two equivalent general-purpose I2C controllers. They do not have intrinsic slow/fast
roles: the [official ESP-IDF I2C guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/i2c.html)
documents two master-capable controllers and Standard/Fast mode through 400 kHz, while the GPIO Matrix
allows SDA/SCL routing to suitable free pins. The reference profile assigns them by physical fault and
traffic domain:

| Controller | Role | SDA / SCL | Current state |
|---|---|---|---|
| I2C0 | Environmental-sensor bus | GPIO5 / GPIO6 | Active with the populated sensor set |
| I2C1 | Local-system bus for touch and ambient light | GPIO15 / GPIO7 | Active with FT6336U and positively identified VEML7700 |

This keeps SCD30 clock stretching, slow sensor transactions, and future sensor-bus recovery off the
local-system bus. ESP-IDF configures SCL speed per endpoint. The local-system bus may use 400 kHz
endpoints only when every selected device and its physical pull-up/capacitance profile support that rate.

### Active sensor bus

| Function | AI-S3 contact marking | Firmware GPIO |
|---|---|---|
| I2C SDA | `5` | GPIO5 |
| I2C SCL | `6` | GPIO6 |
| Logic reference | `3V3` | 3.3 V logic only |
| Ground | `G` / `GND` | Common ground |

- All sensor modules share this single I2C bus and are connected only while power is off.
- Runtime hot-plug, an I2C multiplexer, multiple instances of the same model, and per-sensor power switching are outside the current PoC.
- Supply each breakout according to its own rated input; the `3V3` entry above defines the bus logic reference, not a universal sensor power rail.
- The owner reports that the currently populated sensor modules are supplied from 5 V and each breakout
  has its own regulator. This does not permit a 5 V I2C logic level: every connected module must still
  expose open-drain SDA/SCL compatible with the 3.3 V bus reference.
- I2C0 uses a 100 kHz default endpoint profile; SCD30 alone retains its accepted 50 kHz endpoint profile.
  Final default timeout, pull-up ownership, populated-bus resistance/capacitance, and bus-recovery policy
  remain in the [bus trials](../PLAN.md#current-work-queue) (`Q-HW-005`, `Q-HW-008`).
- BMP58x uses I2C0 at `0x46` or `0x47`. If an SHT4x module is wired to `0x46`, select `0x47` on
  BMP58x. The [bench module](../firmware/drivers/bmp58x/README.md#verification) used `0x47`.
  Check the electrical configuration of each breakout against the chip's power and signal limits.

### Active local-system bus

| Function | AI-S3 contact marking | Firmware GPIO / setting | Current use |
|---|---|---|---|
| I2C1 SDA | `15` | GPIO15 | Active local-system SDA |
| I2C1 SCL | `7` | GPIO7 | Active local-system SCL |
| Logic reference | `3V3` | 3.3 V | I2C1 logic levels |
| Ground | `G` / `GND` | Common ground | Required |
| VEML7700 endpoint | N/A | Address `0x10`, 400 kHz | ID `0xC481`, configuration readback and light readings verified on 2026-09-03. Automatic brightness uses these readings. |

Validate the populated bus with touch and ambient light at the fastest enabled endpoint rate
(`HW-017`). The Waveshare 29318 example's GPIO6 backlight mapping conflicts with environmental SCL.

Any later ambient-light sensor also belongs on this local-system bus. It is a board/system peripheral for
presentation behavior such as auto-dimming, not an environmental `ISensorDriver`, accepted-inventory
device, canonical room metric source, evaluator input, or Weather dependency. VEML7700 is selected under
`LIGHT-001` through `LIGHT-005`; enabling it does not enable automatic brightness. The bare sensor and
bus logic require at most 3.6 V; a breakout may use 5 V only if its own regulator/level interface permits it.

### Connected Waveshare 29318 bring-up wiring

The delivered [Waveshare 3.5-inch Capacitive Touch LCD](https://www.waveshare.com/product/displays/lcd-oled/lcd-oled-2/3.5inch-capacitive-touch-lcd.htm)
uses the bench wiring verified during `FINAL-DISPLAY-BRINGUP-01` for the LCD, touch controller
and read-only card access. It preserves sensor I2C0, local-system I2C1, native USB, UART, octal PSRAM,
factory-reset GPIO8 and RGB GPIO48. The only deliberate deviation from
[Waveshare's ESP32-S3 example](https://www.waveshare.com/wiki/3.5inch_Capacitive_Touch_LCD#Working_with_ESP32S3) is
`LCD_BL`: GPIO6 is already sensor I2C0 SCL, so the project uses GPIO18.

| Display signal | AI-S3 contact / GPIO | Role |
|---|---:|---|
| `VCC` | `3V3` | Module and level-translator supply; `3V3` display output remains disconnected |
| `GND` | `GND` | Common ground |
| `MISO` | GPIO42 | Shared LCD/microSD SPI input to MCU; required by microSD |
| `MOSI` | GPIO2 | Shared LCD/microSD SPI output from MCU |
| `SCLK` | GPIO1 | Shared LCD/microSD SPI clock |
| `SD_CS` | GPIO38 | microSD chip select |
| `LCD_CS` | GPIO39 | ST7796S chip select |
| `LCD_DC` | GPIO41 | ST7796S command/data select |
| `LCD_RST` | GPIO40 | ST7796S reset, active low |
| `LCD_BL` | GPIO18 | Backlight control, active high after the module transistor |
| `TP_SDA` | GPIO15 | FT6336U on local-system I2C1 SDA |
| `TP_SCL` | GPIO7 | FT6336U on local-system I2C1 SCL |
| `TP_INT` | GPIO17 | FT6336U interrupt, active low |
| `TP_RST` | GPIO16 | FT6336U reset, active low |

The LCD uses four-wire SPI mode 3. `LCD_DC` is low while sending a command and high while sending command parameters
or RGB565 data. The official ST7796 component owns those transitions; the concrete board adapter supplies the
Waveshare-specific initialization/gamma sequence through its supported vendor configuration rather than relying on
the component's generic panel defaults. That sequence's display-function control establishes the module's native scan
direction, so the maintained portrait transform uses no additional X/Y mirror. Electrical and initialization changes
were accepted first at 20 MHz; the separately introduced maintained 40 MHz clock then passed physical rendering. It
matches the Waveshare ESP32-S3 example and the ESP32-S3 GPIO-matrix timing boundary. The ST7796S controller datasheet's
more conservative 66 ns minimum write cycle remains a reason not to infer headroom beyond the accepted module setup.

The module exposes the same functions on two mutually alternative connectors. Pin numbers below are read
from the official [module schematic](https://files.waveshare.com/wiki/3.5inch%20Capacitive%20Touch%20LCD/3.5inch_Capacitive_Touch_LCD_Schematic.pdf);
they are not interchangeable conductor-for-conductor. `0` denotes the connector shield/ground pads shown
separately from the numbered signal contacts.

| Signal | GH1.25 15-pin `L4` | 0.5 mm FPC 18-pin `L2` |
|---|---:|---:|
| `VCC` | 1 | 1 |
| `3V3` | 2 | Not exposed |
| `GND` | 3 and shield `0` | 3 and shield `0` |
| `MISO` | 4 | 6 |
| `MOSI` | 5 | 5 |
| `SCLK` | 6 | 4 |
| `SD_CS` | 7 | 10 |
| `LCD_CS` | 8 | 9 |
| `LCD_DC` | 9 | 7 |
| `LCD_RST` | 10 | 8 |
| `LCD_BL` | 11 | 2 |
| `TP_SDA` | 12 | 14 |
| `TP_SCL` | 13 | 13 |
| `TP_INT` | 14 | 15 |
| `TP_RST` | 15 | 12 |
| `NC` | None | 11, 16, 17, 18 |

Power is intentionally applied to `VCC` from 3.3 V, matching the official ESP32-S3 example and keeping
the module level translator referenced to MCU logic voltage. Do not drive the separate GH `3V3` pin in
this profile. The schematic shows it as the output of the onboard 3.3 V regulator when `VCC` is supplied
from 5 V; that alternate power mode is not used or electrically accepted here.

On 2026-09-07 the official ST7796 component initialized the panel and produced the expected six-stripe
480 by 320 landscape pattern. Physical touches at all four display corners mapped correctly after preserving
the LCD transform and applying `screen_x=controller_y`, `screen_y=319-controller_x` at the adapter boundary.
The controller/component can return two contact records, but this bring-up consumes a primary pointer only;
two-finger gestures are neither implemented nor claimed by this evidence. A bounded read-only SDSPI attempt
with no card installed timed out during card initialization, reported the explicit optional-card state, removed
the temporary SD device from the shared bus, and left LCD and touch ready.

The subsequent card check exposed two distinct outcomes on the same wiring. One legacy card never completed
low-level `ACMD41`, heated, visibly disturbed the display supply, and was removed from service. A second known-good
32 GB card completed SDSPI initialization and a 512-byte sector-zero read; LCD and touch remained ready. No mount,
format, sector write, or filesystem assumption was involved. The failed card therefore motivates `HW-029` rather
than a software retry: the final carrier shall current-limit and isolate the selected module power domain. Because
this module does not expose the card rail separately, losing the whole display module during such a fault is the
accepted containment boundary; exact protection sizing remains `Q-HW-015` and must use healthy-load measurements.

Under `DEC-219`, cold-start the ordinary image once with the slot empty and once with a known-good
card installed before power-up. Verify the panel, touch and commissioning view. The SDK requires
SD SPI initialization before other bus traffic (ESP-IDF `docs/en/api-reference/peripherals/sdspi_share.rst`).
For a separate read-only media check, build with `./tools/idf-debug.sh display build` and check
`event=display.micro_sd_read stage=read status=ESP_OK` on a healthy card. Ordinary startup skips this sector read. Keep the
power-isolation test separate and leave the failed card out of service.
The first LVGL build rendered the shared test screen correctly and accepted touch input
on the physical panel. A temporary direct-panel uniformity check showed one fixed lighter vertical band on the dark
Enenra background and a middle gray fill, while saturated red, green, blue, and white fills did not visibly expose it.
Because the direct solid fills bypassed LVGL, its PSRAM buffers, and partial-render stride, this is retained as
panel/analog-uniformity evidence rather than a software-rendering defect. It does not block UI development; assembled-
product visual acceptance under `TEST-026` must judge whether it is acceptable in the actual product artwork.

### Reserved project-data reset input

| Function | AI-S3 contact marking | Firmware GPIO | Planned wiring |
|---|---|---|---|
| Factory-reset input | `8` | GPIO8, active low | Momentary switch to GND; bootloader internal pull-up |

The pinned ESP-IDF bootloader shall evaluate GPIO8 before the application can open project NVS. A continuous
three-second low level requests the project-data-only reset defined by `CFG-006`; early release continues ordinary
boot without erasing data, while a confirmed hold erases `enenra_data` and continues directly into first enrollment.
The hold interval supplies the maintained debounce/confirmation behavior, so the development wiring requires no
external debounce capacitor or resistor. The [display wiring](#connected-waveshare-29318-bring-up-wiring)
leaves GPIO8 free. The reset switch remains unpopulated and unverified.

## Available sensor test matrix

The table lists hardware for compatibility tests. There is no production BOM. Each run can use a subset.

| Device | Availability | PoC role / identification note |
|---|---|---|
| Sensirion SCD41 | Confirmed | First sensor tested on the board. Measures CO2, temperature and relative humidity |
| Sensirion SCD30 | Confirmed and positively identified | Manufacturer identity and firmware responses validated at `0x61` |
| Sensirion SPS30 | Confirmed and positively identified | Manufacturer identity response validated at `0x69`; ten particulate outputs |
| Sensirion SGP30 | Previously confirmed | Manufacturer identity verified at `0x58`. The later SFA40 assembly omitted this module. |
| Bosch BME280 breakout | Confirmed and positively identified | Current die reports chip ID `0x60` at `0x76`; any replacement BME280/BMP280 module still requires positive chip-ID matching |
| Bosch BMP58x | Confirmed at `0x47` | [SCD30 used its pressure readings](../firmware/drivers/bmp58x/README.md#verification). BMP580 and BMP581 share chip ID `0x50`, so the driver reports the family. |
| Sensirion SHT45 module | Confirmed and positively identified as SHT4x | CRC-valid family serial and temperature/humidity responses verified at `0x44`; firmware deliberately reports family-level `SHT4x` because the serial cannot identify the accuracy variant |
| Sensirion SGP41 | Identified and acquiring | At `0x59` the corrected SGP4x probe matched on a seven-device assembly (7/7). Both indices and SHT4x compensation worked without acquisition errors through 159 seconds. Long-term learning and stability were not verified. |
| Sensirion SFA40 | Identified, acquiring, and long-run observed | At sensor-bus address `0x5D`, a CRC-valid serial matched after controlled rescan/accept. One uninterrupted power-on boot subsequently reached 46 days 14 hours with both SFA40 and BME280 operational and at zero boot-lifetime acquisition errors. The owner confirmed direct 3.3 V supply. This is transport/lifecycle evidence, not assembled-device accuracy, calibration, or final-assembly acceptance; see the [observation record](archive/SFA40_BME280_SOAK_46D_2026-11-10.md). |

The VEML7700 is positively identified and acquiring on the local-system bus. Unlike SGP41,
it is not an environmental inventory member: its role is board-owned illuminance input for diagnostics and
automatic brightness. Live readings changed around 118–122 lx with zero transport errors in the initial
six-minute observation; this is communication/acquisition evidence, not a calibrated photometric or final
enclosure acceptance.

The interchangeable regulated breakouts do not form a fixed pull-up BOM. The reference profile shall not
encode one temporary parallel resistance or require it to be remeasured after every module change. It
shall require a 3.3 V idle bus level, shall not rely on the ESP32's weak internal pull-ups as normal
termination, and shall use bounded communication/error evidence for the populated topology. Exact
pull-up/rise-time characterization is a diagnostic step when those checks fail, not a product constant.

## Verified bring-up evidence

The [early bench record](archive/EARLY_BENCH_2026-09-02.md) preserves build sizes,
sensor readings, test windows, bus traces and the limits of each comparison. Three
observations still matter when assembling or diagnosing the station.

- [CO2 readiness](archive/EARLY_BENCH_2026-09-02.md#co2-readiness-and-pressure-commands).
  A sensor can acknowledge requests and return valid CRCs without producing new
  measurements. SCD41 and SCD30 recovered after progress timeouts. Short trials
  with pressure commands suppressed did not establish the cause.
- [Bus timing](archive/EARLY_BENCH_2026-09-02.md#bus-timing-and-residual-errors).
  Correcting the scheduler guard did not eliminate SGP30 read NACKs. Isolate
  transport and electrical effects before adding delays. The SCD30 exception
  does not verify general bus timing or recovery. See [REQ-I2C-01](../PLAN.md#current-work-queue).
- **Power-on light.** The on-board pixel can show amber before firmware sends black.
  GPIO setup cannot control that earlier interval. On a carrier, test a defined DIN
  pull-down before considering default-off pixel power. Avoid blind pulls on strapping,
  flash, PSRAM, USB or debug pins.

## Selected presentation hardware and remaining work

The [Waveshare product 29318](https://www.waveshare.com/product/displays/lcd-oled/lcd-oled-2/3.5inch-capacitive-touch-lcd.htm)
(3.5-inch ST7796S with FT6336U touch) is the selected final display/input module after positive
LCD, touch, and read-only microSD bring-up. It is a standalone peripheral and does not contain an integrated MCU;
the ESP32-S3 remains the controller. The maintained product orientation is portrait 320 by 480. LVGL 9, official
`esp_lvgl_port`, and an exact-resolution SDL simulator are selected under `DEC-184`. The current fixed-screen
Status, System, Network and Devices UI is implemented. Full physical `TEST-026` acceptance remains pending.
The module's official [hardware wiki](https://www.waveshare.com/wiki/3.5inch_Capacitive_Touch_LCD) and ESP32-S3 example
place touch SDA on GPIO15
and SCL on GPIO7, which motivates the compatible local-system bus profile. The example's GPIO6 backlight
assignment cannot be retained because GPIO6 is already the sensor-bus SCL; the bench/selected display profile
uses GPIO18. Sensor drivers, metrics, evaluators, settings, and the common
current model remain independent of either display.
