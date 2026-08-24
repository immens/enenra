# Recent delivery completions archived on 2026-08-24

## `SEC-PROTECTED-NVS-01`

One target-side `ProjectNvsPartition` now owns initialization, deinitialization, and erase of
`enenra_data`; configuration and inventory namespaces cannot open before it is ready. The ordinary profile
reports explicit plaintext development mode. The protected profile verifies a pre-existing read-protected
`HMAC_UP` key, derives and zeroizes transient XTS configuration through ESP-IDF, secure-initializes only the
project partition, and exposes typed fail-closed status. Production source policy rejects implicit HMAC-key
generation and eFuse-write calls; factory reset never alters eFuse state.

The all-optional GCC image compiled/linked the protected path at 326,864 bytes. The ordinary 297,232-byte
image contained only plaintext project-partition references; the no-sensors image remained 134,368 bytes.
All 19 normal/sanitized host executables, Clang-Tidy, quick/full repository gates, clean default/no-sensors
target builds, and the focused all-optional target gate passed. No firmware was flashed, no real credential
was stored, and no eFuse was changed. Concrete key-block selection, owner-run provisioning, re-enrollment,
and passive-flash readout evidence remain `Q-SEC-003`.
