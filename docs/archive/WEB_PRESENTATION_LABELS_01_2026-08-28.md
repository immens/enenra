# Task `WEB-PRESENTATION-LABELS-01`: human-facing Web labels

Status: complete

Requirements: UI-005; UI-010; UI-033; WEB-004; WEB-009

Depends on: completed bundled Web status/diagnostics/settings views

Blocked by: none

## Objective

Keep stable API identifiers machine-readable while ensuring every ordinary human-facing Web surface renders
intentional English labels and presentation units rather than raw underscore-delimited tokens.

## Delivered outcome

- Added one frontend-owned presentation catalogue for exhaustive weather state/freshness labels, canonical metric
  names and units, metric quality reasons, recognized acronyms/models, and a safe separator-aware fallback.
- Reused the catalogue across Status, Weather, Diagnostics, history axes, settings values, and mutation errors while
  retaining raw API values for CSS and behavior.
- Rendered a metric-specific caveat in preference to a generic quality label. In particular, an operational SPS30
  value outside its guaranteed accuracy interval remains `degraded/accuracy_not_guaranteed` on the wire and is shown
  as `Accuracy limited`, without implying a device fault or changing lifecycle/aggregation semantics.
- Recorded the frontend/API ownership boundary in architecture and API documentation.

## Existing-component assessment

Exempt from external-component search: this is a tiny project-specific compile-time mapping over existing API
vocabulary, with no plausible Espressif, protocol, storage, runtime, or reusable UI dependency.

## Validation

- `./tools/check-web-assets.sh` passed TypeScript checking and a byte-identical double build; embedded assets are
  54,909 B compressed.
- `./tools/check.sh quick --metrics` passed all seven stages.
- `./tools/check.sh full --metrics` passed all thirteen stages. Images: ordinary 1,313,024 B; protected-storage
  1,321,712 B; no-sensors 1,240,288 B.
- `./tools/idf.sh -p <serial-port> flash` passed for the attached target.
- Live browser inspection showed human-readable Weather `Ready`, `Fresh`, and `Success` labels, correct presentation
  units, and no underscore-delimited visible lines in Diagnostics. The observed PM2.5 sample was back inside its
  guaranteed interval and therefore correctly displayed `Valid`; the accuracy-limited branch is type-checked and
  embedded in the flashed asset.

## Remaining limits

- This is not localization infrastructure and does not change thresholds, conversions, wire schemas, lifecycle,
  aggregation, or evaluator behavior.
- Unknown extensible diagnostic identifiers receive a readable fallback; closed weather vocabularies remain
  exhaustive TypeScript maps.
