# Task `PHASE7-CLOSURE-AUDIT-01`: current-iteration closure map

Status: complete

Requirements: current-iteration UI, CFG, STORE, HIST, LIFE, REC, MAINT, NET, TIME, LOC, WEB, MQTT, WTHR, SEC, DIAG,
NFR, and TEST groups

Requires the completed phase-7 tasks.

Blocked by: none

## Audit result

| Area | Result | Evidence and remaining boundary |
|---|---|---|
| Local presentation | `partially implemented / blocked` | RGB and the temporary OLED are implemented and physically observed. Final main/detail/system screens, touch, navigation, brightness/night behavior, and local network recovery remain blocked by selected display/input hardware and `Q-UI-001`/`Q-UI-003`/`Q-UI-006`. |
| Configuration, storage, inventory, and history | `implemented` | The registry, atomic project-NVS configuration/inventory, factory reset, evaluator profile, volatile event/history rings, Web editor, and diagnostics are complete. `CFG-011` has no active consumer because every current setting is live; implementing a pending-generation path without a concrete restart-required setting would be speculative. |
| Lifecycle, recovery, and maintenance | `implemented / blocked` | Driver lifecycle, bounded recovery, inventory reconciliation, common maintenance routing, and SPS30 fan cleaning are implemented. Final common-I2C recovery and numeric watchdog/blocking limits remain under `Q-HW-005`/`Q-HW-008`/`Q-NFR-006`; other sensor maintenance commands remain under `Q-MAINT-001`. |
| Network, time, location, and Web | `implemented; target check ready` | Captive/LAN networking, transactions, diagnostics, SNTP, IANA zone, system location, Weather prerequisites, Web UI/API, and manual-time code/build/tests are complete. The new manual operation has not yet been flashed; RTC propagation remains blocked by physical `Q-HW-014`. |
| MQTT and Weather | `implemented` | Both mandatory compiled services retain their accepted runtime enable/disable settings and have host, target, and live integration evidence. They are not supported build variants. |
| Security and diagnostics | `implemented / release-blocked` | Owner authentication, secret-redacted API/diagnostics, bounded request handling, plaintext development storage, and protected-storage compilation are implemented. Maintained-release HMAC provisioning/evidence remains blocked by `Q-SEC-003`; final local diagnostics presentation remains display-blocked. |
| Non-functional and verification | `iteration gates pass / release evidence outstanding` | Current host, static, target-profile, Web reproducibility, image, and resource guards pass. Final-assembly hardware matrix, display/RTC acceptance, protected-release provisioning, 72-hour run, release traceability/waivers, dependency review, and owner sign-off are acceptance evidence, not missing runtime modules. |

## Corrected normative drift

SRS 0.93 now consistently applies accepted `DEC-130`: RGB, trend history, network, Web, diagnostics,
configuration, inventory, and other current product services are mandatory firmware composition. Only sensor-driver
families and the temporary OLED retain functional build selectors; MQTT and Weather remain runtime-optional settings,
not build variants. Corrected active requirements are `PROD-013`, `ARCH-021`, `ARCH-027`, `HW-017`, `HW-025`,
`UI-020`, `UI-037`, `HIST-001`, `NET-001`, `WEB-001`, and `TEST-028`.

This was a documentation consistency defect, not a code gap. Leaving the higher-authority SRS stale could have caused
a future implementation to restore unsupported module switches despite the already accepted decision and maintained
source graph.

## First ready next slice

`MANUAL-TIME-TARGET-VERIFY-01` is the first coherent unblocked task. It requires explicit owner authorization to
flash the already built ordinary image, then verifies Settings/API operation feedback, manual source persistence
against unchanged SNTP snapshots, later genuinely new SNTP supersession when observed, and absence of persistence or
unrelated acquisition regression. It does not require an RTC or project-data erase.

## Validation

- Active requirements and known deferred boundaries were compared with active architecture, implementation/tests,
  the compact completed-task index, and open questions.
- Historical archives were used only as evidence; no archive text was promoted as authority.
- Repository context and quick gates are recorded in `STATUS.md` after the final documentation update.
