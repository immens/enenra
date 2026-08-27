# Project status

Last updated: 2026-08-27

Stage: phase 7 implementation

Active item: none; `WEATHER-OPEN-METEO-01` is the next ready task.

## Current outcome

- The fixed-capacity product graph composes five maintained sensor families, canonical aggregation/evaluation,
  transactional configuration and inventory, volatile trends, network/captive Web, RGB, and optional SSD1306.
- Shared captive/LAN Settings separates credentials, IP/time, and descriptor-driven settings. Bounded station-owned
  transactions provide trial, commit, rollback, correlation, and secret-free observation; owner authorization never
  returns stored credentials.
- Ordinary firmware compiles WARN/ERROR only. Build-selected project tags provide isolated INFO/DEBUG; periodic
  successful pipeline records remain DEBUG.
- Read-only diagnostics expose an internal-RAM 32-record significant-event ring and profile-sized driver-input snapshot without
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
- System wall time now has one fixed-capacity UTC/service/time-zone contract. A pinned generated IANA 2026c
  catalogue validates the live `system.time_zone` setting; SNTP feeds one shared diagnostic snapshot and volatile
  history receives the same optional trusted UTC anchor. Weather and RTC remain separate consumers/producers.
- Settings now loads that same catalogue on demand through one streamed read route and renders the time zone as
  an exact native selector. The 597 names are not duplicated in Web assets or buffered as one MCU response.
- The accepted memory-placement policy keeps correctness-critical current/control state in internal RAM,
  immutable generated resources in flash, persistent state in its owned NVS domain, and bounded bulk volatile
  history/weather/presentation storage in profile-declared PSRAM. This does not make N16R8 a minimum product
  configuration; the minimum flash/PSRAM profile remains a later complete-feature measurement.
- Trend history now separates its exact 32,256-byte bucket store from sub-1-KiB hot service state. The maintained
  target places the store in external BSS and accepts another 14,228 bytes that pinned ESP-IDF owners annotate as
  external-safe; host tests retain the same ESP-IDF-free contract with ordinary fixed storage.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA app slots,
  separate system/project NVS, OTA metadata, and coredump reserve.
- `./tools/check.sh full` passes all 24 normal/sanitized host executables, policy gates, parallel Clang-Tidy over
  73 production files, protected target, reproducible Web, and driver/OLED graph evidence. Images are ordinary
  1,086,448 B, protected-storage 1,095,152 B, and no-sensors 1,013,552 B.
- Target map evidence places history at external `0x3c100000` for 32,256 bytes. Total external BSS is 46,484 bytes;
  the 80 MHz profile uses 174,028 bytes DIRAM versus 171,664 bytes at 40 MHz, and `StationRuntime` remains 47,664
  bytes versus 79,912 bytes before history relocation.
- The maintained N16R8 profile now explicitly selects stable 80 MHz Octal PSRAM, and the checked ordinary image is
  flashed. Like-for-like steady-state windows, not the first post-start maximum, own later latency comparison.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization and the remaining setting families/evaluator overrides require
  `Q-CFG-002`/`Q-CFG-005`; release HMAC provisioning
  requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Admit `WEATHER-OPEN-METEO-01`: define its bounded packet, complete the pinned ESP-IDF/official-Registry provider and
JSON/HTTP assessment, then implement the smallest default-disabled weather vertical slice.
