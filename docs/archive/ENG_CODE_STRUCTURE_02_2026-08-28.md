# ENG-CODE-STRUCTURE-02

Archived 2026-08-28.

Requirements: ARCH-009, ARCH-011, ARCH-013, ARCH-017, ARCH-022 through ARCH-024; TEST-002,
TEST-011; NFR-008 through NFR-010.

## Objective and scope

Make source ownership visible in the physical tree, remove private compatibility-only wrappers and current
development-data migration residue, and consolidate duplicated immutable values without changing product
behavior or adding embedded cost.

## Outcome

- Production code is grouped under `firmware/core`, `firmware/shared`, `firmware/services`,
  `firmware/presentation`, `firmware/drivers`, and `firmware/main`; host tests mirror those groups.
- The Sensirion I2C word/CRC helper is under `firmware/drivers/common/sensirion_i2c`; it remains a normal
  ESP-IDF component used only by applicable sensor drivers.
- Web uses the shared allocation-free JSON reader/writer directly. Its two private compatibility forwarding
  headers were removed; the public Web sink name remains a semantic API boundary.
- The configuration codec accepts only its exact current schema. Unsupported-format and corruption detection
  remain explicit, while no development migration, fallback reader, legacy setting alias, or automatic rewrite
  is present.
- The default time-zone value has one byte-array definition. The project NVS partition name is one platform
  constant shared by initialization and the three namespace adapters.
- Registration headers, component boundaries, and incompatible-record status values were retained because they
  express build composition or storage safety rather than compatibility scaffolding.

## Verification and target evidence

- `./tools/check.sh quick` passes.
- `./tools/check.sh full --metrics` passes all 13 stages: 26 normal/sanitized host executables,
  formatting/policy/portability checks, parallel Clang-Tidy over 79 files, protected-storage target,
  reproducible Web assets, and driver/OLED target profiles.
- Images are 1,265,552 bytes ordinary, 1,274,240 bytes protected-storage, and 1,192,768 bytes no-sensors.
- The complete flash on `<serial-port>` was erased, then the verified ordinary image was flashed.
  A 26-second UART observation showed stable boot and active sensor acquisition without panic or reset loop.
  SPS30 emitted its existing typed `accuracy_not_guaranteed` warnings for extreme measurements.
- Ordinary WARN logging intentionally does not expose the successful first-enrollment INFO event. No network
  was joined or changed during verification; the erased target therefore requires normal owner/network setup.
