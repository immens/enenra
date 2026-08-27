# `HW-PSRAM-80MHZ-01`

Requirements and decision: `HW-005`, `NFR-009`, `NFR-017`, `DEC-143`.

## Outcome

- The maintained N16R8 target explicitly selects Octal PSRAM at 80 MHz. Pinned ESP-IDF's conservative 40 MHz
  default is no longer inherited, and its experimental Octal 120 MHz mode remains excluded.
- This is the maximum guaranteed by the official ESP32-S3-WROOM-1 memory specification. The target build confirms
  `CONFIG_SPIRAM_MODE_OCT=y`, `CONFIG_SPIRAM_SPEED_80M=y`, and `CONFIG_SPIRAM_SPEED=80`.
- The owner identified the earlier latency comparison as non-equivalent: the high sample came from the first
  post-start diagnostic window, while the preceding baseline was observed after roughly 1.5 hours. Subsequent
  assessment therefore compares like-for-like steady-state windows and does not attribute one startup maximum to
  PSRAM bandwidth.

## Verification

- `./tools/check.sh quick` and `./tools/check.sh full` passed normal/sanitized host tests, formatting and policy
  gates, parallel Clang-Tidy, protected target, reproducible Web assets, and driver/OLED graph evidence.
- Full-gate images were ordinary 1,086,448 B, protected-storage 1,095,152 B, and no-sensors 1,013,552 B. Relative to
  the 40 MHz build, the first two grew 2,320 B and no-sensors grew 2,288 B.
- The ordinary 80 MHz target uses 174,028 B DIRAM, 2,364 B more than the 40 MHz build, while external BSS remains
  exactly 46,484 B. This bounded cost comes from the higher-speed timing/tuning support, not relocated project data.
- A clean ordinary build reproduced the 1,086,448-byte image and was flashed successfully through the detected
  reference-target serial port. Long-run latency comparison remains observation evidence rather than a completion
  gate for selecting the manufacturer-supported frequency.
