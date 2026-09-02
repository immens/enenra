# SHT4x driver component

This component owns the Sensirion SHT4x one-byte command protocol and one fixed-storage provider/driver
instance. The provider accepts CRC-valid non-zero family serial evidence at the manufacturer's `0x44`,
`0x45`, or `0x46` endpoints. It reports the family-level `SHT4x` model and emits
`sht4x.temperature` and `sht4x.relative_humidity`. The protocol has no product-ID command and the opaque
serial has no documented model encoding, so the driver deliberately does not infer SHT40, SHT41, SHT43,
or SHT45. Those variants share the maintained protocol, capabilities, source domain, and product preference.

The runtime path issues high-precision single-shot measurements every two seconds and reads the complete
six-byte CRC-protected response after an 11-ms non-blocking deadline. It uses the manufacturer conversion,
crops relative humidity to the physical 0-100% interval, and retains cropped humidity or temperature outside
the specified -40 to 125 C interval as usable `degraded/accuracy_not_guaranteed` evidence. Three failures
enter the common bounded lifecycle; recovery uses device-specific soft reset and same-serial revalidation.
The driver has no task, input, persistence, heater action, or user maintenance operation.

## Manufacturer reference audit

- **Official implementation:** [Sensirion embedded I2C SHT4x](https://github.com/Sensirion/embedded-i2c-sht4x)
- **Reviewed revision:** `1b6d7148a704618ff5fdedf3b13247f5cdc3f5e5` (2026-09-02)
- **Product documentation:** [SHT4x datasheet D1 version 7.3](https://sensirion.com/resource/datasheet/sht4x)
- **Registry/platform assessment:** pinned ESP-IDF v6.0.2 contains no SHT4x driver/example and the
  official Espressif Component Registry contains no Espressif SHT4x package. Third-party registry entries
  `pedrominatel/sht4x` 0.3.0 and `k0i05/esp_sht4x` 1.2.7 have weaker provenance than the manufacturer source.
- **Compared surface:** supported addresses, serial command and framing, CRC, high/medium/low precision
  commands, conversion/cropping, command duration, soft reset, heater commands/duty limit, and error behavior.
- **Result and deliberate differences:** commands, CRC, conversion, and delays follow the official source.
  The implementation repository's model list names SHT40/SHT41/SHT45, while the newer manufacturer
  datasheet also classifies SHT43 under the same command set. The reviewed variants differ in stated
  accuracy class and packaging/address options, but not in any Enenra capability, admissible domain,
  quality, timing, lifecycle, input, maintenance, persistence, or product-preference behavior; runtime
  identity therefore remains family-level.
  Enenra does not incorporate the source because its blocking calls, global address/buffer state
  and generic HAL do not support per-instance fixed ownership, non-blocking lifecycle, typed
  diagnostics, host tests or optional build exclusion. Enenra omits all heater commands because
  they deliberately perturb ambient
  measurements and no current product requirement authorizes them.

## Requirement-linked evidence

| Slice | Relevant requirements | Evidence |
|---|---|---|
| Family identity and opaque-variant boundary | `DISC-001`-`DISC-006`, `DRV-003`, `SHT4X-001` | CRC/non-zero serial protocol and provider host cases; target inventory after controlled rescan |
| Driver lifecycle and measurement | `DRV-001`-`DRV-025`, `DRV-035`, `DRV-036`, `SHT4X-002`-`SHT4X-006`, `DATA-001`-`DATA-031` | command/read timing, exact conversion, CRC, cropping/quality, recovery, same-serial re-probe, maintenance rejection, and shutdown host cases |
| Product source selection | `AGG-001`-`AGG-012`, `SHT4X-007` | complete/subset source-preference catalogue tests and target canonical provenance |
| Build integration/exclusion | `ARCH-004`, `ARCH-006`, `ARCH-022`, `DRV-021`, `TEST-002`, `TEST-009` | integration analyzer plus default/no-sensors target graphs |

The component contains no code from the reference implementation. The references do not
claim assembled-device accuracy or physical verification before the target evidence is recorded.
