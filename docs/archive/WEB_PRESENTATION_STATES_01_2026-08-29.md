# Task `WEB-PRESENTATION-STATES-01`: consistent Web diagnostic states

Status: complete

Requirements: UI-004; UI-014; UI-026; UI-033; WEB-004

Depends on: `WEB-PRESENTATION-LABELS-01`; implemented MQTT, Weather, Network, and System diagnostics

Blocked by: none

## Objective

Render equivalent diagnostic service states with one human-facing semantic tone vocabulary so disabled MQTT and
Weather, and future equivalent states, cannot drift into contradictory colors or urgency.

## Delivered outcome

- Added one exhaustive TypeScript map from every current System, Network, MQTT, and Weather diagnostic state to the
  semantic tones `neutral`, `healthy`, `progress`, `warning`, and `failure`.
- Reused that map for all four diagnostic cards while retaining the Network captive-mode override as progress.
- Made disabled services explicitly neutral in shared CSS. Visible state text remains mandatory, so color is not the
  sole encoding.
- Left API vocabulary, inventory authority, expected-capability layout, metrics, evaluators, and firmware services
  unchanged. An accepted unavailable SPS30 therefore correctly retains unavailable PM cards rather than disappearing.

## Existing-component assessment

Exempt from external-component search: this is a tiny project-specific compile-time mapping over the existing API
state vocabulary and CSS tokens, with no plausible Espressif or reusable runtime facility.

## Validation

- `./tools/check-web-assets.sh` passed TypeScript checking and a byte-identical double build; embedded assets are
  56,113 B compressed.
- `./tools/check.sh quick` passed all maintained quick stages.
- `./tools/check.sh full` passed all maintained stages. Images: ordinary 1,324,624 B; protected-storage 1,333,520 B;
  no-sensors 1,249,008 B.
- A target image flashed successfully and verified every written block by hash.
- Live browser inspection returned `diagnostic-state neutral` and computed `rgb(131, 161, 167)` for both disabled
  MQTT and disabled Weather cards. Inventory remained 4 matched, 1 missing, 0 replaced, and 0 additional.

## Remaining limits

- Exact final-display artwork remains separate. This task standardizes Web diagnostic state urgency only.
- Expected unavailable capabilities remain visible by design under `UI-017`/`UI-022`; this is not a claim that a
  current source exists.
