# Project status

Last updated: 2026-08-27

Stage: phase 7 implementation

Active item: none.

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
- System wall time now has one fixed-capacity UTC/service/time-zone contract. A pinned generated IANA 2026c
  catalogue validates the live `system.time_zone` setting; SNTP feeds one shared diagnostic snapshot and volatile
  history receives the same optional trusted UTC anchor. Weather and RTC remain separate consumers/producers.
- Settings now loads that same catalogue on demand through one streamed read route and renders the time zone as
  an exact native selector. The 597 names are not duplicated in Web assets or buffered as one MCU response.

## Current verified baseline

- Toolchain: native ESP-IDF v6.0.2, ESP32-S3, C++20 without exceptions/RTTI; two 4 MiB OTA app slots,
  separate system/project NVS, OTA metadata, and coredump reserve.
- `./tools/check.sh full` passes all 24 normal/sanitized host executables, policy gates, parallel Clang-Tidy over
  73 production files, protected target, reproducible Web, and driver/OLED graph evidence. Images are ordinary
  1,083,632 B, protected-storage 1,092,368 B, and no-sensors 1,010,976 B.
- `WEB-TIME-ZONE-SELECTOR-01` adds 656 B to the preceding ordinary image. The exact image is flashed; live
  secret-free reads confirm catalogue `2026c`, all 597 ordered names, and the new route in the served Web bundle.
- Target reject preserved a five-device authoritative generation after a four-device proposal. A later full rescan
  from a separately accepted four-device state exposed one replacement plus one additional device; acceptance
  advanced the generation and rebooted into five matches. The live station projection reports official `BME280`
  spelling and all five expected device families.

## Blockers and limits

- `REQ-I2C-01` remains blocked by `Q-HW-005`/`Q-HW-008`; RTC awaits physical `Q-HW-014` acceptance; final
  display/input remains unselected.
- Manual wall-clock synchronization, weather display-label bound, and the remaining setting families/evaluator
  overrides require `Q-CFG-002`/`Q-CFG-005`; release HMAC provisioning
  requires `Q-SEC-003`.
- Release acceptance still needs final-assembly resource/concurrency evidence and a 72-hour run.

## Exact next action

Resolve the exact `weather.location_label` UTF-8 byte bound under `Q-CFG-002`, then admit the bounded
`WEATHER-OPEN-METEO-01` vertical slice or select another unblocked phase-7 task.
