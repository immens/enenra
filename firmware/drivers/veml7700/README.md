# VEML7700 local-system light driver

Implements `LIGHT-001` through `LIGHT-005`. This board peripheral is deliberately not an
`ISensorDriver`: no environmental provider, inventory, canonical capability, assessment, history,
or MQTT metric is registered. The public value is `core::AmbientLightSnapshot` for diagnostics and
future presentation policy. Automatic brightness is not implemented by this driver.

## Manufacturer reference audit

- **Official implementation:** no Vishay source repository found on the manufacturer product page,
  GitHub, or the Espressif Registry search on 2026-09-03. ESP-IDF v6.0.2 has no VEML7700 driver.
- **Reviewed revision:** not applicable (manufacturer documents, not incorporated source).
- [Datasheet 84286](https://www.vishay.com/docs/84286/veml7700.pdf), rev. 1.8, 28-Nov-2024:
  16-bit little-endian registers; `0xC481` identity at register 7 for 7-bit address `0x10`;
  configuration/shutdown, supported gain/integration, 400 kHz transport, and full-scale ALS.
- [Application note 84323](https://www.vishay.com/docs/84323/designingveml7700.pdf), 06-Mar-2025:
  2.5 ms wake-up, resolution table, low-gain high-light polynomial, power-saving and optical caveats.
  Its prose retains older register-count wording; the explicit ID table in the datasheet governs.
- `esp-idf-lib/veml7700` 1.0.7, reviewed commit
  [`78c39579d6d5b1a0cc06e3af6da78fe41e181792`](https://github.com/esp-idf-lib/veml7700/tree/78c39579d6d5b1a0cc06e3af6da78fe41e181792):
  rejected as a runtime dependency. It owns an `i2cdev` mutex/transport, probes by ACK, truncates lux,
  and uses the old 0.0036 base resolution rather than the current 0.0042. No code was copied.
  Native IDF transport remains behind the existing shared-bus adapter.

## Maintained behavior

- Optional `ENENRA_DRIVER_VEML7700`, enabled in the default profile, excluded by no-sensors.
  `ENENRA_DRIVER_ROLE=local_system` makes integration checks require ordinary source exclusion and
  host evidence without inventing environmental registration/capacity contributions.
- I2C1 GPIO15/GPIO7, `0x10`, 400 kHz, 100 ms maximum transaction wait. No CRC exists in this protocol;
  transport success cannot detect every corrupted light word.
- Positive ID precedes writes. Set gain 1/4 and IT 100 ms while shut down; disable power saving,
  enable ALS, read back both settings, then wait a conservative 203 ms before acquisition.
- Continuous sensor integration; one ALS read each second, with 0.2688 lx/count and the manufacturer
  correction above 1000 uncorrected lux. Fixed low gain avoids high-gain nonlinearity and autorange
  state. Full-scale is `saturated`, a lower bound, not a failed sample. No calibrated accuracy claim.
- One transaction per `service()`, fixed storage, no sleeps, tasks, heap, filters, or NVM writes.
  ID/config/read failure retains the sample as non-current and retries initialization after 30 s.
  Current error clears on successful acquisition; last failure/time and saturating counter survive.
- No safe internal fault register, ready flag, documented maintenance operation, or unique serial is
  exposed by this part. Constant readings alone are not proof of a stalled sensor.
- The driver does not reset the bus, rescan environmental sensors or change brightness.

## Verification

`firmware/tests/host/drivers/veml7700/` covers ID, readback, endian order, settling, cadence, darkness,
fractional and corrected lux, saturation, per-phase transport failures, retained evidence, and deadlines.
On 2026-09-03 the ordinary target image confirmed ID `0xC481`, configuration readback, and current
readings around 118–122 lx, with no light-driver errors through six minutes. Web diagnostics passed
live 390/1280-pixel layout and explicit refresh checks. The environmental inventory remained 7/7.
The [2026-12-13 bench check](../../../docs/WORK_HISTORY.md#veml7700-saturation-and-recovery)
observed darkness, full scale and recovery on the next sample. Calibrated lux accuracy
and final enclosure optics remain unverified. Original task evidence is retained in
[`VEML7700-LIGHT-01`](../../../docs/archive/VEML7700_LIGHT_01_2026-09-03.md).
