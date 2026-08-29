# REQ-FACTORY-RESET-UX-01

Date: 2026-08-29

Requirements: `HW-028`, `CFG-006`, `UI-021`, `UI-029`, `REC-005`, `REC-006`, `STORE-003`, `SEC-009`

## Outcome

- `DEC-154` supersedes the earlier active-high application-owned proposal in `DEC-151`.
- Pinned ESP-IDF v6.0.2 bootloader factory reset owns GPIO8 active low with its internal pull-up and a continuous
  three-second hold.
- A confirmed hold erases only `enenra_data`; OTA-data erase remains disabled and the selected application continues
  into first enrollment. Early release preserves project data by the pinned bootloader contract.
- The obsolete runtime `SystemControl` factory-reset state/action, station executor branch, project-NVS erase method,
  and host test were removed. Web and diagnostics retain explanation-only authority.

## Existing-component assessment

Use the built-in `BOOTLOADER_FACTORY_RESET` path in pinned ESP-IDF, including
`bootloader_common_check_long_hold_gpio_level()` and `bootloader_common_erase_part_type_data()`. Reject another
project GPIO/debounce state machine, custom bootloader component, or registry dependency because the SDK facility
already owns the complete required behavior before application storage opens.

## Verification

- `./tools/check.sh quick`: passed.
- `./tools/check.sh full`: passed normal/sanitized host tests, Clang-Tidy, protected-storage target, reproducible Web,
  and ordinary/no-sensors profile checks.
- Generated ordinary, protected-storage, and no-sensors configurations all retained GPIO8 active low, three seconds,
  `enenra_data`, and disabled OTA-data erase.
- Canonical ordinary target build passed at 1,312,640 bytes and was flashed with its bootloader through
  `<serial-port>`.
- Owner-observed physical target reset behavior: accepted.
