# Agent operating contract

This file applies throughout the repository. A nested `AGENTS.md` governs only its subtree.

## Request and context routing

Start with [Status](STATUS.md) and [Plan](PLAN.md#resume-here). The [queue](PLAN.md#current-work-queue)
lists all known unfinished work in scope. Follow the owner's request or resume the indicated task.
Use its links and IDs to read the relevant requirements and decisions. For a cold start or prior decision, search [Memory](MEMORY.md)
by ID, component or symptom. Follow its source links and verify current claims in code or target evidence.

| Task | Read the matching sections |
|---|---|
| Product behavior | [SRS](docs/SRS.md), [open questions](docs/OPEN_QUESTIONS.md), [decisions](docs/DECISIONS.md) |
| Architecture or data contract | SRS IDs, [architecture](docs/ARCHITECTURE.md), implementation |
| Web or display design | [Product brief](PRODUCT.md), applicable UI requirements, agreed mockup when needed |
| Production code or build | [Coding standard](docs/CODING_STANDARD.md), [contributor workflow](CONTRIBUTING.md), affected sources |
| Sensor driver | Production route plus [driver integration](docs/DRIVER_INTEGRATION.md), driver requirements and applicable hardware profile |
| Web/API/network security | `WEB-*`/`NET-*`/`SEC-*`, [Web API](docs/WEB_API.md), matching architecture and baseline, [Network Runtime](docs/NETWORK_RUNTIME.md) for Wi-Fi/captive policy |
| Toolchain or dependency policy | [Engineering baseline](docs/ENGINEERING_BASELINE.md) and affected decision |
| Hardware or target | [Hardware profile](docs/HARDWARE_POC.md), SRS IDs and applicable open questions |
| Planning or documentation | [Plan](PLAN.md) queue and packet template, [documentation ownership](docs/README.md#recording-rules) |
| Deferred scope | [Roadmap](docs/ROADMAP.md), only when evaluating a candidate |
| Prior change or regression | Search [Work History](docs/WORK_HISTORY.md) by ID, symptom or date, then open linked evidence |

## Authority

The owner sets the direction of Enenra. Favor a reliable, usable station that is easy to maintain.
The [SRS](docs/SRS.md) owns product behavior and acceptance. [Decisions](docs/DECISIONS.md)
explain past choices. Check the original reason and current evidence before carrying one forward.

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

- Handle routine implementation directly. Within the request, revise internal algorithms, limits,
  APIs, module boundaries and earlier technical choices when behavior, compatibility, architectural
  principles and reliability hold. Try reversible alternatives within existing permissions and
  remove unsuccessful experiments.
- For a meaningful engineering choice, normally give a short heads-up before committing to a path.
  Explain the effect, recommendation, best alternative and risk in plain language. Leave room for
  input while independent work continues. Routine work needs no announcement or approval. If the
  owner wants to discuss a choice, pause that part and evaluate suggestions on their merits.
- Agree changes to product features, significant UX, hardware or cost, public compatibility,
  stored-data migration, security, licensing, publication, architectural principles and project
  governance with the owner. Check relevant [open questions](docs/OPEN_QUESTIONS.md).
  Honor earlier approval. Resolve only the affected decision before proceeding with that part.
  Irreversible actions and device access stay within explicit authorization.
- Prepare physical checks and alternatives. Report measurements separately from owner judgments
  about comfort, readability and feel. Leave unobserved behavior and subjective acceptance open.

### Challenge the direction

Question your own recommendations and the owner's ideas alike. Flag a constraint when it would
materially change the advice or conflict with the goal. Explain its source, cost and a better
option before narrowing the request. Suggest removing unnecessary features with their consequences.
Keep speculative complexity out of the implementation. Document consequential limits where they
arise, including what would fail if they changed. Enforce the underlying requirement in tests.

## Execution workflow

1. Use the goal and acceptance criteria for routine work. Use the [Plan template](PLAN.md#task-packet-template)
   for complex, risky, extended or handed-off work when it helps. Discussions stay read-only.
2. Scale [component research](CONTRIBUTING.md#assess-existing-components-before-implementing-infrastructure)
   to the decision. Track [scheduled maintenance](docs/audits/README.md#dependency-review-checkpoint)
   separately from feature work.
3. Make the smallest coherent change and choose [checks by risk](CONTRIBUTING.md#required-checks).
   Reuse applicable evidence. Retry the failing case first.
4. Keep searches and output focused. Preserve failure logs and follow the
   [portability and context checks](docs/ENGINEERING_BASELINE.md#developer-and-agent-workflow).

Delegate when the gain justifies coordination. Give a bounded scope, constraints and acceptance
criteria. Review the result and retain responsibility for integration and remaining risks.

## Engineering guardrails

- Before merging similar code, trace its callers and dependencies. Follow the
  [shared code rules](docs/CODING_STANDARD.md#sharing-code). Keep local copies when sharing would
  couple independent modules, change ownership or weaken build-time exclusion.
- Drivers acquire and validate, the aggregator selects canonical sources, evaluators derive results,
  and presentation consumes complete contracts. Cross-sensor compensation uses declared canonical or
  derived inputs. Drivers neither call other drivers nor choose provenance.
- Follow `ARCH-017` on correctness, clarity and MCU efficiency. Estimate material resource effects
  and measure when the trade-off, uncertainty or physical behavior warrants it.
- Follow the [coding standard](docs/CODING_STANDARD.md) for fixed capacity, ownership, composition,
  public headers, monotonic ordering and positive Kconfig exclusion. Public core APIs remain host-testable.
- Use only native ESP-IDF through `./tools/idf.sh`. The firmware manifest selects the exact SDK/toolchain.
  Keep locks reproducible and [third-party notices](THIRD_PARTY_NOTICES.md) current. Generated dependencies
  and build output stay untracked.
- Follow [Web observation and HTTP ownership](docs/CODING_STANDARD.md#web-observation-and-http-ownership)
  before adding polls, command observers or routes. Use established UI facilities.
- Current scope excludes runtime plugins, downloaded executable modules, non-I2C environmental buses and
  unbounded local history.
- Follow the [project license](README.md#license) and [contribution terms](CONTRIBUTING.md#distribution-status-and-third-party-material).
  Preserve third-party notices and the [safety and use disclaimer](DISCLAIMER.md).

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

Keep the handoff short. Explain what changed and why, relevant checks, limitations and the next
step if any. Include net lines and comparable image size for substantive changes when available.
Explain material growth or removed behavior. Use existing measurements.

At handoff or pause, check [Plan](PLAN.md) and [Status](STATUS.md) for accuracy. Edit only what
changed under the [recording rules](docs/README.md#recording-rules).

For macOS sandbox restrictions on the ESP-IDF configure and loopback host test, use the narrow
host approvals described in [Required checks](CONTRIBUTING.md#required-checks).
