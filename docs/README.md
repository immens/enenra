# Project documentation

Use [agent routing](../AGENTS.md#request-and-context-routing) to choose the sections relevant to the task.
[Status](../STATUS.md) reports the verified state. [Plan](../PLAN.md) holds pending work.
[Memory](../MEMORY.md) is a searchable index for cold starts.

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

Record each detail once and link to it by stable ID or heading. Before handoff or pause, update
both Plan and Status in place. Replace superseded text. Leave the next step clear.

| What changed | Where to record it |
|---|---|
| Work to resume | Plan holds one checkpoint, one detailed active task and the full queue of known unfinished work in scope, including blocked tasks and decisions. |
| Current state | Status names the latest verified state, relevant limits and standing permissions. Link to the next step in Plan and to evidence. Remove obsolete runs. |
| Milestone or significant measurement | Work History holds the result, affected IDs, tested build or environment, method and limits. Link existing evidence. |
| Accepted product behavior | SRS for requirements, Decisions for choices and rationale, Open Questions for unresolved scope |
| Public or implementation contract | Affected Architecture, Web API, Network Runtime or driver integration sections |
| Engineering, tooling or dependency policy | Engineering baseline, affected contributor commands, attribution and pin sources |
| Search terms | Memory indexes terms and IDs with links to their owners. |

When a requirement, decision or finding changes the work, update the affected queue row immediately.
Add a row for each new independent outcome. Give its ID, next action or blocker and a link with
the relevant requirement, question or evidence ID. Keep deferred candidates in Roadmap.
On pause, preserve unfinished steps. On completion, keep any follow-ups in the queue, remove the
finished row and replace the checkpoint with the last confirmed step and where to resume.

Group routine successful checks in one line with the relevant result. Give detail when a failure,
measurement or limitation affects a decision or acceptance. Distinguish fixture, bench and deployed
results. Skip standalone history entries for routine edits. Consult dated evidence as needed.

## Requirement language

- **shall** means mandatory and verifiable for the stated release.
- **should** means recommended.
- **may** means permitted.
- **TBD** means unresolved and linked to a question.
