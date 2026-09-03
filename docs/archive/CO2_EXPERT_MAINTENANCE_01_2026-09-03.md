# Expert CO2 maintenance delivery

Completed: 2026-09-03. Task: `CO2-EXPERT-MAINTENANCE-01`. Not flashed.
Authority: SRS 0.106 / `DEC-178`; requirements `MAINT-001` through `MAINT-012`, `DIAG-017`,
`WEB-002`, `WEB-004`, and `SEC-006`.

## Scope and component assessment

Reuse the pinned ESP-IDF v6.0.2 I2C adapter, strict JSON codec, existing maintenance mailbox,
station-task routing and driver interface. Espressif `sensor_hub` 0.1.5 supplies registration rather
than the missing manufacturer operations and would duplicate the accepted driver/lifecycle seam.
Adapt protocol facts from the pinned official Sensirion SCD30/SCD4x references already listed in the
driver READMEs; do not adopt their blocking/global HAL. No new dependency, task or UI framework.

The fixed driver-owned shared sequencer is bounded to 160 bytes by a compile-time assertion. It owns
command preparation, deadlines, result verification and reacquisition, not calibration curves or a
project persistence layer. Mutating commands are explicit, not recurring work. Waits account for the
accepted endpoint transaction-time budget as well as the manufacturer's post-command interval.

- ASC diagnostics distinguish unsupported, unknown, enabled and disabled. Startup/recovery preserves
  the existing sensor-owned setting and reads it only where the command is legal.
- Expert ASC changes require an explicit selection, confirmation and ordinary per-transaction
  authorization. Read-before-write avoids unnecessary NVM writes; SCD4x persists a changed setting once.
- FRC requires an explicit reference with no default. SCD30 preparation is 120 seconds; SCD4x is
  180 seconds. Ordinary acquisition continues during preparation while compensation changes are held.
  Failures abort preparation. Command execution excludes acquisition and success requires a new sample.
- SCD30 has no documented factory-calibration rollback. Its persistent correction is distinct from its
  volatile last-reference getter. SCD4x-only full reset clears settings and all ASC/FRC history, not just
  the last change. ASC off does not undo prior corrections.
- Lost acknowledgements/readback retain explicit uncertainty; no changing command is blindly replayed.
  Reference accuracy remains an operator prerequisite, not something software completion can certify.

## Validation

`./tools/check.sh full` began with generated-output cleanup, passed normal/sanitized host tests and
stopped at Clang-Tidy findings. Declaration qualifiers/names and braces were corrected, and structural
JSON parsing was separated from operation-field validation. The interrupted gate was completed through
its documented individual stages rather than repeating unrelated clean work:

- `./tools/check.sh quick`: passed on final code, including all 33 host executables and repository policy.
- `./tools/check-host.sh sanitized`: passed again on final code, all 33 executables.
- `./tools/check-static.sh`: passed, 98 translation units with native automatic parallelism.
- `./tools/check-protected-target.sh`: passed.
- `./tools/check-web-assets.sh`: byte-identical double build, 64,918 embedded bytes.
- `./tools/check-build-profiles.sh`: fresh default/no-sensors graphs, exclusion and integration passed.
- Final context audit and patch whitespace checks passed. No new duplicate prose or broken active links.

New protocol cases are included in the existing Sensirion helper test executable; lifecycle and API cases
extend the existing SCD30, SCD4x and Web suites. Coverage includes timing, CRC/native I/O errors,
read-only failures, implicit/explicit persistence, unchanged settings, uncertain commands, no replay,
missing confirmation, numeric/schema bounds, interruption and fresh-sample completion.

Synthetic browser QA at 1280 and 390 pixels covered hidden expert controls, ASC unknown/known states,
empty and out-of-range references, cancellation, preparation, repeated-action blocking, success,
uncertain failure, incorrect authorization, password-draft clearing, ASC changes and SCD4x-only reset.
Feedback was moved beside its action and the stretched expert checkbox was corrected. Narrow content
and viewport widths both measured 390 pixels; long warnings and controls remained readable.

The native confirmation appeared with the expected warning, but browser automation intermittently
stalled while handling it. Deterministic acceptance/cancellation and remaining outcomes used a
confirmation-return stub only in the temporary synthetic harness, never production code. This is not
native-dialog automation coverage across browsers or a real captive-browser acceptance test.

## Resource comparison

Compared with the preceding unflashed `WEB-STATUS-NOISE-01` baseline:

| Artifact | Bytes | Change |
|---|---:|---:|
| Ordinary image | 1,386,080 | +6,432 |
| Protected-storage image | 1,394,784 | +6,448 |
| No-sensors image | 1,284,848 | +2,896 |
| Embedded Web assets | 64,918 | +1,697 |

The 101,232-byte ordinary/no-sensors difference is the complete driver/OLED dependency closure, not the
cost of this feature or one driver. No new recurring allocation or project-NVS stream was introduced.

## Bundled previous Web change and safety

`WEB-STATUS-NOISE-01` / `DEC-177` remains included: Status hides custom-profile disclosure and the
available/no-action recommendation panel while retaining readings, real advice and hardware health.
Its prior deterministic/full-gate and synthetic desktop/narrow checks are the comparison baseline above.
Neither change has been flashed.

Protocol tests used fakes. No hardware, calibration, NVS or network changes were made.
Calibration accuracy and hardware endurance remain untested. Flashing and physical calibration
require separate authorization.
