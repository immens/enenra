# Bosch BMP58x driver

Implements `BMP58X-001` through `BMP58X-005`. The driver supports one BMP580 or BMP581
on the sensor I2C bus, at `0x46` or `0x47`. Both respond with chip ID `0x50` at register
`0x01`. This yields the common BMP58x model and a family/bus/address/ID fallback identity.
BMP585 (`0x51`) is outside this profile. Use `0x47` for BMP58x if SHT4x physically occupies `0x46`.

The driver reports already compensated pressure in hPa and temperature in °C. Canonical source
priority prefers its pressure and uses its temperature as a fallback. The existing pressure
capability feeds CO2 compensation. No humidity capability, driver input, or maintenance operation
is provided.

## Manufacturer reference audit

- **Official implementation:** [Bosch BMP5 SensorAPI](https://github.com/boschsensortec/BMP5_SensorAPI).
- **Reviewed revision:** `3bd7c260419e4d08d7fa28343f27e0e6dd276411` (v1.5.0).

Also reviewed [BMP580 datasheet BST-BMP580-DS004-02](https://cdn-shop.adafruit.com/product-files/6411/BMP580.pdf) and
[BMP581 datasheet BST-BMP581-DS004-13](https://www.bosch-sensortec.com/media/boschsensortec/downloads/datasheets/bst-bmp581-ds004.pdf).
The shared measurement domain and the station's pressure qualification policy agree for both models.
The driver does not report model-specific accuracy figures.
The fixed sequence agrees with the manufacturer on ID, POR/reset completion, NVM flags, oversampling,
power mode, data-ready and six-byte little-endian compensated output. Temperature is signed Q8.16.
Pressure follows SensorAPI's unsigned integer/64 Pa decode. The datasheet register tables call the
pressure code signed, but every code in the admitted 300–1250 hPa range has its sign bit clear, so
the decodes agree on all admitted frames. Neither model supplies an I2C frame checksum.

The driver uses Enenra's bus adapter for the manifest-pinned ESP-IDF combined I2C write/read facility.
The Registry BMP585 package targets a different chip ID and uses GPL licensing. Bosch's SensorAPI
is a reference here. Its synchronous callbacks and common NVM/FIFO features are outside the scheduled
fixed-profile path. Project code uses the documented register surface without copying or linking it.

The runtime waits five scheduler milliseconds after a soft reset, checks POR and NVM, then disables
deep standby and waits four milliseconds for standby. It enables x1 temperature and pressure and the
data-ready status source. Reset defaults supply bypass IIR,
disabled FIFO and a disabled interrupt output pin. One forced conversion starts every second.
First poll is after 8 ms; lack of readiness is polled every 5 ms up to a 30 ms deadline. Each
ordinary sample uses three bus operations. A failed sample clears any residual ready flag before
the next trigger. There is no separate warm-up. The first accepted frame makes the driver operational.

The NVM status byte is read with the readiness status and is reported in device diagnostics.
Persistent NVM faults use common recovery, and a reset detected during normal operation forces
reconfiguration. No NVM command is sent. Pressure outside the documented accuracy interval remains
numeric with an accuracy caveat inside the admitted range. Transport errors and samples outside the
measurement range retain distinct statuses. The implementation uses no task, queue or allocation of its own.

## Verification

- BMP58x host suite passed 4 cases and 72 assertions for probe, conversion, quality, bounded readiness,
  native transport detail, NVM status and recovery. Shared tests cover endpoint claims and source rank.
- `./tools/check.sh full --metrics` passed all 14 stages, including recompilation of the default and
  no-sensors profiles. Ordinary image size is 1,804,928 bytes. The target provider occupies 640 bytes
  of static storage, including the driver and probe state. The additional inventory entry brings the
  Web snapshot storage to 24,952 PSRAM bytes, within its updated 25 KiB guard.
- Ordinary application flash passed on 2026-11-25 without erasing NVS. At 29 seconds the running ELF
  matched over LAN, the station reported ready, and all seven previously accepted entries were preserved.
- After the owner accepted the rescan, BMP58x was operational at `0x47` and all six accepted devices
  matched. At about 149 seconds, all six were operational with zero acquisition errors and BMP58x
  reported no device-status faults. Five consecutive API reads observed advancing canonical pressure
  timestamps and valid quality. SHT4x stayed canonical for temperature. SCD30 reported successful
  application of pressure from BMP58x and later unchanged encoded values. CO2 resumed after warm-up.
  These checks verify the bench setup and data flow. Sustained robustness and measurement accuracy remain unmeasured.
