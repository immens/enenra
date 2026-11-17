# Shared metric presentation catalogue

Task: `METRIC-PRESENTATION-CATALOG-01` — `UI-040`, `UI-038`, `WEB-012`, `DEC-198`.

## Scope and component assessment

Reuse the existing `environment_summary` component and allocation-free summary selector. A static
classification of Enenra capability IDs is project-only metadata; no SDK/registry component or generic
runtime registry is appropriate. No new library, source priority, widget framework, user setting or
persistent schema is introduced. The dependency checkpoint remains current until 2026-12-10.

Broad groups classify metrics without changing the existing CO2, particles, gases and comfort cards.
`show_in_summary` grants eligibility in the existing shared selector, before equivalent-metric fallback
and observed/expected-state selection. It does not create a reading, new summary slot or layout. A future
new primary metric still requires explicit slot/layout integration under the driver-integration guide.

## Implementation

- [Catalogue](../../firmware/presentation/environment_summary/environment_summary/metric_presentation.cpp)
  owns one immutable descriptor for every `CapabilityId`, with compile-time completeness/order checks.
  An unknown ID returns an ineligible auxiliary descriptor.
- [Public contract](../../firmware/presentation/environment_summary/include/enenra/presentation/metric_presentation.h)
  exposes classification and eligibility without changing core measurement/history types.
- [Selector](../../firmware/presentation/environment_summary/environment_summary/environment_summary.cpp)
  applies eligibility for both the display projector and the Web station-summary projection.
- The station API serializes `group` and `show_in_summary` beside each canonical reading, including
  hidden readings; the bundled TypeScript contract describes both fields. History, diagnostics,
  assessment, acquisition and MQTT remain independent.

Initial metadata preserves current summary eligibility:

| Group | Eligible | Other readings retained outside the primary summaries |
|---|---|---|
| `gases` | CO2/eCO2, VOC Index/tVOC, NOx Index, formaldehyde | None in the current capability catalogue |
| `particles` | PM2.5 and PM10 mass concentration | PM1.0/PM4.0 mass, all number concentrations, typical particle size |
| `microclimate` | Temperature and relative humidity | Atmospheric pressure and absolute humidity |
| `auxiliary` | None | Condition results, overall attention, dominant factor and primary action |

Existing fallback labels, expected-but-unavailable handling and hardware-fault reporting remain intact.
Diagnostic/assessment outputs may still be displayed through their existing dedicated contracts even
though their capability descriptors are ineligible as numeric summary readings.

## MCU estimate and validation

The catalogue is approximately 0.1 KiB of const data plus small lookup/serialization code. Lookup is
constant-time; selection remains bounded by the existing slots and short alternative chains. There is
no project-owned allocation, recurring task, per-measurement/history metadata copy or NVS write. Web
streams the two additional fields using its existing fixed work buffer.

Existing host suites cover catalogue/unknown-ID behavior, hidden auxiliary readings remaining in the
model and station API, shared fallback/independent-reading behavior, display projection and streamed
Web metadata. Compile-time checks enforce catalogue completeness/order without duplicating them in
runtime tests.

A separate temporary host control compiled a copy of the catalogue with CO2, VOC Index and PM10
eligibility disabled, linked to the actual shared selector/core libraries. Current, stale observed and
expected-only states all respected the disabled flags; current alternatives remained honestly labelled
eCO2/tVOC, and the complete model retained the hidden values. Production metadata was never changed
for this control and no experimental build was flashed.

`./tools/check.sh full --metrics` passed all 14 stages, including 38 normal/sanitized host suites,
Clang-Tidy, reproducible Web assets and ordinary/protected/profile target gates. The ordinary image is
1,857,344 bytes, 448 bytes above the preceding verified ordinary image. Compressed Web assets remain
92,505 bytes. Gate elapsed: 103.8 seconds; captured output: 1,983 bytes. Context audit and patch-whitespace
checks passed. No new visual layout or target-runtime acceptance is claimed by these checks.

Physical layout was not tested. No flash was authorized.
