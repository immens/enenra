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

The SRS owns product requirements. Decisions explain accepted choices and the engineering baseline owns
implementation constraints. Plans, status, memory, archives and discussions route work and evidence.
If a question could change hardware, interfaces, stored data, security or acceptance, check the exact
`Q-*` and surface any unanswered part before implementation. Incorporate accepted product answers into
the SRS, decisions and open-question record.

### Challenge the direction

Speak up without waiting for a review request when a choice risks taking the project off course.
Apply the same scrutiny to your own earlier recommendations. Flag speculative complexity,
solutions to unverified problems, disproportionate cost, and rules that distract from the
station's goals. Point out simpler or technically stronger alternatives. Separate evidence
from assumptions, explain the consequence and recommend a concrete next step. Check what
actually blocks progress before suggesting a change in priorities.

### Reconsider project constraints

Follow applicable rules without routine commentary. Use judgment even with these instructions.
Would you give materially different advice or recommend a substantially better solution without
a project constraint? If so, or if it conflicts with the request, raise it before narrowing the
answer or acting. Check whether the original reason still holds. Cite the source, explain the
trade-off and recommend what to change or keep. Never silently substitute another goal.

Adjust internal limits independently when behavior, compatibility, architecture and reliability
are preserved. Obtain owner agreement for changes to supported behavior, requirements, project
rules or accepted design decisions. Honor prior approval. Enforce the underlying requirement.
Before fixing a current value in a rule or test, identify what would break if it changed.
Document non-obvious limits at their source.

## Execution workflow

1. Keep the queue current under the [recording rules](docs/README.md#recording-rules).
   Before substantive implementation, expand only the active task using the
   [Plan template](PLAN.md#task-packet-template) and link it from Status. Mark progress in place.
   Small local fixes can use the existing task. Read-only discussions need no task.
   Follow the [periodic dependency schedule](docs/audits/README.md) under `DEC-180`.
2. Before implementing reusable infrastructure, inspect the pinned ESP-IDF sources/examples and relevant
   official Component Registry entries. Follow the [adoption criteria](CONTRIBUTING.md#assess-existing-components-before-implementing-infrastructure)
   and record `use`/`adapt`/`reject` with concrete fit or mismatch. Project-only orchestration and small local
   transformations with no plausible established facility are exempt.
3. Implement the smallest coherent slice. Update traceability and stale documents. Choose the smallest
   [check covering the change](CONTRIBUTING.md#required-checks). Reuse passing results while inputs hold.
   Retry the failing case first.
4. Keep tool output bounded. Use native scheduling for independent work and preserve full failure logs.
   Follow the [portability and context checks](docs/ENGINEERING_BASELINE.md#developer-and-agent-workflow)
   under `DEC-131`/`DEC-132`. Use the narrowest search that resolves the question.

If delegating to a local model, pass exactly one Plan packet. Require changed files, checks, unresolved
assumptions, risks and handoff. Review the result against the SRS.

## Engineering guardrails

- Before merging similar code, trace its callers and dependencies. Follow the
  [shared code rules](docs/CODING_STANDARD.md#sharing-code). Keep local copies when sharing would
  couple independent modules, change ownership or weaken build-time exclusion.
- Drivers acquire and validate, the aggregator selects canonical sources, evaluators derive results,
  and presentation consumes complete contracts. Cross-sensor compensation uses declared canonical or
  derived inputs. Drivers neither call other drivers nor choose provenance.
- Follow `ARCH-017`: correctness, then clarity, then measured MCU efficiency. Estimate operation bounds,
  cadence, storage, stack and dependencies before measuring a changed MCU path.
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

Preserve user edits. Use `apply_patch` and non-destructive Git commands. Commit, push or history changes
require owner instruction. Follow the [documentation language rule](docs/CODING_STANDARD.md#code-and-api-documentation).
Owner discussions and review notes may be in Russian.

For substantive changes, give the net line change and comparable image size when available.
Explain material growth or removed behavior. Break down by area on request or for significant growth.
Use existing measurements. Do not build solely to fill the report.

Before finishing or pausing project work, update **both PLAN.md and STATUS.md** in place.
Replace the previous checkpoint. Plan owns pending steps and blockers. Status gives the current
verified state and links to the next step. Record details once under the
[recording rules](docs/README.md#recording-rules). Group routine passes in one line.

For macOS sandbox restrictions on the ESP-IDF configure and loopback host test, use the narrow
host approvals described in [Required checks](CONTRIBUTING.md#required-checks).
