# Project documentation

Use [agent routing](../AGENTS.md#request-and-context-routing) to choose the sections relevant to the task.
[Status](../STATUS.md) reports the current outcome and next action. [Plan](../PLAN.md) holds pending work
and the active packet. [Memory](../MEMORY.md) is a searchable index for cold starts.

## Document precedence

The [SRS](SRS.md) is the sole normative product specification. [Decisions](DECISIONS.md) explain accepted
choices, and the [engineering baseline](ENGINEERING_BASELINE.md) defines implementation constraints.
An unanswered [open question](OPEN_QUESTIONS.md) requires an accepted answer before changing the affected
contract. The [roadmap](ROADMAP.md) contains deferred candidates.

## Where to look

| Topic | Source |
|---|---|
| Product and user experience | [Product brief](../PRODUCT.md), [SRS](SRS.md), [safety and use disclaimer](../DISCLAIMER.md) |
| Runtime structure and ownership | [Architecture](ARCHITECTURE.md), [firmware source map](../firmware/README.md) |
| Web contracts and network lifecycle | [Private API](WEB_API.md), [Network Runtime](NETWORK_RUNTIME.md) |
| Hardware and drivers | [Reference hardware](HARDWARE_POC.md), [driver integration](DRIVER_INTEGRATION.md) |
| Implementation and validation | [Coding standard](CODING_STANDARD.md), [Contributor guide](../CONTRIBUTING.md) |
| Dependency policy, review and attribution | [Engineering baseline](ENGINEERING_BASELINE.md#dependencies-and-reproducibility), [audit checkpoint](audits/README.md), [third-party notices](../THIRD_PARTY_NOTICES.md) |
| Research | [Indoor assessments](research/INDOOR_ENVIRONMENT_ASSESSMENT.md), [weather providers](research/WEATHER_PROVIDER_CONTRACT.md) |
| Evidence and dated changes | [Work History](WORK_HISTORY.md), [audit index](audits/README.md), [archive](archive/README.md) |

### Recording rules

Historical measurements describe the builds tested at the time. The history groups related
changes by task. Use decision IDs and verification headings to locate the supporting evidence.

Give each claim one owner. Use stable requirement, decision, question and task IDs. Link to evidence
from summaries, preserving the tested environment and acceptance boundary.

| What changed | Where to record it |
|---|---|
| Accepted product behavior | SRS for the requirement, Decisions for the rationale, Open Questions for remaining scope |
| Substantive or interrupted work | Plan holds the steps, progress, acceptance and blockers. Link from Status. |
| Current result, blocker or next action | Status, with links to the current packet and evidence |
| Completed milestone or important evidence | Work History and the affected requirement/test traceability |
| Test or deployment | Evidence with the command, environment/image, result and limits |
| Public or implementation contract | Affected Architecture, Web API, Network Runtime or driver integration sections |
| Engineering, tooling or dependency policy | Engineering baseline, affected contributor commands, attribution and pin sources |
| Durable fact useful across tasks | Memory entry with its authoritative source |

Update Plan and Status together before handoff or pause. Keep one current checkpoint in Plan
when closing a task. Local fixes need no separate history entry. Link to detailed evidence.
Use repository evidence to distinguish implemented, fixture-verified, target-verified and deployed.
Keep historical measurements out of Status after they stop affecting the next action. Read archived
documents and dated audits only for the selected finding or evidence.

## Requirement language

- **shall** means mandatory and verifiable for the stated release.
- **should** means recommended.
- **may** means permitted.
- **TBD** means unresolved and linked to a question.
