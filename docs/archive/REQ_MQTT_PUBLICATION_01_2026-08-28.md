# REQ-MQTT-PUBLICATION-01

Archived 2026-08-28.

Requirements: PROD-013; ARCH-021; MQTT-001 through MQTT-008; SEC-002; DIAG-003; TEST-007.

## Accepted outcome

- Enenra is one always-powered MQTT endpoint, not a sleeping mesh device or independently timed metric set.
- `enenra/<device-id>/state` carries one bounded versioned complete `StationModel` projection at QoS 0 retained.
- `enenra/<device-id>/availability` carries exact retained `online`/`offline` values at QoS 1; retained `offline`
  is registered as Last Will before connection and retained `online` follows a usable session.
- State publishes immediately after connection and at a later accepted bounded cadence. Superseded generations
  coalesce; no pending/offline history is replayed after reconnect.
- Retained state is latest context rather than liveness or history. Consumers combine availability with payload
  generation/time/freshness semantics.
- Per-metric topics, commands, request/response, maintenance/configuration subscriptions, and Home Assistant
  Discovery are absent from the current profile.

## Comparative evidence

- Current [Tasmota MQTT documentation](https://tasmota.github.io/docs/MQTT/) uses periodic aggregate sensor JSON,
  a retained LWT, a configurable 300-second-default `TelePeriod`, and disabled sensor/state retain by default.
- Current [ESPHome MQTT documentation](https://esphome.io/components/mqtt/) defaults component state to QoS 0
  retained and uses separate birth/Will configuration with per-entity topics.
- Current [Home Assistant MQTT documentation](https://www.home-assistant.io/integrations/mqtt/) recommends
  availability, supports retained state restoration, and warns that retained messages may outlive a failed device.

These projects provide comparison, not product authority. Enenra deliberately combines a Tasmota-like aggregate
snapshot with ESPHome-like retained QoS-0 state and a stronger low-frequency QoS-1 availability boundary because
that best preserves one atomic `StationModel` generation.

## Remaining prerequisite

`Q-MQTT-001` still needs decisions on stable device-ID
derivation, complete versioned JSON schema, cadence/material-transition triggers, bounded broker/client/session
settings, plaintext/TLS modes and trust source, and username/write-only-password behavior.

## Validation

`./tools/check.sh quick` passed host tests, formatting, embedded/context policy, tool portability, shell syntax,
and patch-whitespace checks.
