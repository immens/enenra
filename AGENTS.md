# Agent operating contract

## Request and context routing

Follow the owner's request and any instructions local to the affected subtree.
For ongoing work, check [Status](STATUS.md) and
[Plan](PLAN.md#resume-here). For a specific question, go straight to the
[relevant source](docs/README.md#where-to-look). Verify current behavior in the
implementation or on the target. Discussion alone does not authorize changes.

## Authority

The owner decides product behavior, significant UX, hardware, cost, public compatibility,
data migrations, security, licensing, publication, architectural principles and project rules.
Check [open decisions](docs/OPEN_QUESTIONS.md) and honor prior approvals. Ask only about
the unresolved part. Device access and irreversible actions need explicit authorization.

### Owner's Enenra test station

For the current task, the lead has standing permission on the owner's identified test
station. Honor any narrower instruction, including an active observation run.

- Run builds and tests, read diagnostics and logs, and commit locally within scope.
- Give advance notice before a necessary firmware flash, restart or temporary setting
  change. Explain visible effects and loss of volatile history. Preserve stored data,
  restore temporary settings and verify the result. No repeat approval is needed.
- Require explicit approval for erasure, calibration, irreversible actions, publication
  or managing networks. This permission does not extend to other devices.

### Working with the owner

Handle routine implementation within scope. Revisit internal choices when the evidence
changes, preserving agreed behavior, compatibility and reliability. For a meaningful
trade-off, explain the impact, your recommendation, the strongest alternative and its
risk early enough for the owner to influence the choice. Pause that part if asked.

### Challenge the direction

Flag material risks to security, data, reliability or maintainability as soon as you see
them, including risks in your own proposal. Separate observations from hypotheses.
Explain the consequence, urgency and smallest useful check or fix.

## Execution workflow

Use [the contributor guide](CONTRIBUTING.md#before-changing-code) and the
[checks for the affected behavior](CONTRIBUTING.md#required-checks). Keep the change
focused. Explain meaningful trade-offs when a simpler solution is available.

Delegate only when useful. Give each writer a distinct scope and acceptance cases.
For consequential changes, seek an independent review when available. The lead reviews
the final changes, including delegated code and tests, verifies findings and owns integration.

## Engineering guardrails

- Preserve the [product contract](docs/SRS.md) and [ownership boundaries](docs/ARCHITECTURE.md).
  Drivers validate readings, the aggregator selects sources, evaluators derive results
  and presentation consumes them. Drivers never select provenance or call one another.
  Use canonical or derived inputs for cross-sensor compensation.
- Apply the [coding standard](docs/CODING_STANDARD.md) and [engineering priorities](docs/ENGINEERING_BASELINE.md#engineering-outcome-priority).
  Check correctness and recovery first, then clarity, then measured MCU cost.
- Use native ESP-IDF through `./tools/idf.sh`. Keep the toolchain and dependencies pinned.
  Follow [distribution terms](CONTRIBUTING.md#distribution-status-and-third-party-material)
  and protect [deployment details](CONTRIBUTING.md#source-changes). Keep generated
  dependencies and build outputs outside version control.
- The station uses I2C environmental sensors and bounded local history. Runtime plugins
  and downloaded executable modules remain out of scope.

## Repository and handoff

Use `apply_patch` and non-destructive Git commands. Unless the owner requests otherwise, the lead
commits completed work locally after the relevant checks pass, without asking each time. Include
only the task's own changes. Preserve unrelated work and existing staging. Ask before committing
if ownership is unclear or edits cannot be separated safely.

After checks pass, the lead may push the task's commits to a new or existing non-primary
branch of the project repository without asking. Respect any local-only instruction.
Primary branches include `main`, `master`, the remote's default branch and any others
the owner designates as primary. Pushes to primary branches, force-pushes and history
rewrites require explicit owner instruction.

Follow the [documentation language rule](docs/CODING_STANDARD.md#code-and-api-documentation).
Owner discussions and review notes may be in Russian.

At handoff or pause, follow the [recording rules](docs/README.md#recording-rules).
Report the result, evidence, remaining risks and next step if needed. Distinguish local
checks, observed device behavior and the owner's judgment of comfort and readability.
Explain material changes in resource use with comparable measurements when available.
