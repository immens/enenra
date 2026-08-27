# `DATA-PLACEMENT-PSRAM-01`

Requirements and decision: `HIST-005`, `NFR-009`, `NFR-010`, `NFR-017`, `DEC-142`.

## Outcome

- `TrendHistoryStorage` now owns only the fixed 288-bucket, 32,256-byte backing array. The host-testable
  `TrendHistoryService` retains less than 1 KiB of hot metadata and receives the store by a fixed non-owning
  reference; neither side allocates dynamically.
- The maintained ESP32-S3 composition places the one store in external BSS with `EXT_RAM_BSS_ATTR`, verifies PSRAM
  initialization and the object's external address before exposing the service, and has no internal-heap fallback.
  Host tests use ordinary value-initialized storage behind the same ESP-IDF-free public contract.
- The profile enables pinned ESP-IDF's external-BSS policy. In addition to Enenra's store, this permits only objects
  explicitly annotated by their ESP-IDF owners as external-RAM-safe to move; the observed build moves 14,228 bytes
  of lwIP/Wi-Fi/WPA state. Normal linker BSS initialization clears all such storage.

## Existing-component assessment

- **Use:** pinned ESP-IDF v6.0.2 external-RAM Kconfig/linker support and `esp_psram_is_initialized()` plus
  `esp_ptr_external_ram()` for placement validation.
- **Adapt:** project-owned storage/service separation is required because ESP-IDF does not own the history layout or
  its host contract.
- **Reject:** official Registry `espressif/esp_flash_dispatcher` v1.0.3 addresses flash calls from PSRAM-backed task
  stacks, and `espressif/ramfs` v0.1.0 is a heap-backed filesystem; neither provides static typed placement.
  Third-party allocator wrappers contradict fixed ownership. External no-init plus a manual clear would duplicate BSS
  initialization and retain the 14,228 bytes of owner-approved ESP-IDF state in scarce internal RAM.

## Verification

- All 24 normal host tests passed; focused coverage retains history behavior and checks the exact 32,256-byte backing
  bound, the 1 KiB hot-state bound, and the combined 36 KiB guard.
- Target map evidence places `trend_history_storage` at external address `0x3c100000` with size `0x7e00`. External
  BSS is 46,484 bytes total: 32,256 bytes project history plus 14,228 bytes pinned ESP-IDF state.
- `StationRuntime` fell from 79,912 to 47,664 bytes. Target DIRAM use fell from the preceding 218,048-byte baseline
  to 171,664 bytes; internal BSS fell from 100,752 to 54,288 bytes. Alignment accounts for the 20-byte difference
  between the 46,484-byte external section and the 46,464-byte internal-BSS reduction.
- `./tools/check.sh quick` and `./tools/check.sh full` passed normal/sanitized host tests, formatting and policy gates,
  parallel Clang-Tidy, protected target, reproducible Web assets, and driver/OLED graph evidence. Full-gate images were
  ordinary 1,084,128 B, protected-storage 1,092,832 B, and no-sensors 1,011,264 B.

## Residual limits

- N16R8 remains the maintained development profile, not the accepted minimum product module. A smaller or no-PSRAM
  profile requires explicit placement and complete-feature heap/stack/concurrency evidence.
- A pinned ESP-IDF update may change which dependency-owned objects are annotated for external BSS; target map/resource
  evidence must therefore be refreshed at such an update.
