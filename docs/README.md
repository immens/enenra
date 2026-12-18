# Project documentation

Start with the question you need to answer. [Plan](../PLAN.md#current-work-queue)
lists pending work. [Status](../STATUS.md) distinguishes local results from the deployed
build. For prior decisions, look up the component, symptom or ID in [Memory](../MEMORY.md)
and follow its evidence links.

## Document precedence

The [SRS](SRS.md) owns product behavior and acceptance. The [engineering baseline](ENGINEERING_BASELINE.md)
owns engineering constraints. [Decisions](DECISIONS.md) record rationale. Follow the
[decision boundaries](../AGENTS.md#authority) when revisiting a choice. Only an unresolved
[owner question](OPEN_QUESTIONS.md) affecting the proposed change needs an answer before that
part proceeds. Deferred candidates belong in the [roadmap](ROADMAP.md).

## Where to look

| Topic | Source |
|---|---|
| Product and user experience | [Product brief](../PRODUCT.md), [SRS](SRS.md), agreed mockups where applicable, [safety and use disclaimer](../DISCLAIMER.md) |
| Runtime structure and ownership | [Architecture](ARCHITECTURE.md), [firmware source map](../firmware/README.md) |
| Web, access control and network lifecycle | [SRS](SRS.md) requirements `WEB-*`, `NET-*` and `SEC-*`, [Private API](WEB_API.md), [Network Runtime](NETWORK_RUNTIME.md) |
| Hardware and drivers | [Reference hardware](HARDWARE_POC.md), [driver integration](DRIVER_INTEGRATION.md) |
| Implementation and validation | [Coding standard](CODING_STANDARD.md), [Contributor guide](../CONTRIBUTING.md) |
| Dependency policy, review and attribution | [Engineering baseline](ENGINEERING_BASELINE.md#dependencies-and-reproducibility), [audit checkpoint](audits/README.md), [third-party notices](../THIRD_PARTY_NOTICES.md) |
| Research | [Indoor assessments](research/INDOOR_ENVIRONMENT_ASSESSMENT.md), [weather providers](research/WEATHER_PROVIDER_CONTRACT.md) |
| Evidence and dated changes | [Work History](WORK_HISTORY.md), [audit index](audits/README.md), [archive](archive/README.md) |

### Recording rules

Keep Plan and Status current enough for someone else to resume the work.
Record each fact once and link to it elsewhere. Update only what changed.

| What changed | Where to record it |
|---|---|
| Pending work, priority, next step or blocker | List all open work in [Plan](../PLAN.md), including blocked tasks. Give enough detail to resume each task. |
| Verified results | Separate local checks from station results in [Status](../STATUS.md) and link to the next task. |
| Reusable finding, experiment or milestone | [Work History](WORK_HISTORY.md) keeps the relevant build, method, result and limits. Git covers ordinary edits. |
| Product behavior or acceptance | Update the [SRS](SRS.md) and retire answered owner questions. Keep stable IDs. |
| Significant choice or non-obvious trade-off | Explain why in [Decisions](DECISIONS.md). Mark superseded choices and link their replacement. |
| Implementation or interface | Update the affected guide or source. Move incidental implementation detail out of touched requirements as they evolve, preserving product limits and compatibility. |
| Search terms | Index recurring terms and links in [Memory](../MEMORY.md). |

Keep the next step or blocker with each task in Plan, including measurements and hardware
trials. Retire completed tasks and stale checkpoints. Use [Open Questions](OPEN_QUESTIONS.md)
only for decisions the owner needs to make.

## Requirement language

- **shall** means mandatory and verifiable for the stated release.
- **should** means recommended.
- **may** means permitted.
- **TBD** means unresolved and linked to a question.
