# Project status

Last updated: 2026-08-27

Stage: phase 7 implementation

Active item: none; `WEB-INVENTORY-CONTROL-01` is complete.

## Current outcome

- The fixed-capacity product graph composes five maintained sensor families, canonical aggregation/evaluation,
  transactional configuration and inventory, volatile trends, network/captive Web, RGB, and optional SSD1306.
- Shared captive/LAN Settings separates credentials, IP/time, and descriptor-driven settings. Bounded station-owned
  transactions provide trial, commit, rollback, correlation, and secret-free observation; owner authorization never
  returns stored credentials.
- Ordinary firmware compiles WARN/ERROR only. Build-selected project tags provide isolated INFO/DEBUG; periodic
  successful pipeline records remain DEBUG.
- Read-only diagnostics expose a 32-record significant-event ring and profile-sized driver-input snapshot without
  moving event, source-selection, input, or driver policy into Web.
- A 2,008-byte presentation-neutral inventory-diagnostics snapshot now exposes accepted versus observed hardware,
  repository/control state, reconciliation, and rescan proposal state without partial scans or Web mutation
  authority. The station remains the only repository/discovery/`SystemControl` owner.
- Diagnostics now has a bounded authorized inventory-control adapter: strict rescan/accept/reject requests enter a
  depth-one mailbox, the station task alone invokes `SystemControl`, and a non-secret observer lets the browser
  recover correlation after an interrupted `202` response or reconcile its reset after a device restart against the
  authoritative inventory. Proposal contents still come only from inventory diagnostics; Web neither owns nor copies
  topology. Ordinary startup reconciliation is explicitly distinguished from the complete compiled-provider rescan.
- Short read-only Web requests now finish when visibility/view state changes instead of being deliberately aborted,
  and on-demand diagnostics are sequential. State-changing transaction recovery retains explicit abort timeouts.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA app slots,
  separate system/project NVS, OTA metadata, and coredump reserve.
- `./tools/check.sh full` passes all 23 normal/sanitized host executables, policy gates, parallel Clang-Tidy,
  protected target, reproducible Web, and ordinary/no-sensors graph evidence. The clean gate produced ordinary
  1,058,640 B, protected-storage 1,067,392 B, and no-sensors 985,968 B images.
- The completed slice adds 6,880 B to the clean ordinary image and 2,771 B to the reproducible Web bundle (47,461 B
  total); its mailbox is compile-time bounded to at most 128 B. The exact checked ordinary image is flashed.
- Target reject preserved a five-device authoritative generation after a four-device proposal. A later full rescan
  from a separately accepted four-device state exposed one replacement plus one additional device; acceptance
  advanced the generation and rebooted into five matches. The live station projection reports official `BME280`
  spelling and all five expected device families.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Remaining setting families/evaluator overrides require `Q-CFG-002`/`Q-CFG-005`; release HMAC provisioning
  requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Review the remaining phase 7 requirements and open questions with the owner, then create exactly one bounded active
task packet. Do not promote blocked `REQ-I2C-01`, locally confirmed factory reset without a local input, or unresolved
settings families merely to keep implementation moving.
