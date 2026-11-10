# Formaldehyde Room-condition assessment

Completed: 2026-09-25

Requirements: `SFA4X-005`, `EVAL-014`, `AQI-001` through `AQI-021`, `TEST-002`, `TEST-010`,
`TEST-016`.

## Result

SFA40 formaldehyde is now one independent Room-condition domain rather than an observation-only
exception or a generic VOC substitute. Factory profile generation 3 uses 40/80/100 ppb bands over a
fixed trailing 30-minute arithmetic mean of exactly 30 one-minute monotonic buckets. It reports a
provisional `degraded/warming_window` condition immediately, becomes window-ready after 30 minutes of
continuous coverage, tolerates one missed one-second acquisition, and resets after a source gap longer
than four seconds. Missing input is never inserted as zero.

The domain preserves producer quality, including SFA40 startup/within-specification caveats and the
`accuracy_not_guaranteed` state above 200 ppb. It uses the common 30/120-second worsening/recovery dwell,
a 10 ppb recovery margin, factor `formaldehyde`, and the typed source-reduction/conditional-ventilation
action. Equal-level priority places it after PM10 and before measured carbon dioxide. Accepted topology
without HCHO omits the domain rather than fabricating missing coverage.

Expert configuration exposes finite ordered HCHO thresholds within 0–2000 ppb, its recovery margin,
participation, and complete factor order. The 30-minute window is fixed product semantics. The complete
profile remains one transactional setting; its codec grows from 179 to 197 bytes. Configuration schema 9
deliberately rejects the incompatible development-era generation rather than migrating it, so the first
target flash requires clean project configuration and network setup.

Health Canada, WHO, and German UBA material are evidence anchors only. The resulting bands and time basis
remain Enenra product semantics, not a guideline-compliance, exposure-limit, medical, or safety result.

## Implementation and cost

The existing allocation-free evaluator/profile/JSON/presentation boundaries were extended; no component,
task, recurring RTOS object, owning dynamic storage, or new dependency was added. Runtime work is one
constant-time update per accepted HCHO observation plus a bounded 30-bucket reset/rollover. Persistent
configuration grows by 18 bytes. The evaluator adds 30 fixed `{sum,count}` buckets plus one condition/output
slot and bounded bookkeeping; no environmental history is written to flash.

The ordinary target image is 1,819,232 bytes, 2,208 bytes above the immediately preceding 1,817,024-byte
baseline. Protected-storage and no-sensors images are 1,828,176 and 1,744,560 bytes. Generated Web assets
are deterministic at 74,158 bytes. No target flash or runtime claim belongs to this task.

## Validation

- Boundary tests cover 0, 40, 80, 100, and 2000 ppb plus values immediately above each product band.
- Window tests cover exact 30-minute readiness, duplicate observations, tolerated cadence, and reset after
  a greater-than-four-second discontinuity without inserted zeros.
- Evaluator tests cover source-quality propagation, recovery margin, tie order, factor/action output,
  participation, output capacity, and state reset.
- Configuration tests cover the 197-byte exact round trip, HCHO threshold/margin overrides, 0–2000 ppb
  validation, complete factor permutation/action allowlist, and complementary streamed JSON parsing.
- `./tools/check.sh full` passed all 38 normal and sanitized host tests, formatting, embedded/context/tool
  policy, Python and shell checks, Clang-Tidy, deterministic Web assets, and ordinary/protected-storage/
  driver-OLED ESP-IDF target profiles.
- `./tools/check-context.sh audit` and `git diff --check` passed.
