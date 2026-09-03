# Delivery plan

Last updated: 2026-09-03

Plan status: `WEB-STATUS-NOISE-01` complete; deploy with the next owner-authorized batch.

See `docs/SRS.md` for requirements and `docs/archive/` for completed work.

## Phase plan

| Phase | Status | Outcome or gate |
|---|---|---|
| 0. Requirements baseline | `complete` | Foundational scope, controller, implementation policy, and initial decisions recorded |
| 1. Repository/toolchain | `complete` | Pinned ESP-IDF scaffold and reproducible build/test workflow |
| 2. Sensor confidence | `complete` | SCD41 identity and CRC-checked hardware path |
| 3. Walking skeleton | `complete` | Sensor-to-canonical-to-evaluator vertical slice |
| 4. Core contracts | `complete` | Fixed-capacity driver, data, aggregation, evaluation, and input seams |
| 5. Final common I2C contract | `blocked` | Requires accepted `Q-HW-005`/`Q-HW-008` electrical, timing, and recovery package |
| 6. Maintained sensors | `complete` | SCD41, SCD30, SHT4x, BME280, SGP30, SGP41, and SPS30 integrated and observed |
| 7. Settings/presentation/connected foundation | `in_progress` | Inventory foundation complete; configuration, diagnostics, network, Web, and final local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Status | Outcome |
|---|---|---|
| CO2-ASC-POLICY-01 | `pending` | Define one fixed per-family ASC policy for SCD30 and SCD4x, retain readable ASC state in diagnostics, and verify initialization/restart behavior without adding FRC, a field-calibration wizard, owner calibration controls, or a metrological accuracy claim |
| FINAL-UI-DESIGN-TOKENS-01 | `pending` | Create the shared project-owned tokens and generated Web/Daisy/display outputs required by `DEC-164` |
| WEB-UI-TAILWIND-DAISY-01 | `pending` | After tokens, migrate Preact styling within `DEC-164`; use the repository Web UI/QA skills |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

## Current task transition

### WEB-STATUS-NOISE-01 — complete, not flashed

- Requirements: `AQI-019`, `WEB-001`, `WEB-004`; the owner's accepted follow-up supersedes
  `DEC-176`'s Status-page disclosure placement, not factor-participation behavior. No blocking question.
- Scope: remove the custom-profile notice and its unused CSS; hide the recommendation panel for an
  available assessment with action `none`. Retain loading/unavailable messaging, actual advice,
  system-health warnings, metrics, and diagnostic/configuration profile metadata.
- Existing components: use the checked-in Preact conditional-rendering boundary. This is a small
  project-specific visibility change, not reusable infrastructure; no registry facility or dependency
  change is needed. Tailwind/daisyUI migration remains deferred under `DEC-164`.
- Cost: no new MCU state, requests, or recurring work; generated Web assets shrank by 94 bytes.
- Acceptance: deterministic Web checks and the full gate; desktop/narrow browser coverage of
  no-action/custom, actual-action, starting, and unavailable states. Profile metadata stays in the API.
- Delivery: update the stale SRS/architecture wording and report compressed size. Do not flash; the
  owner wants to deploy this with the next batch of changes.
- Result: SRS 0.105 / `DEC-177`; deterministic Web and complete clean `full` gate passed. Synthetic
  browser fixtures covered default/custom no-action, actual advice, starting/unavailable assessment,
  and independent hardware warnings at desktop/narrow widths. See `STATUS.md` for sizes and limits.

`UI-ASSESSMENT-CONSISTENCY-01` is complete. Its
[delivery packet](docs/archive/UI_ASSESSMENT_CONSISTENCY_01_2026-09-03.md) records the input grouping,
next-hour weather range, accepted factor participation, full gate stages, app-only flash proof, and
authorized Web toggle/restore check. NVS was not erased and the original profile was restored exactly.
The preceding [affinity packet](docs/archive/CORE_AFFINITY_01_2026-09-03.md) retains CPU/load evidence.

Next: discuss `CO2-ASC-POLICY-01`, then create its bounded implementation packet after the per-family
policy is accepted. Do not add FRC or a field-calibration wizard. Before final GUI acceptance, separately
characterize the startup weather/DNS/TLS latency and settle `Q-NFR-006`; no worker is implied by the
affinity change. The actual display task and its memory/transport budget remain unimplemented.

The completed [VEML7700 packet](docs/archive/VEML7700_LIGHT_01_2026-09-03.md) and
[SGP41 packet](docs/archive/SGP41_DRIVER_01_2026-09-03.md) retain dependency decisions and acceptance evidence.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
