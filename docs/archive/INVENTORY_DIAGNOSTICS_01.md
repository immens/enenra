# INVENTORY-DIAGNOSTICS-01

Completed: 2026-08-26

Requirements: `ARCH-025`, `DISC-009` through `DISC-019`, `DIAG-007`, `DIAG-008`, `DIAG-011`,
`WEB-001`, `WEB-009`, `NFR-010`, `STORE-003`, `STORE-010`

## Outcome

- Added one profile-sized, presentation-neutral `InventoryDiagnosticsSnapshot` built only from complete accepted
  and observed sets. It carries repository load/detail, current control/proposal state, complete reconciliation,
  per-accepted matched/missing/replaced results, and additional observed devices.
- Kept the station task as the sole repository, discovery, reconciliation, and `SystemControl` owner. The Web task
  receives one fixed self-contained copy and neither scans hardware nor infers matching or mutation policy. An
  in-progress controlled rescan continues publishing the preceding coherent observation until a complete result
  can replace it.
- Added `GET /api/diagnostics/inventory` and a generated-Web Diagnostics panel for accepted versus observed
  hardware. Startup/unavailable state is explicit, JSON is bounded and chunked, and no credential, sensor value,
  persistence mutation, or raw competing source is exposed.
- Removed a client-owned source of spurious TCP resets found during target verification. Short read-only requests
  now finish when a page becomes hidden or a view is retired, while late results are ignored; the four on-demand
  diagnostics reads run sequentially because ESP-IDF dispatches them on one synchronous HTTP task. Explicit abort
  timeouts remain only in state-changing transaction recovery.

## Cost

- `InventoryDiagnosticsSnapshot` is 2,008 bytes on ESP32-S3. The station snapshot, publication copy, and HTTP
  scratch copy reserve 6,024 bytes total without dynamic allocation or holding the shared mutex over socket I/O.
- The clean full-gate images before the final client-only socket correction were: ordinary 1,051,760 bytes,
  protected-storage 1,060,496 bytes, and no-sensors 979,120 bytes. Relative to the preceding baseline these add
  9,136, 9,200, and 9,072 bytes respectively.
- The final reproducible embedded Web bundle is 44,690 bytes. The exact ordinary image rebuilt and flashed after
  the client correction is 1,051,776 bytes; the 16-byte difference is not a separate firmware service or buffer.

## Evidence

- Host tests cover matched, missing, replaced, additional, startup/unavailable, rescan proposal, invalid input,
  repository faults, JSON chunk bounds, identity/capability encoding, and secret absence.
- `./tools/check.sh full` passed before the final client-only correction, including 23 normal/sanitized host
  executables, formatting/policy checks, parallel Clang-Tidy, protected target, reproducible generated Web, and
  ordinary/no-sensors dependency-graph evidence. After that correction, `./tools/check-web-assets.sh` and
  `./tools/check.sh quick` passed and the exact ordinary target rebuilt successfully.
- The exact 1,051,776-byte ordinary image was flashed to the reference ESP32-S3. The owner reloaded the Web client,
  traversed Status, Diagnostics, Settings, and Diagnostics again, then left Diagnostics visible for more than one
  system-health polling interval. UART showed no `httpd_txrx` send/receive error; only independent sensor warnings.
- The owner visually confirmed that the complete `Accepted hardware inventory` panel is present on Diagnostics and
  renders through its final accepted-device records before the following `Applied driver inputs` panel.
- The Web page remained reachable from the owner's LAN client. The agent execution environment had no route to
  that LAN address and therefore did not treat its own browser reachability as target evidence.

## Remaining boundary

These diagnostics are read-only. Controlled rescan, proposal acceptance/rejection, topology
rebuild, and their authorized
Web workflow remain a separate task over the existing `SystemControl` authority. Factory reset and password-only
recovery continue to require the separately specified local-confirmation path and are not implied by Web inventory
authority.
