# MQTT-TELEMETRY-01

Archived 2026-08-28.

Requirements: PROD-013; ARCH-021; MQTT-001 through MQTT-008; SEC-002; DIAG-003; NFR-015; TEST-007.

## Delivered outcome

- Six bounded runtime settings include a write-only broker secret and keep MQTT disabled until configured.
- One full-MAC MQTT identity owns separate `state` and `availability` topics without exposing network or broker
  secrets through configuration reads, diagnostics, generated Web state, or logs.
- One exact schema-1 JSON document projects each complete `StationModel`; periodic and material publications
  coalesce to the newest pending generation, and disconnected history is never queued for replay.
- The target adapter uses pinned official `espressif/mqtt` 1.1.0 for MQTT 3.1.1, retained availability, QoS,
  Last Will, and reconnect behavior. Project-owned pacing, bounded projection, diagnostics, and configuration
  remain outside the component.
- The bundled Settings and Diagnostics views configure the runtime publisher and expose secret-free connection,
  publication, and failure state.

## Validation

- `./tools/check-host.sh normal` passed 27 host executables.
- `./tools/check.sh quick --metrics` passed all seven stages.
- `./tools/check.sh full --metrics` passed all 13 stages, including 27 normal/sanitized host executables,
  parallel Clang-Tidy over 84 files, protected-target and reproducible-Web checks, and driver/OLED exclusion
  evidence.
- Target images were 1,308,800 B ordinary, 1,317,424 B protected-storage, and 1,235,984 B no-sensors.
- The ordinary image built, flashed, and booted without panic or reset loop.

## Live broker evidence

- A temporary local broker received retained `online` availability and one retained complete schema-1 state.
- The next periodic state arrived non-retained approximately 60 seconds later.
- During a controlled target reset the broker emitted Last Will `offline`; the new session then emitted `online`
  and current post-boot state. No pre-reset snapshot backlog was replayed. Additional early post-boot state
  publications corresponded to material sensor warm-up transitions.
- Final diagnostics reported a connected usable session, no active error, and zero publication failures.

Environment addresses, credentials, hardware identifiers, and temporary broker configuration are intentionally
absent from repository artifacts.

## Remaining scope

TLS, subscriptions, commands, offline history, per-metric topics, Home Assistant Discovery, and public API
compatibility remain outside the accepted current MQTT profile.
