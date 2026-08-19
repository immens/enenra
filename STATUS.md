# Project status

Last updated: 2026-08-19

Stage: phase 6 — remaining sensor drivers

Active item: none

## Current outcome

`SPS30-01` is complete. The optional SPS30 component positively identifies product type `00080000`
and a CRC-valid manufacturer serial at `0x69`, starts big-endian float measurement, polls data-ready at
one-second cadence, and atomically publishes all ten manufacturer outputs. It uses the common bounded
lifecycle with a 30-second `degraded/warming_up` initialization gate, three-second freshness, three-error
stop/start recovery, and five-minute positive re-probe. Automatic fan-cleaning configuration remains
unchanged; no maintenance operation or persistent sensor write was added.

The common operation result now returns a driver-owned `std::span<const Metric>` with a documented
lifetime instead of copying a three-element result container. Existing SCD41, Bosch, and SGP30 drivers
retain their own fixed metric storage, while SPS30 can expose one complete ten-metric physical frame
without dynamic allocation, a greater-than-1 KiB copied return object, or multi-cycle partial
publication.

Canonical PM2.5 and PM10 feed the accepted `indoor_attention_v1` particulate branch. Its two fixed
300-bucket one-second windows retain no unbounded history, enforce gap/reset and partial-input behavior,
and apply the accepted bands, recovery margins, dwell, dominant-factor, and action rules. The target
snapshot now reports all sixteen canonical metrics and a complete CO2/particulate/TVOC/comfort summary.

`DIAG-UART-01` is complete. ESP-IDF requires the custom-UART choice to expose a non-default console
rate, so the maintained profile keeps UART0 on the reference GPIO43/GPIO44 pins and fixes both console
and monitor at 576000. Native USB Serial/JTAG remains the independent secondary console. Clean profiles,
the all-DEBUG build, a successful flash, and a monitor invocation at the new rate prove the configuration.

The logging-level audit found no driver-specific asymmetry. Common orchestration emits bounded INFO
identity, lifecycle, and periodic health records for every detected driver; raw measurements for all
four drivers remain DEBUG. Source changes, periodic canonical/evaluator summaries, and rate-limited
driver-input application retain INFO; actionable acquisition/recovery faults retain WARN/ERROR. The
selected device produced each expected owner tag at its intended level.

## Selected-hardware evidence

The SPS30 acceptance run used the final 208,160-byte (`0x32d20`) all-project DEBUG image then available.
`DIAG-UART-01` subsequently rebuilt and flashed the same four-driver composition as a 208,144-byte
(`0x32d10`) image through native USB at `<serial-port>`; ESP-IDF monitor explicitly opened at
576000 on the populated GPIO5/GPIO6 bus.

- SCD41 positively matched serial `<sensor-serial>` at `0x62`.
- BME280 positively matched chip ID `0x60` at `0x76`, fallback instance `<fallback-instance>`.
- SGP30 positively matched manufacturer serial `<sensor-serial>` at `0x58`.
- SPS30 positively matched product type `00080000` and manufacturer serial
  `<sensor-serial>` at `0x69`, advertising ten capabilities.
- Before the SPS30 startup gate, complete frames were visible only as raw
  `degraded/warming_up` diagnostics and canonical particulate metrics remained unavailable.
- After the gate, SPS30 changed to `operational`; all ten raw and canonical outputs were `valid/none`
  with SPS30 provenance. One final observed frame contained PM1.0/PM2.5/PM4/PM10 mass values
  `1.557/1.633/1.633/1.633 ug/m3`, number concentrations
  `10.507/12.187/12.233/12.238/12.240 particles/cm3`, and typical particle size `0.506 um`.
- The evaluator reported `particulate=good/degraded/warming_window`, which is the expected bounded
  state before five minutes of valid PM2.5/PM10 history exist.
- At the accepted snapshot all four drivers were `operational`; SPS30 reported `last_error=0`,
  `consecutive_errors=0`, and `recovery_cycle=0`.
- The 576000 audit run positively identified the same four devices, emitted an INFO health snapshot for
  each one, and emitted DEBUG raw measurements under `scd41`, `bosch_env`, `sgp30`, and `sps30`.

This proves positive identity, command/CRC/float conversion, startup gating, canonical routing,
particulate-evaluator integration, and short stable acquisition on the selected bench. It does not
prove sensor accuracy, five-minute on-device window completion, long-duration fan behavior, final
populated-bus recovery, or assembled-device acceptance.

## Validation record

- `./tools/check.sh quick`: passes; normal host suite passes 11/11 CTest executables.
- `./tools/check.sh full`: passes; the same 11/11 pass under ASan/UBSan, followed by formatting,
  embedded policy, shell syntax, patch whitespace, Clang-Tidy, the four-driver integration analyzer,
  and clean default/no-sensors target profiles.
- SPS30 protocol/provider/driver tests cover official commands, CRC and float order, positive/negative
  identity, data-ready handling, atomic ten-metric publication, warm-up boundary, physical-domain and
  cumulative-bin validation, freshness descriptors, consecutive measurement errors, recovery,
  re-probe, unsupported maintenance, shutdown, and static registration.
- Particulate evaluator tests cover the 300-bucket window, exact PM2.5/PM10 bands, warm-up, gaps/reset,
  capacity, partial input, hysteresis, dominant factor, action, and pipeline output.
- Clean generated default and no-sensors configurations both contain 576000 console-UART and monitor
  symbols; the build-profile checker enforces them and the all-DEBUG profile contains the same values.
- Ordinary enabled image: 205,504 bytes; no-sensors image: 133,264 bytes; dependency-closure delta:
  72,240 bytes.
- Direct SPS30 attribution: 3,984 bytes code, 682 bytes read-only data, and 1,256 bytes static RAM.
  Shared core, Sensirion codec, I2C, and target-composition costs are reported separately.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on the final `Q-HW-005`/`Q-HW-008` timing, clock-stretching, electrical,
  timeout, and software-recovery contract. The working 100 kHz/100 ms fixed-endpoint bench adapter is
  evidence, not that final contract.
- SCD30 at `0x61` has scan-level ACK evidence only and still lacks its accepted timing, warm-up,
  freshness, recovery, and maintenance profile.
- Accepted-inventory persistence and explicit new/replaced-device acceptance remain unimplemented;
  `Q-SENS-015` stays deferred to its P1 persistence slice.
- SPS30 manual cleaning/interval control, SGP30 baseline persistence, numeric release budgets, CI, long
  hardware runs, and assembled-product accuracy methods remain outside the completed slice.
- The OLED-like device at `0x3C` remains outside the active headless profile.

## Recommended next action

Close `REQ-I2C-01` before enabling SCD30 clock stretching, or take `REQ-ROUND-04` to close the remaining
local UI, persistence, reliability, and PoC acceptance decisions. No next task is active.
