# Project status

Last updated: 2026-08-19

Stage: phase 6 — remaining sensor drivers

Active item: none

## Current outcome

`ARCH-DOC-01` is complete. `docs/ARCHITECTURE.md` records the existing five-driver startup and recurring
data path, driver-input feedback, diagnostics/presentation boundary, interface inheritance, static
ownership, and non-owning fixed-capacity registrations without changing product behavior or
implementation contracts.
It also records that the target currently emits structured headless diagnostics and does not construct a
complete multi-device `StationSnapshot`; that contract must be revised before presentation implementation.

`SCD30-01` is complete. The optional SCD30 component positively identifies CRC-valid firmware and the
complete manufacturer text serial at `0x61`, verifies the existing two-second interval without writing
it, polls readiness once per second, and atomically publishes CRC-validated CO2, temperature, and
relative-humidity frames. It uses the common bounded lifecycle, a 120-second
`degraded/warming_up` gate, six-second freshness, device-specific reset/restart recovery, and five-minute
positive re-probe. ASC, calibration, offsets, altitude, measurement interval, and other persistent
settings remain unchanged.

The common manufacturer-serial contract now losslessly carries numeric or up-to-32-byte text identity
without allocation; the 64-bit instance ID remains only a deterministic runtime correlation value.
The target I2C adapter configures only endpoint `0x61` for 50 kHz, 200 ms SCL-wait, and 250 ms transaction
timeout. SCD30 consumes the existing optional canonical-pressure input through the common graph; no
model-specific upper-layer branch was added.

## Selected-hardware evidence

The SCD30 acceptance run flashed the five-driver all-project DEBUG image through native USB at
`<serial-port>`; ESP-IDF monitor opened at 576000 on the populated GPIO5/GPIO6 bus.

- SCD41 positively matched serial `<sensor-serial>` at `0x62`.
- BME280 positively matched chip ID `0x60` at `0x76`, fallback instance `<fallback-instance>`.
- SGP30 positively matched manufacturer serial `<sensor-serial>` at `0x58`.
- SPS30 positively matched product type `00080000` and manufacturer serial
  `<sensor-serial>` at `0x69`, advertising ten capabilities.
- SCD30 positively matched text serial `<sensor-serial>`, firmware `3.66`, and deterministic
  instance `<sensor-instance>` at `0x61`, advertising three capabilities.
- The target reported the SCD30 endpoint profile as 50 kHz, 200,000 us SCL wait, and 250 ms transaction
  timeout while the other devices retained their own endpoint settings.
- Canonical BME280 pressure around 986.5 hPa was applied through the common input graph to both SCD41
  and SCD30; absolute humidity continued to feed SGP30 independently.
- Before 120 seconds, SCD30 frames such as 462.775 ppm, 28.840 degrees C, and 37.363% RH appeared only
  as raw `degraded/warming_up` diagnostics while SCD41 remained the canonical CO2 source.
- After the gate, SCD30 became `operational`; valid readings such as 446.723 and 448.988 ppm became
  canonical CO2 with SCD30 provenance because priority 40000 outranks SCD41 priority 30000.
- SCD30 reported no acquisition, input-application, or recovery failure during the observation.

This proves SCD30 positive identity, command/CRC/float conversion, endpoint-specific transport,
startup gating, priority selection, pressure-input routing, and short stable acquisition on the selected
bench. It does not prove sensor accuracy, long-duration stability, final populated-bus recovery, or
assembled-device acceptance.

## Validation record

- `ARCH-DOC-01`: `./tools/check.sh quick` passes all 13 host executables, the five-driver integration
  contract, formatting, embedded policy, shell syntax, and patch-whitespace checks. The architecture
  guide was compared with the current interfaces, concrete driver headers, and target composition.
- `./tools/check.sh quick`: passes; normal host suite passes 13/13 CTest executables.
- `./tools/check.sh full`: passes; the same 13/13 pass under ASan/UBSan, followed by formatting,
  embedded policy, shell syntax, patch whitespace, Clang-Tidy, the five-driver integration analyzer,
  and clean default/no-sensors target profiles.
- SCD30 protocol/provider/driver tests cover official commands, CRC/float/text-serial/firmware behavior,
  positive/negative identity, configuration mismatch, readiness, atomic frame validation, warm-up,
  freshness, pressure input, all recovery stages, complete failed-to-reprobe timing, unsupported
  maintenance, shutdown, conformance, and static registration.
- Ordinary enabled image: 213,872 bytes; no-sensors image: 133,264 bytes; dependency-closure delta:
  80,608 bytes.
- Direct SCD30 attribution: 5,225 bytes code, 386 bytes read-only data, and 744 bytes static RAM. Shared
  core, Sensirion codec, I2C, and target-composition costs are reported separately.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on the final `Q-HW-005`/`Q-HW-008` timing, clock-stretching, electrical,
  default-endpoint timeout, and software-recovery contract. The working endpoint profiles are evidence,
  not that final common contract.
- Accepted-inventory persistence and explicit new/replaced-device acceptance remain unimplemented;
  `Q-SENS-015` stays deferred to its P1 persistence slice.
- SPS30 manual cleaning/interval control, SGP30 baseline persistence, numeric release budgets, CI, long
  hardware runs, and assembled-product accuracy methods remain outside the completed slice.
- SCD41 enters lifecycle `operational` after its first accepted frame while retaining
  `degraded/warming_up` metric quality; SCD30 and SPS30 retain lifecycle `initializing` through their full
  warm-up gates. The distinction is currently permitted by their accepted profiles but deserves a
  separate consistency review before presentation maps lifecycle state.
- The OLED-like device at `0x3C` remains outside the active headless profile.

## Recommended next action

Before implementing presentation, define the complete bounded multi-device station-view contract that
will replace or revise the currently unused narrow `StationSnapshot`. Otherwise select the next bounded
phase-6 task or close the remaining `REQ-I2C-01` questions before implementing common discovery/recovery.
