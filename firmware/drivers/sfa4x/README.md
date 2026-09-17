# SFA4x driver (SFA40)

The SFA40 provider passed host validation and a short connected acquisition test. Long-duration
stability and assembled-device accuracy have not been verified. The component supports SFA40 only.

Requirements: `SFA4X-001`–`SFA4X-005`, `ARCH-007`, `DATA-018`, `DATA-022`, `AGG-012`.

## Manufacturer reference audit

- **Official implementation:** Sensirion `embedded-i2c-sfa4x`.
- **Reviewed revision:** `1d7da43d9bd88ad5d9636d18807f52dbb6b86b4a` (2026-09-16).
- [SFA40 datasheet v1.0, April 2026](https://sensirion.com/media/documents/BEDBAF63/69E6445F/Datasheet_SFA40.pdf)
- [Sensirion embedded-i2c-sfa4x](https://github.com/Sensirion/embedded-i2c-sfa4x/tree/1d7da43d9bd88ad5d9636d18807f52dbb6b86b4a), reviewed commit `1d7da43d9bd88ad5d9636d18807f52dbb6b86b4a` (2026-09-16); generated SFA4x model 2.1.0.
- Exact pinned ESP-IDF 6.0.3 `esp_driver_i2c` via the existing `II2cBus` adapter and project Sensirion CRC-word helper. No official Espressif Registry SFA40 component was found on 2026-09-16. Reuse these existing seams, rather than incorporating the official driver's global buffer, blocking sleeps and HAL.

The datasheet and official implementation agree on address `0x5D`, start `0x00AC`, read `0xC0EB`,
stop `0x50D2`, serial `0x02CE`, CRC-checked word framing, the 0.1 ppb/tick conversion, and
autonomous continuous operation. The official implementation also exposes `0x03FF` product ID,
which is absent from datasheet v1.0; this driver does not use the undocumented command or infer
unlisted variants from it. The official stop helper waits 700 ms, whereas the datasheet states
25 ms execution. A conservative 700 ms non-blocking settling bound resolves that discrepancy for
idle-only serial reads. No upstream source code is copied or linked.

Probe verifies a CRC-valid nonzero 48-bit serial in idle mode. A serial-command NACK may mean the
device is still measuring after an MCU-only reset, so the provider stops continuous mode once,
waits 700 ms, and retries. Probe never tests concentration quality. Recovery likewise stops only
this device, waits, rechecks the same serial, and restarts continuous measurement. I2C General
Call reset is forbidden because the sensor bus has other devices.

One complete measurement frame contains HCHO, local RH, local temperature and status, all with CRC.
Only HCHO is an environmental source; the other two words are consumed by the sensor internally
and are not treated as ambient references. `status[0]` suppresses the first-minute zero; `status[1]`
marks usable values before the approximately ten-minute within-specification point. Values above
200 ppb remain usable but accuracy-limited until the 2000 ppb device output bound. No generic VOC,
Room-condition assessment, user calibration, self-test, runtime input, or algorithm persistence is
included. The driver does not run the multi-minute manufacturing self-test automatically.

The runtime holds one metric and small response frames, issues one read per second without a private
task, and uses the common three-error lifecycle and fixed retry policy. The 12-byte response plus
9-byte serial frame are stack-local; there is no project-owned allocation. The selected 100 kHz
sensor-bus endpoint is below the device's 400 kHz limit. The module requires 3.3 V logic and the
correct supply. Assembled-station accuracy remains unverified.
