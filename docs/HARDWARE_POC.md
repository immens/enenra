# PoC hardware profile

Status: active sensor-first reference profile

Last updated: 2026-12-10

The hardware list includes open choices. See `SRS.md` for requirements.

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

- The [AI-S3 schematic](https://github.com/Xylopyrographer/BitsNThings/blob/main/AI-S3%20ESP32-S3%20Dev%20Board/AI-S3%20ESP32-S3%20Dev%20Board%20Schematic.pdf) exposes native ESP32-S3 USB D- and D+ on GPIO19 and GPIO20 and a separate CH343P UART0 path on GPIO43/GPIO44. These four GPIOs are reserved.
- GPIO0, GPIO3, GPIO45, and GPIO46 are strapping pins and are not assigned to PoC peripherals, following the [official ESP32-S3 GPIO restrictions](https://docs.espressif.com/projects/esp-idf/en/v6.0.2/esp32s3/api-reference/peripherals/gpio.html).
- GPIO35, GPIO36, and GPIO37 are not assigned because the N16R8 module uses octal PSRAM, as documented by the [ESP32-S3-DevKitC-1 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html).
- GPIO39 through GPIO42 remain available for JTAG/debug.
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
and five are DIY build options. Both currently show the same rounded color on every pixel.
For a future symmetric effect, arrange individually addressable pixels in a line in chain
order with a single center. See the [enclosure trial](ROADMAP.md#deferred-enclosure-lighting)
for the pending electrical and optical checks. External strips remain unverified.

## I2C controller allocation

ESP32-S3 provides two equivalent general-purpose I2C controllers. They do not have intrinsic slow/fast
roles: the [official ESP-IDF I2C guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/i2c.html)
documents two master-capable controllers and Standard/Fast mode through 400 kHz, while the GPIO Matrix
allows SDA/SCL routing to suitable free pins. The reference profile assigns them by physical fault and
traffic domain:

| Controller | Role | SDA / SCL | Current state |
|---|---|---|---|
| I2C0 | Environmental-sensor bus | GPIO5 / GPIO6 | Active with the populated sensor set |
| I2C1 | Local-system bus for selected display, RTC, ambient-light, touch-input, and similar peripherals | GPIO15 / GPIO7 | Active with display touch and positively identified VEML7700. RTC remains pending physical acceptance |

This keeps SCD30 clock stretching, slow sensor transactions, and future sensor-bus recovery off the
local-input/time bus. It does not imply one clock for every device: ESP-IDF configures SCL speed per
endpoint. The local-system bus may use 400 kHz endpoints only when every selected device and its physical
pull-up/capacitance profile support that rate.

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
  remain open in `Q-HW-005` and `Q-HW-008`.
- BMP58x uses I2C0 at `0x46` or `0x47`. If an SHT4x module is wired to `0x46`, select `0x47` on
  BMP58x. Bare-chip power and signal limits apply at its pins. The module address and electrical
  configuration still need hardware verification.

### Reserved local-system bus

| Function | AI-S3 contact marking | Firmware GPIO / setting | Current use |
|---|---|---|---|
| I2C1 SDA | `15` | GPIO15 | Active local-system SDA |
| I2C1 SCL | `7` | GPIO7 | Active local-system SCL |
| Logic and module supply | `3V3` | 3.3 V | Required for the selected DS3231 mini-module profile |
| Ground | `G` / `GND` | Common ground | Required |
| VEML7700 endpoint | N/A | Address `0x10`, 400 kHz | ID `0xC481`, configuration readback, and current ALS acquisition verified on 2026-09-03; no automatic-brightness policy |
| DS3231 endpoint | N/A | Address `0x68`, 100 kHz | Accepted contract; hardware not yet installed or verified |

I2C1 serves touch and the enabled local-system light sensor. The delivered RTC must pass the electrical,
backup-cell, retention and fault-isolation checks in `Q-HW-014`/`TEST-027` before its 100 kHz endpoint
is added. Validate speeds on the populated bus. The Waveshare 29318 example's GPIO6 backlight mapping cannot be
used because GPIO6 is already the environmental-sensor SCL.

Any later ambient-light sensor also belongs on this local-system bus. It is a board/system peripheral for
presentation behavior such as auto-dimming, not an environmental `ISensorDriver`, accepted-inventory
device, canonical room metric source, evaluator input, or Weather dependency. VEML7700 is selected under
`LIGHT-001` through `LIGHT-005`; enabling it does not enable automatic brightness. The bare sensor and
bus logic require at most 3.6 V; a breakout may use 5 V only if its own regulator/level interface permits it.

### Connected Waveshare 29318 bring-up wiring

The delivered [Waveshare 3.5-inch Capacitive Touch LCD](https://www.waveshare.com/product/displays/lcd-oled/lcd-oled-2/3.5inch-capacitive-touch-lcd.htm)
is connected for `FINAL-DISPLAY-BRINGUP-01`. This is the fixed bench wiring pending positive controller,
touch and card evidence. It preserves sensor I2C0, local-system I2C1, native USB, UART, octal PSRAM,
factory-reset GPIO8 and RGB GPIO48. The only deliberate deviation from Waveshare's ESP32-S3 example is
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
external debounce capacitor or resistor. The [official Waveshare 29318 ESP32-S3 reference
mapping](https://www.waveshare.com/wiki/3.5inch_Capacitive_Touch_LCD#Working_with_ESP32S3) uses GPIO1, GPIO2,
GPIO6, GPIO7, GPIO15, GPIO16, GPIO17, and GPIO38 through GPIO42 for its display, touch, card, reset, interrupt,
and backlight signals, not GPIO8. Reserving GPIO8 therefore does not conflict with that candidate mapping; the
already documented GPIO6 sensor-bus conflict still requires remapping the display backlight. This input remains
unpopulated and unverified until the switch is physically added.

## Available sensor test matrix

The table lists hardware for compatibility tests. There is no production BOM. Each run can use a subset.

| Device | Availability | PoC role / identification note |
|---|---|---|
| Sensirion SCD41 | Confirmed | First sensor tested on the board. Measures CO2, temperature and relative humidity |
| Sensirion SCD30 | Confirmed and positively identified | Manufacturer identity and firmware responses validated at `0x61` |
| Sensirion SPS30 | Confirmed and positively identified | Manufacturer identity response validated at `0x69`; ten particulate outputs |
| Sensirion SGP30 | Previously confirmed; removed from current assembly | Manufacturer identity response was validated at `0x58`; current accepted inventory instead contains SFA40 |
| Bosch BME280 breakout | Confirmed and positively identified | Current die reports chip ID `0x60` at `0x76`; any replacement BME280/BMP280 module still requires positive chip-ID matching |
| Sensirion SHT45 module | Confirmed and positively identified as SHT4x | CRC-valid family serial and temperature/humidity responses verified at `0x44`; firmware deliberately reports family-level `SHT4x` because the serial cannot identify the accuracy variant |
| Sensirion SGP41 | Identified and acquiring | Corrected SGP4x probe at `0x59`; accepted inventory matches 7/7. SGP41 is operational with both indices and SHT4x compensation; no acquisition errors through 159 seconds. Long-duration learning/stability remains unverified |
| Sensirion SFA40 | Identified, acquiring, and long-run observed | At sensor-bus address `0x5D`, a CRC-valid serial matched after controlled rescan/accept. One uninterrupted power-on boot subsequently reached 46 days 14 hours with both SFA40 and BME280 operational and at zero boot-lifetime acquisition errors. The owner confirmed direct 3.3 V supply. This is transport/lifecycle evidence, not assembled-device accuracy, calibration, or final-assembly acceptance; see the [observation record](archive/SFA40_BME280_SOAK_46D_2026-11-10.md). |

The VEML7700 is positively identified and acquiring on the local-system bus. Unlike SGP41,
it is not an environmental inventory member: its role is board-owned illuminance input for diagnostics and
future presentation behavior. Live readings changed around 118–122 lx with zero transport errors in the initial
six-minute observation; this is communication/acquisition evidence, not a calibrated photometric or final
enclosure acceptance. Automatic brightness remains unimplemented.

The interchangeable regulated breakouts do not form a fixed pull-up BOM. The reference profile shall not
encode one temporary parallel resistance or require it to be remeasured after every module change. It
shall require a 3.3 V idle bus level, shall not rely on the ESP32's weak internal pull-ups as normal
termination, and shall use bounded communication/error evidence for the populated topology. Exact
pull-up/rise-time characterization is a diagnostic step when those checks fail, not a product constant.

## Verified bring-up evidence

On 2026-09-02 the corrected sensor-bus wiring and a controlled rescan produced accepted-inventory generation 2
with six observed and six matched devices and no missing, replaced, or additional identity. The new endpoint was
positively identified as family-level `SHT4x` at `0x44`; its temperature and relative-humidity outputs became the
canonical sources ahead of BME280, and the derived absolute-humidity path applied that provenance to SGP30 through
the existing driver-input contract. This verifies the connected SHT4x family identity, acquisition, aggregation,
and downstream-input path without claiming that the electronic protocol distinguishes SHT40/SHT41/SHT43/SHT45.
Device-specific serial values remain intentionally absent from repository evidence.

On 2026-09-01 the 1,346,832-byte ordinary image added the SPS30 non-clearing Device Status Register read at a
60-second Measurement-Mode cadence and was flashed through native USB. All five accepted devices reached
`operational`. The first completed periodic SPS30 status read reported `raw_status=0`, `fault_mask=0`, and no
SPS30 acquisition error; the four other maintained drivers exposed the common status capability as unsupported.
This verifies the healthy path and acquisition isolation at one sampled point. It does not reproduce the earlier
correlated SPS30/SCD30 incident or exclude a shorter electrical/mechanical/optical fault between status reads.

On 2026-08-29 focused SCD4x diagnostics established that a long missing-measurement interval was not an ESP32 reset,
an I2C NACK, or a corrupt readiness frame: the SCD41 remained addressable and returned CRC-valid `data not ready`
responses for 750,563 ms while the former lifecycle still reported it operational. A driver-specific progress
deadline then reproduced the condition, entered the bounded wake/stop/reinit/start recovery sequence, and accepted a
new measurement. A subsequent target-only A/B image preserved the pressure-input contract but suppressed the
`set_ambient_pressure` command; it delivered fresh approximately five-second samples for more than five minutes,
past the preceding run's approximately 228-second failure point. This bounded success is not proof that pressure
compensation caused an intermittent event. The device does not expose a safe runtime discriminator between a
sensor-only reset into idle mode and an internal measurement-state stall, so longer/repeated evidence remains needed.

The same run exposed an analogous SCD30 readiness timeout at 65,847 ms while that driver's ambient-pressure update
remained enabled. Its recovery succeeded at 68,863 ms and the new warm-up completed at 189,417 ms. In a second
target-only image, both SCD4x and SCD30 retained their driver-input contracts but suppressed the physical pressure
commands. SCD30 then accepted fresh samples throughout its first 138 seconds and reached operational at 123,867 ms
without recovery; SCD41 also remained fresh. The timing makes pressure-command interaction worth extended A/B
observation, but one differing run cannot exclude an intermittent electrical or internal-device fault, especially
because both runtime pressure-update forms are documented as supported by Sensirion.

On 2026-08-21 the 277,280-byte post-reference-audit default image was flashed through native USB and the
project-owned `enenra_data` partition alone was erased for the intentional persistent-identity rename. Empty
storage enrolled generation 1 with five positively identified devices: SCD41 at `0x62`, SCD30 at
`0x61`, BME280 at `0x76`, SGP30 at `0x58`, and SPS30 at `0x69`. Device-specific serial and instance
identities are intentionally omitted from repository evidence. The greater-than-two-minute first run brought every driver to
`operational` and published all enabled capabilities; canonical CO2 moved from SCD41 to the higher-priority
SCD30 after the latter's expected initialization gate. A controlled reset then loaded valid generation 1
and reconciled `matched=5`, `missing=0`, `replaced=0`, and `additional=0`. The 46-second post-reset window
again brought SCD41, BME280, SGP30, and SPS30 to `operational` while SCD30 continued its expected
initialization path. Neither observation produced an acquisition, recovery, inventory, watchdog, or
unexpected reboot fault.

On 2026-08-21 the explicit two-controller target profile was rebuilt and flashed. Startup reported I2C0
on GPIO5/GPIO6 with a 100 kHz default endpoint profile and the retained 50 kHz SCD30 exception. Accepted
inventory generation 1 reconciled all five identities. BME280, SCD41, SGP30, and SPS30 reached
`operational`; SCD30 continued successful acquisition within its expected 120-second initialization gate.
No I2C, acquisition, recovery, inventory, watchdog, or reboot error occurred during the approximately
41-second observation. I2C1 was not instantiated, so this proves unchanged sensor-bus operation and the
explicit controller-0 selection, not future local-system wiring or controller-1 electrical behavior.

On 2026-08-21 a bounded WS2812B probe drove the GPIO47 candidate red and the GPIO48 candidate green. The
single on-board pixel showed green, while GPIO47 produced no visible response. The subsequent ordinary
firmware initialized one pixel on GPIO48, restored the maintained N16R8 partition table after the probe,
loaded accepted-inventory generation 1, reconciled all five devices, and published complete station
models. This proves the mapping and normal output path for this carrier; it does not characterize signal
margin, external pixel chains, enclosure lighting, or long-duration LED behavior.

The first RGB implementation was then reset repeatedly both by the board reset control and by removing
power. The owner observed retained/final amber, a sub-second blue interval, and amber again, but no
perceptible breathing. That negative human-interface result motivated a guaranteed human-visible startup
cue in `DEC-097`. The next revision produced exactly one recognizable breath, but its 100 ms brightness
steps and non-zero starting level remained visible. A later two-breath revision improved the curve, while
its off-to-breath onset still appeared abrupt and its base transition too short. Code inspection found
that pending sensor-discovery waits did not service RGB deadlines; the scheduler now corrects that path.
The August candidate directly indexed 320 physical 8-bit samples per breath at 10 ms spacing and used
fixed physical progress tables at the same cadence. The [December trial](WORK_HISTORY.md#rgb-transition-trial)
retained the startup table and introduced fractional levels during color transitions (`DEC-225`).

A 35% post-projection master-brightness trial made the limited 8-bit physical levels more visible rather
than less. The open-bench profile now defaults to the calibrated bright palette (`DEC-114`). With SGP30
physically disconnected, the owner observed the intended cyan recovery followed by double-magenta
accepted-device fault while the amber environmental base remained present without passing through off.
The rapid repetition looked like an urgent alarm rather than a service reminder. A calmer physically
observed candidate was materially better, but the owner selected a final one-pulse/30-second recovery and
double-pulse/60-second persistent-fault cadence. Cold power-up with the accepted SGP30 missing also exposed
startup, environmental-base, and fault timelines interleaving into a confusing sequence. The August
candidate serializes the two startup breaths, first base transition, and any queued overlay; it preserves
400 ms direct overlay edges and begins the queued pattern at phase zero. The 30-/60-second cadence,
serialized cold-start sequence, and directly sampled near-zero behavior still require physical observation
and are not inferred from host timing tests alone.

The preceding `276,512`-byte candidate was flashed on 2026-08-21 after replacing a zero-timeout RMT busy
probe with a bounded completion callback and lock-free pending flag. An approximately 11-second UART
observation showed normal RGB initialization, valid accepted-inventory generation 1, reconciliation of
all five devices, and no RMT timeout/error record. This verifies the non-blocking target transport path;
the animation appearance and missing-device timing still require the owner's visual observation. The
current physical-table candidate is `276,128` bytes and was subsequently flashed. Its bounded UART
observation again loaded valid inventory generation 1, reconciled all five devices, and showed ordinary
initialization without acquisition/recovery errors; visual acceptance remains separate.

On literal cold power application the pixel may show amber before application initialization, even though
the firmware transmits black as soon as the RGB adapter starts. This pre-application interval cannot be
eliminated reliably by later GPIO configuration. A future hardware observation shall first test a defined
DIN pull-down; if that is insufficient, default-off pixel power switching is the deterministic option.
No pull is assigned blindly to strapping, flash/PSRAM, USB, or debug pins.

On 2026-08-19 the scanner-enabled firmware was built with ESP-IDF v6.0.2, flashed through the native USB path, and run on the populated GPIO5/GPIO6 bus.

| Address | Scan result | Identification status |
|---|---|---|
| `0x3C` | ACK | Owner-reported SSD1306-compatible OLED, later moved to local-system I2C1 for the temporary output profile |
| `0x58` | ACK | Positively identified SGP30; manufacturer identity response validated |
| `0x61` | ACK | Positively identified SCD30; manufacturer identity and firmware responses validated |
| `0x62` | ACK | Positively identified SCD41; serial response validated |
| `0x69` | ACK | Positively identified SPS30, product type `00080000`; manufacturer identity response validated |
| `0x76` | ACK | Positively identified BME280, chip ID `0x60` |

The SCD41 variant and serial responses passed CRC validation. Eight consecutive periodic samples were observed without a communication or CRC error: CO2 ranged from 771 to 860 ppm, temperature from 28.710 to 29.741 degrees C, and relative humidity from 49.931 to 53.894% RH. These readings establish communication and plausible conversion only; they do not establish product accuracy, warm-up, sampling, quality, or freshness behavior.

The later `SCD41-WALK-01` target run verified the accepted software lifecycle on the same physical
sensor. The uninterrupted common driver/aggregator/evaluator stream initially reported
`degraded/warming_up`; at monotonic time `127918 ms` it changed to `valid/none`, and derived
attention quality changed to `valid` at the same point. The run remained operational without reboot,
I2C error, or source-identity change. This is lifecycle and pipeline evidence, not assembled-device
accuracy evidence.

The subsequent `BOSCH-ENV-01` run used the same GPIO5/GPIO6 bus and a fixed 100 kHz/100 ms bench adapter
for `0x62` and `0x76`. Both SCD41 and BME280 reached `operational` without an acquisition or recovery
event during an approximately 258-second observation. BME280 was selected for canonical temperature,
relative humidity, and pressure; SCD41 remained canonical for CO2. Pressure around 982 hPa was applied
to SCD41 after startup and at approximately 60-second intervals. SCD41 completed its warm-up transition,
and the evaluator reported a valid `temperature_high` attention result from the selected BME280
temperature. This proves the selected two-device data path and input pacing, not final bus recovery,
accuracy, or the identity/support of the other ACK-only devices.

The subsequent `DIAG-LOG-01` focused `scd41` profile was flashed through native USB and observed on the
same SCD41/BME280 topology. It emitted raw SCD41 measurements at DEBUG while Bosch and the station,
aggregator, evaluator, and driver-input owners retained their ordinary INFO output. Per-device identity,
health, and state transitions were separate from canonical values and the complete enabled evaluator
summary; both drivers remained operational and canonical source selection was unchanged. This is evidence
for diagnostic association and build-time filtering, not a byte-stable log protocol or additional sensor
accuracy evidence.

The `SGP30-01` run extended the same selected bench topology to `0x58`. CRC-valid identity and feature-set
responses positively identified SGP30; SCD41 and BME280 retained their previous
identities. The driver emitted the first 15 fixed `0 ppb` TVOC / `400 ppm` eCO2 frames only as raw
`degraded/warming_up` diagnostics while remaining `initializing`. It then became `operational`, and TVOC
plus distinct `equivalent_carbon_dioxide` appeared as valid canonical metrics. In the observed stable
stream TVOC varied from 0 to 75 ppb and eCO2 from 400 to 561 ppm; these transient values prove conversion
and routing only, not sensor accuracy or an indoor-air claim.

In the same run BME280 remained the canonical temperature/RH source. The
the evaluator now named `absolute_humidity_magnus_v1` produced approximately 9.7-9.8 g/m3 with BME280 provenance,
and the common driver-input graph applied the first eligible value to SGP30 immediately after
initialization. At the 30-second snapshot SCD41, BME280, and SGP30 were all `operational` with no recorded
acquisition or recovery error. This proves the selected canonical-to-derived-to-physical-driver path and
initial SGP30 lifecycle; it does not prove the final populated-bus electrical/recovery contract, baseline
persistence, long-duration stability, or assembled-device accuracy.

The final 208,160-byte (`0x32d20`) `SPS30-01` all-DEBUG image used the same populated bus and explicitly
launched the ESP-IDF monitor at 115200 baud. CRC-valid product-type and manufacturer-identity responses
positively identified the SPS30. Before the 30-second startup-stability gate, the
driver exposed all ten float outputs only as raw `degraded/warming_up` diagnostics and kept them out of
canonical selection. It then became `operational`; all ten outputs appeared as valid canonical metrics
with SPS30 provenance. One observed frame contained PM1.0/PM2.5/PM4/PM10 mass values
`1.557/1.633/1.633/1.633 ug/m3`, number concentrations
`10.507/12.187/12.233/12.238/12.240 particles/cm3`, and typical particle size `0.506 um`.

The particulate evaluator consumed canonical PM2.5 and PM10 and reported `degraded/warming_window`
while its bounded five-minute window was incomplete. No SPS30 acquisition or recovery event occurred
during the accepted observation. These live values prove command framing, CRC/float conversion,
lifecycle gating, canonical routing, and evaluator integration only; they do not establish sensor
accuracy, five-minute on-device completion, long-duration fan behavior, or final populated-bus
electrical/recovery acceptance.

`DIAG-UART-01` then rebuilt the same four-driver composition with ESP-IDF's custom UART0 profile on the
reference GPIO43/GPIO44 console pins. The generated console and monitor rates were both 576000; native
USB Serial/JTAG remained the secondary, baud-independent path. The 208,144-byte (`0x32d10`) all-DEBUG
image flashed through the detected reference-target serial port, and the ESP-IDF monitor explicitly
opened with `-b 576000`.
The observed stream contained INFO identification, lifecycle, and periodic health records for all four
drivers, DEBUG raw measurements for every driver owner, and the expected aggregator/evaluator records.
This checks diagnostic routing and transport configuration, not sustained UART throughput or a final
assembled-device logging budget.

The subsequent `SCD30-01` run added the fifth driver without changing the common GPIO5/GPIO6 topology.
The target reported a device-specific profile of 50 kHz, 200,000 us SCL-wait, and 250 ms transaction
timeout only for `0x61`; other endpoints retained their existing configuration. CRC-valid identity and
firmware responses positively identified SCD30 and produced a deterministic internal instance. The configured measurement interval was already two seconds,
so acquisition started without a persistent write or configuration repair.

Canonical BME280 pressure around 986.5 hPa was applied through the common driver-input graph to both
SCD41 and SCD30. Early SCD30 frames, including approximately 463 ppm CO2, 28.84 degrees C, and 37.36% RH,
were retained only as raw `degraded/warming_up` diagnostics. After the 120-second gate, SCD30 entered
`operational`; valid values around 447-449 ppm became canonical CO2 because the maintained product order
prefers SCD30 over SCD41. BME280 remained canonical for temperature and relative humidity. No SCD30
acquisition, input-application, or recovery error occurred during the observed run. This proves the
selected endpoint transport, identity, input, lifecycle, and priority route; it does not establish final
populated-bus recovery, long-duration stability, or sensor/assembled-device accuracy.

The later `DIAG-SENSOR-ERROR-01` ordinary INFO image (219,888 bytes) was flashed through native USB and
observed at 576000 baud for approximately 41 seconds. All five sensor identities matched the evidence
above. BME280, SCD41, SGP30, and SPS30 reached `operational`; SPS30 published all ten valid particulate
outputs after its 30-second gate. SCD30 continued successful acquisition within its expected 120-second
initialization gate. Per-driver snapshots exposed symbolic status/context/detail and the SPS30 status
capability, with no acquisition, device-fault, or recovery event during the bounded run. Consequently,
this run verifies ordinary-image composition and non-fault diagnostics but does not exercise the SPS30
Device Status Register recovery path or establish long-duration fault behavior.
A final rebuild and reflash retained the 219,888-byte image and confirmed that the SPS30 snapshot before
the first status-register read reports `supported=true`, `available=false`, and
`device_status_last_error=not_ready`, rather than conflating that state with an unsupported facility.

The `DIAG-SENSOR-ERROR-02` ordinary INFO image (223,744 bytes) was then flashed through the same native
USB path and monitored at 576000 baud for approximately 46 seconds. The same five identities were
positively matched. BME280, SCD41, SGP30, and SPS30 reached `operational`; SCD30 continued successful
acquisition within its expected 120-second warm-up, and SPS30 published all ten particulate outputs after
its 30-second gate. No acquisition, frame-rejection, device-fault, or recovery event occurred. This checks
the rebuilt ordinary composition, not the new fault rendering, long-duration stability, final electrical
acceptance, or software bus recovery.

On 2026-08-21 the temporary SSD1306-compatible OLED was moved to local-system I2C1 GPIO15/GPIO7 and
positively probed at 7-bit address `0x3C` and 400 kHz. The owner physically accepted the eight-row
geometry, stable value/unit columns, evaluator-ranked metric arrangement, alternating header,
and overflow message behavior. That review changed the display-local token vocabulary: `>` now marks an
environmental metric needing attention, while header `!` is reserved for accepted-device fault; metric
quality retains its independent final column. The final 319,280-byte candidate was flashed and verified,
then again probed/initialized the OLED and reconciled all five accepted devices without display, bus,
inventory, watchdog, or reboot failure during the bounded startup observation. This accepts the temporary
development adapter, not the final product display or populated local-system bus.

On 2026-08-22 owner observation corrected the recorded horizontal capacity: the pinned fixed-width 5x7
font advances five pixels, so the panel exposes 25 complete columns (125 pixels), not the originally
calculated 21. The correction expands the message viewport and moves right-edge health/quality symbols;
it does not change the accepted information hierarchy, meanings, timing, or final-display selection.

On 2026-08-24 the 999,824-byte `network` DEBUG image first composed the ordinary captive/history/Web graph
on the reference target. Initial attempts exposed two real integration faults: ESP-IDF Wi-Fi required its
separate default system NVS to be initialized, and nested system-NVS/netif/Wi-Fi/mDNS startup overflowed
the 3,584-byte ESP-IDF main-task default. The corrected image initialized only the system `nvs` through the
network adapter, retained plaintext project `enenra_data`, configured the lifetime station/main task for
8,192 bytes, and then started the device-specific `Enenra-XXXXXX` AP, DHCP, mDNS, all eight read-only
HTTP routes, the OLED
bootstrap projection, and all five accepted sensor paths without reboot or watchdog failure. The volatile
eight-digit captive passphrase appeared only in the explicitly selected network DEBUG record.

The owner reached `/api/diagnostics/platform` through the captive AP after complete initialization. It
reported 166,515 of 303,771 internal-heap bytes free (54.19% peak use), 4,976 of 8,192 station/main-task
stack bytes free (39.26% peak use), and 2,896 of 6,144 Web-task stack bytes free (52.86% peak use). PSRAM
use remained 0.06%; enabled-feature facts reported the complete five-driver station, network, history,
read-only Web, RGB, and SSD1306 graph with protected storage disabled. This verified captive HTTP
reachability and met the former reserve criterion, since superseded by `DEC-234`. Web mutations,
HMAC provisioning, concurrent six-client limits, final release composition and sustained operation
under `NFR-011` were outside that test.

On 2026-08-25 the ordinary 1,000,336-byte image with bounded legacy captive discovery was flashed on the
same target. UART-observed cold initialization started SoftAP and DHCP, advertised the AP as DNS, logged
the bounded captive DNS responder, registered the eight ordinary Web
routes plus `captive_fallback=redirect`, reconciled all five accepted devices, and entered normal sensor
acquisition without reboot or watchdog failure. Quick/full gates also passed, including fresh default and
no-sensors builds. This verifies target composition and startup only; phone OS auto-opening remains a
best-effort owner smoke test, with direct captive-gateway access as the deterministic fallback.

An iOS device then connected to the device-specific `Enenra-XXXXXX` AP. The operating system opened
its captive Web view automatically after a short detection delay; direct captive-gateway access also loaded the same
application, and an unknown path redirected to the main page. This closes the current captive-discovery
smoke check while retaining best-effort wording across other clients and OS versions.

On 2026-08-30 the changed-only driver-input image remained continuously powered for 12 h 6 min. SCD41, SCD30,
BME280, and SPS30 retained zero acquisition errors; all five drivers were operational. SGP30 retained 73 recovered
measurement NACKs with native `ESP_ERR_INVALID_RESPONSE`, approximately six per hour over the aggregate interval,
without a lifecycle transition. The pinned manufacturer implementation then exposed a project timing violation: a
physical SGP30 humidity command requires 10 ms completion time, but the running image could retain an earlier measurement
deadline inside that interval. The same host audit found a missing one-millisecond SCD4x pressure-command exclusion and
confirmed SCD30's existing 10 ms exclusion. The target remained on the pre-fix image for a 24-hour comparison; therefore
this evidence motivates the host correction but does not yet validate it on hardware or prove every NACK had this cause.

The same unchanged image reached 24 h 2 min on 2026-08-31 with all five drivers operational. SGP30 retained 174
recovered measurement NACKs (7.240/h); SCD30, SCD41, and SPS30 retained zero acquisition errors. BME280 changed from
zero errors at the 12 h 6 min checkpoint to 50 `invalid_measurement` results (2.080/h), including bounded recovery
episodes. The event ring retained 32 of 91 significant events, while the common boot-lifetime counters preserved the
complete totals. Internal-heap low water was 131,823 bytes, station-pass maximum 46,484 us, and maximum scheduler
lateness 38 ms. This pre-fix evidence neither identifies the SGP30 NACK phase nor distinguishes a Bosch raw-unavailable
sentinel from compensated-domain rejection because the running image predates those diagnostic fields. It motivates the
12 ms Bosch conversion guard and split sentinel status accepted in `DEC-165`; only a subsequent independent run can
test whether either timing correction changes the corresponding boot-lifetime rate.

The corrected runtime-input/transport image was then observed for about 56 minutes before the intended long run was
stopped. SGP30 retained nine recovered `nack/measurement/read` acquisition errors while remaining operational; all
physical absolute-humidity applications reported success, and the other four drivers retained zero acquisition errors.
This localizes the residual error to the `measure_iaq` response boundary rather than the preceding humidity command.
The image used an exact 12 scheduler-ms response deadline even though the timestamp is truncated and captured before
the I2C command transfer. `DEC-167` therefore adds a bounded guard; the short observation motivates that correction but
does not yet validate it.

The first external-power run of the guarded `Aug 31 2026 11:26:25` image recorded another recovered
`nack/measurement/read` at uptime 207.437 seconds. SGP30 remained operational, the next measurement succeeded, no other
driver acquired an error, and retained humidity applications were not adjacent to the event. The 16 ms guard therefore
fixes the scheduler-boundary violation but does not eliminate the physical NACK class. The run remains useful for a
comparable 24-hour rate; further changes require an isolated transport/hardware A/B rather than another assumed delay.

## Next bring-up sequence

1. Close the remaining sensor-I2C electrical, default-endpoint timing, timeout, and software-recovery
   package before treating the working per-endpoint bench adapter as the final populated-bus service.
   SCD30's accepted exception is implemented and hardware-verified, but it does not answer those common
   questions.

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

## Accepted RTC contract pending hardware arrival

The final local PoC targets the ordered DS3231-family mini-module at address `0x68` on I2C1 SDA GPIO15/SCL
GPIO7. Power is 3.3 V, the RTC endpoint is 100 kHz, and GND/SDA/SCL/VCC are the only required module pins;
the pictured NC remains disconnected. PoC requires no `INT/SQW` or 32.768 kHz output.
Add the RTC endpoint and accept the module only after the delivered board passes the checks below.

The RTC stores UTC. These hardware-specific rules belong to the concrete DS3231 system-peripheral driver,
not the common wall-clock service. A coherent DS3231 calendar read is structurally valid only when every
used BCD nibble is decimal, seconds/minutes/hours are in their selected-mode ranges, the month is 1 through
12, and the day exists in that month/year including leap-year handling. April 31, February 29 in 2025, or
a field containing BCD digit `A` are invalid. The weekday register is only range-checked or ignored because
DS3231 lets the writer define it; presentation derives weekday from the date. Clear `OSF` plus a
structurally valid read means operationally valid, not externally proven accurate. A later RTC driver
replaces these device rules behind the same normalized wall-clock contract.

At boot a valid RTC seeds the ESP32 system wall clock. Manual or NTP synchronization writes both clocks,
clears `OSF`, and verifies calendar readback. Display/local scheduling applies a separately configured time
zone. RTC validity is independent of accepted inventory, and no NVS synchronization/trust marker exists.
Monotonic time remains authoritative for runtime scheduling, freshness, retry, timeout, and hysteresis.

Arrival acceptance records and verifies:

1. actual IC marking and board revision;
2. backup-cell marking/chemistry and whether any charging path is safe for that chemistry;
3. module pull-ups and 3.3 V idle SDA/SCL levels;
4. address `0x68`, coherent read, UTC write/readback, invalid-calendar rejection, and `OSF` behavior;
5. retained elapsed time after main power removal and restoration;
6. independent sensor acquisition while RTC is absent or invalid;
7. continuity and observed drift during the `NFR-011` run, without making a certified accuracy claim;
8. fastest-endpoint populated-bus operation after a concrete touch/display assembly is accepted.

The primary RTC reference is the [Analog Devices DS3231 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/ds3231.pdf).
