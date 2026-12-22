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
the unresolved part. The station permissions below cover routine device access.
Other device access and irreversible actions need explicit authorization.

### Owner's Enenra test station

For the current task, the lead has standing permission on the owner's identified test
station. Honor any narrower instruction, including an active observation run.

- Run builds and tests, read diagnostics and logs, and commit locally within scope.
- When the owner asks to rebuild the ordinary firmware for the connected test
  station, include an app-only flash and verify the running image and affected
  behavior. This includes bundled Web changes. Skip deployment for build-only
  requests, no-restart instructions or an active observation run.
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

Work solo by default. Only the lead delegates. Read the [delegation policy](.agents/policies/delegation.md)
before assigning work. Seek independent review for consequential changes, especially timing,
recovery, security, stored data and shared contracts. The lead owns integration and acceptance.

Use the [project skills](.agents/skills/) for regression investigation, resource analysis,
Web implementation and browser QA. Hosts without skill discovery can open the matching
`SKILL.md` directly. See [agent tool maintenance](CONTRIBUTING.md#agent-tools) for updates.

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
