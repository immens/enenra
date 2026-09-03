# UI and assessment consistency

Completed: 2026-09-03. Task: `UI-ASSESSMENT-CONSISTENCY-01`.
Includes the preceding `WEB-DRIVER-INPUT-GROUPING-01` change and the owner's weather/profile additions.
Authority: SRS 0.104 / `DEC-176`; existing styling boundary `DEC-164` remains unchanged.

## Scope and existing-facility assessment

- `WEB-001`/`004`, `DIAG-012`: reuse Preact's existing target-device grouping and plain CSS. A common
  bordered card/header now contains every input for that device. No framework, API regrouping, driver
  change, or Tailwind/daisyUI migration was needed.
- `WTHR-007`: adapt the existing bounded Open-Meteo codec. The official
  [Forecast documentation](https://open-meteo.com/en/docs) defines `forecast_hours` relative to the
  inclusive current hour. Use `start_hour`/`end_hour` and the standard thread-safe UTC calendar conversion
  instead. Keep pinned HTTP/JSON facilities and the existing six-record cache; do not add a calendar parser,
  weather worker, display-side filtering, or a second cache.
- `AQI-005`/`006`/`016`/`017`/`019`: the owner accepted factor participation instead of advice-only
  muting. Reuse the validated fixed action table: `none` excludes the factor, otherwise the only permitted
  factory action accompanies assessment. No duplicate enablement table, storage revision, or migration.
  This is project evaluator policy, not reusable platform infrastructure needing a new component.

The pre-implementation estimate was bounded checks over ten factors, a small exclusion mask, two UTC
formatting calls per refresh, and a small Web delta. The final mask is recomputed only on evaluator reset,
not per observation. No recurring RTOS object, dynamic project allocation, history capacity, or persistent
layout was added. Canonical metrics, history, runtime compensation, and hardware health remain independent.

## Acceptance evidence

| Contract | Evidence |
|---|---|
| Target-device input grouping | Desktop and 390-pixel browser checks: four groups with 1/1/1/2 rows, SGP41 temperature and humidity share their target heading, no group/page horizontal overflow. Verified both local preview and flashed target. |
| Six future hours | Host cases cover half-hour, exact-hour, midnight, leap day, year rollover, invalid/overflow time, and response completion across an hour boundary. A synthetic-coordinate request to the official provider returned six requested points while current conditions retained a separate timestamp. Target forecast starts at the next hour and retains six hourly points. |
| Factor participation | Host tests cover four independent comfort sides, other dominant factors, missing-but-excluded inputs, PM sibling participation without false partial coverage, enabled tVOC fallback, index-only topology, all-excluded unavailable assessment, and exact factory restore. |
| Shared model and Web | Private station JSON emits typed `profile.excluded_factors`; the UI uses existing presentation mappings. With owner permission, Web temporarily excluded high humidity: `FAIR`/humidity advice became `GOOD`/no action, while the humidity reading remained and the custom-assessment disclosure identified the exclusion. |
| Restoration | The profile was re-enabled through the authorized Web transaction and every profile field compared equal to its pre-test value. `FAIR`/humidity advice returned, `modified=false`, and exclusions were empty. Configuration revision advanced from 5 to 7 for the two deliberate commits. No other setting was changed. |

## Validation and target identity

`./tools/check.sh full` began with generated-output cleanup. Its first static-analysis run stopped at
the cognitive-complexity guard. The exclusion metadata calculation was moved to evaluator reset; a
restore regression caught and verified its explicit mask clear. The interrupted gate was completed
using the documented individual stages, avoiding another unnecessary clean build:

- `./tools/check.sh quick`: passed on final source.
- `./tools/check-host.sh normal` and `sanitized`: passed, 33 executables each.
- `./tools/check-static.sh`: passed on final source, 97 translation units, native automatic parallelism.
- `./tools/check-protected-target.sh`: passed.
- `./tools/check-web-assets.sh`: byte-identical double build, 63,315 embedded bytes (+240).
- `./tools/check-build-profiles.sh`: fresh default/no-sensors graphs and driver integration passed.
- Context audit: no exact duplicate prose candidates or broken active-document links. Reviewed long
  requirement/decision rows remain authoritative; no unrelated documentation restructuring was done.

| Image | Bytes | Change from preceding affinity build |
|---|---:|---:|
| Ordinary | 1,379,744 | +6,144 |
| Protected storage | 1,388,432 | +6,128 |
| No sensors | 1,282,048 | +6,144 |

Owner-approved ordinary app-only flash completed without NVS erase or host-network changes. The running
device reported compiler build `Sep 3 2026 15:22:37` and the ELF digest, matching the local image at
12.6 seconds uptime. At the final profile check all seven environmental devices were operational with
zero acquisition errors this boot. This short check does not replace a sensor stability run.

The original profile was restored.
The current CSS stack and temporary OLED implementation are unchanged apart from consuming corrected
shared assessment output. No eFuse, license or dependency changed.
