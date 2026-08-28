# WEB-WEATHER-DIAGNOSTICS-01

Archived 2026-08-28.

Requirements: PROD-013; WTHR-002 through WTHR-004; WTHR-008; WTHR-009; DIAG-003; NFR-015.

## Delivered outcome

- The bundled Diagnostics page has a dedicated Weather-provider card beside the other component-health cards.
- It displays service state, current/forecast freshness, last acquisition age, typed provider result and bounded
  detail, consecutive failures, provider retry hint when present, and the next monotonic action deadline.
- Explicit Diagnostics Refresh reads the existing `/api/weather` representation in the sequential diagnostics
  pass and includes failure in the existing bounded page error summary.
- The implementation reuses the one coherent Weather snapshot and complementary JSON contract. It adds no
  duplicate diagnostics endpoint, Forecast request, cache, state owner, task, allocation, or dependency.

## Validation

- `./tools/check-web-assets.sh` passed TypeScript and byte-identical double generation; the embedded bundle is
  53,624 B.
- `./tools/check.sh quick --metrics` passed all seven stages.
- The ordinary target image built at 1,309,232 B, 432 B above the preceding MQTT image, and flashed successfully.
- Browser inspection of the live target confirmed the card's grid placement, disabled-state semantics, and
  explicit Refresh behavior. Device configuration was not changed during verification.
