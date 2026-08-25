# Delivery plan

Last updated: 2026-08-25

Plan status: `WEB-CONFIG-WRITE-01` is ready.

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
| 6. Maintained sensors | `complete` | SCD41, SCD30, BME280, SGP30, and SPS30 integrated and observed |
| 7. Settings/presentation/connected foundation | `in_progress` | Inventory foundation complete; configuration, diagnostics, network, Web, and final local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Status | Outcome |
|---|---|---|
| WEB-CONFIG-WRITE-01 | `ready` | Atomic authorized Web transaction for the currently enabled configuration registry |
| REQ-I2C-01 | `blocked` | Final populated-bus electrical/timing/recovery contract |

Do not select a new implementation task merely because this queue is short. Check the relevant SRS IDs
and open `Q-*` items first. Historical task IDs, scopes, and completion evidence remain searchable in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

## Next task packet

### `WEB-CONFIG-WRITE-01`: current-registry Web transaction

Status: ready

Requirements: `CFG-002`, `CFG-004`, `CFG-009`, `CFG-010`, `CFG-012`, `CFG-013`, `WEB-002`,
`WEB-003`, `WEB-007`, `WEB-008`, `WEB-009`, `SEC-001`, `SEC-002`, `SEC-006`, `SEC-008`, `TEST-006`

Depends on: `CFG-REGISTRY-01`, `WEB-CONFIG-READ-01`, `SEC-OWNER-CREDENTIAL-01`,
`WEB-OWNER-PASSWORD-01`

Blocked by: none for mutation of descriptors already present in the enabled registry. `Q-CFG-002` and
`Q-CFG-005` still block adding unresolved settings or expert evaluator overrides; `Q-SEC-003` still blocks
maintained-release secret-protection acceptance.

#### Objective

Expose one bounded, stale-revision-safe Web transaction over the currently enabled configuration registry.
One request carries the complete coherent dirty set and, when configured, one owner-password confirmation;
the shared configuration service remains the sole validator/applier/persistence owner.

#### In scope

- Mandatory official-component assessment before implementation.
- Fixed-capacity `PATCH /api/config` parser for expected revision and a coherent list of dirty registered
  setting replacements; unknown, duplicate, malformed, oversized, or unresolved settings fail closed.
- Existing common anti-forgery and owner-authorization path, exact transaction/status mapping, and serialized
  handoff to `ConfigurationService` without target types entering the public contract.
- Browser-side draft/validation feedback and one submit action for current non-disruptive registry settings;
  password confirmation remains transaction-local and is discarded after submission.
- Host/Web/full-gate evidence for stale revision, all-or-none apply/persist/rollback behavior, authorization,
  secret redaction, and enabled-registry rendering.

#### Out of scope

- Network-profile mutation, owner-password routes, maintenance/destructive/local-confirmation actions, new
  setting descriptors, evaluator override policy, final-display work, release provisioning, or sessions.

#### Required context

- Listed SRS IDs and `Q-CFG-002`/`Q-CFG-005`; configuration/Web sections in `docs/ARCHITECTURE.md` and
  `docs/WEB_API.md`.
- `docs/CODING_STANDARD.md`, `CONTRIBUTING.md`, `ConfigurationService`, `owner_auth`, current Web seams, and
  Preact Settings.

#### Existing-component assessment

- Pending mandatory review at task start: pinned ESP-IDF facilities and official Espressif Component Registry
  candidates for bounded request parsing/patch application. Record exact `use`/`adapt`/`reject` evidence before
  implementation; reuse the accepted common HTTP guard and owner-auth service rather than reassessing them.

#### Acceptance checks

1. A valid expected-revision request updates every dirty current-registry setting atomically; an empty,
   malformed, unknown, duplicate, stale, invalid, apply-failed, or persistence-failed request changes none.
2. Configured authority performs exactly one bounded verification for the transaction; open authority remains
   intentionally unauthenticated but guarded; secrets enter no read response, log, URL, or retained UI state.
3. The UI keeps one coherent draft and displays server validation/outcome without duplicating registry rules;
   disruptive network and separately confirmed operations do not enter this route.
4. Host/Web/full gates pass. Flash only after explicit owner request.

#### Expected handoff

- Route/body/status contract, component assessment, transaction/rollback evidence, resource/check evidence,
  remaining settings blockers, release boundary, and whether hardware was flashed.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by owner acceptance of `Q-HW-005` and `Q-HW-008`. The eventual task must fix a common safe bus
timing/clock-stretch profile, 3.3 V pull-up responsibility, bounded ESP-IDF bus recovery, and proportionate
populated-bus evidence without treating one breadboard pull-up combination as a production constant.

## Local-model task packet template

Give a model exactly one packet at a time:

```markdown
# Task <stable ID>: <short outcome>

Status: ready
Requirements: <SRS IDs>
Depends on: <completed task IDs>
Blocked by: none

## Objective
<one observable outcome>

## In scope
- <bounded change>

## Out of scope
- <adjacent work that must not be added>

## Required context
- <specific files, sections, and requirement/question/decision IDs>

## Constraints
- <hardware, memory, interface, and compatibility constraints>

## Existing-component assessment
- Official Espressif check (mandatory for applicable ESP32 work): <Component Registry and pinned ESP-IDF
  candidates with exact reviewed sources/versions, or why no official facility applies>
- Other candidates: <manufacturer/upstream/third-party candidates when warranted>
- <use/adapt/reject result and material fitness reason>

## Acceptance checks
1. <observable or automated check>

## Expected handoff
- Changed files
- Commands/checks run and results
- Assumptions or unresolved questions
- Risks and exact recommended next task
```

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
