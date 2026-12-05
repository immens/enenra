# Project documentation

Choose a starting point by task.

## Start here

| Goal | Read first | Continue with |
|---|---|---|
| Understand the product | [SRS](SRS.md), [disclaimer](../DISCLAIMER.md) | [open questions](OPEN_QUESTIONS.md), [decisions](DECISIONS.md) |
| Understand the implementation | [architecture](ARCHITECTURE.md), [firmware source map](../firmware/README.md) | [engineering baseline](ENGINEERING_BASELINE.md), [hardware profile](HARDWARE_POC.md) |
| Change production code | [contributing guide](../CONTRIBUTING.md), [coding standard](CODING_STANDARD.md) | [firmware source map](../firmware/README.md), relevant SRS IDs and subsystem document |
| Add or change a sensor | [driver integration guide](DRIVER_INTEGRATION.md) | Architecture driver sections, hardware profile, relevant SRS IDs |
| Change LAN/captive Web or HTTP handlers | [private Web API](WEB_API.md), relevant Web/security SRS IDs | [architecture](ARCHITECTURE.md), [engineering baseline](ENGINEERING_BASELINE.md) |
| Change Wi-Fi station/captive runtime | [network runtime integration](NETWORK_RUNTIME.md), relevant Network SRS IDs | [architecture](ARCHITECTURE.md), [engineering baseline](ENGINEERING_BASELINE.md) |
| See current progress | [status](../STATUS.md), current task in [plan](../PLAN.md) | Only task-specific documents routed by [AGENTS.md](../AGENTS.md) |
| Evaluate deferred work | [roadmap](ROADMAP.md) | Relevant open questions and decisions |
| Review assessment/index research | [indoor-environment assessment note](research/INDOOR_ENVIRONMENT_ASSESSMENT.md) | Relevant evaluator/reference requirements and open questions |
| Follow work history | [work history](WORK_HISTORY.md), [archive](archive/README.md) | Scope, verification, deployments, and earlier snapshots |

## Product requirements and decisions

- [SRS.md](SRS.md) — the sole normative product requirements specification for the current connected
  standalone iteration, including its completed PoC foundation.
- [OPEN_QUESTIONS.md](OPEN_QUESTIONS.md) — unresolved `Q-*` items; an unanswered question is not permission
  to invent behavior.
- [DECISIONS.md](DECISIONS.md) — accepted rationale and traceability. It does not override the SRS.
- [ROADMAP.md](ROADMAP.md) — non-normative candidates still deferred beyond the active iteration.
- [DISCLAIMER.md](../DISCLAIMER.md) — non-certified-use, non-reliance, warranty, and liability warning.

## Design and engineering

- [ARCHITECTURE.md](ARCHITECTURE.md) — implemented data flow, class hierarchy, ownership, and deferred
  boundaries. It remains one document because these views cross-reference the same runtime model.
- [HARDWARE_POC.md](HARDWARE_POC.md) — reference hardware, wiring, and bounded bench evidence.
- [ENGINEERING_BASELINE.md](ENGINEERING_BASELINE.md) — accepted implementation and tooling selections.
- [CODING_STANDARD.md](CODING_STANDARD.md) — enforceable embedded resource, source-layout, API, and
  build-profile rules.
- [DRIVER_INTEGRATION.md](DRIVER_INTEGRATION.md) — optional-driver registration checklist and scalable
  validation strategy.
- [WEB_API.md](WEB_API.md) — private unversioned firmware/bundled-client HTTP contract, polling,
  authorization transactions, and volatile-history transport.
- [NETWORK_RUNTIME.md](NETWORK_RUNTIME.md) — station/captive state ownership, platform seam, event bounds,
  reconnect/candidate flow, and the target-composition gate.
- [firmware/README.md](../firmware/README.md) — concise ownership map for the self-contained firmware
  project and its private application subtrees.
- [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) — incorporated dependencies and attribution.

## Research and references

- [audits/README.md](audits/README.md) — reconciled audit findings and the dated dependency-review checkpoint;
  raw reports/evidence are non-normative and read only when a selected finding needs them.
- [research/INDOOR_ENVIRONMENT_ASSESSMENT.md](research/INDOOR_ENVIRONMENT_ASSESSMENT.md) — non-normative
  review of indoor assessment models, formal named AQIs, WHO guideline comparisons, and the optional GO
  IAQS compatibility path.
- [research/WEATHER_PROVIDER_CONTRACT.md](research/WEATHER_PROVIDER_CONTRACT.md) — dated provider evidence,
  extension cases and implementation/acceptance mapping for `DEC-195`; the SRS owns product behavior.

## Current work and agent context

- [STATUS.md](../STATUS.md) owns the current outcome, blockers, validation, and next action.
- [PLAN.md](../PLAN.md) owns the phase queue and at most one active task packet.
- [AGENTS.md](../AGENTS.md#request-and-context-routing) routes a request to the relevant sections.
- [MEMORY.md](../MEMORY.md) indexes durable, non-obvious facts by topic, with links to their sources.
- [WORK_HISTORY.md](WORK_HISTORY.md) records dated scope changes and milestones with evidence links.

For “continue the task,” start with Status and the active packet. For “why did pressure appear in
Microclimate,” find the change in Work History, read `DEC-210` and `DEC-215`, and check the current Web component
if the question concerns what it does now. For a new chart change, search Memory for `HIST-008`,
then read the matching SRS and API sections and check the current chart.

### Recording rules

Historical measurements describe the builds tested at the time. The history groups related
changes by task. Use decision IDs and verification headings to locate the supporting evidence.

Give each claim one owner. Use a stable task, requirement, decision, or question ID when one exists.
Summaries link to the relevant section or evidence. Distinguish the requested scope from an agent
assumption or a later correction. Use the same source links and evidence limits in any available
assistant memory, subject to its host rules. The repository workflow is usable on its own.

| What changed | Where it goes | What to record |
|---|---|---|
| Accepted product decision or open question | SRS, Decisions, or Open Questions | Exact scope, owner decision, rationale, and affected IDs. Mark assumptions separately. |
| Work to do or a scope change | Plan packet | Requested outcome, boundaries, dependencies, and observable acceptance. |
| Current result or blocker | Status | What is ready, what was checked, what is pending, and the next action. |
| Completed milestone or correction | Work History | Date, topic or task ID, what changed, and a link to evidence. |
| Test result or deployment | Relevant audit or evidence note | Command or procedure, tested environment or image, observed result, and remaining limits. |
| Durable fact useful across tasks | Memory | Searchable topic, short fact, and authoritative project source. |

Use terms such as planned, implemented, verified with a fixture, verified on the target, and deployed
only when the corresponding evidence exists. Keep current hardware, versions, and measurements in
their owner documents or evidence. Treat a memory conflict as a cue to check the source and repair
the stale entry or link.

## History

[`archive/`](archive/README.md) contains historical evidence, including the original
[SRS consolidation audit](archive/SRS_AUDIT.md). Use the live documents for current behavior.

## Document precedence

`SRS.md` is the only normative product requirements document. `ENGINEERING_BASELINE.md` constrains
implementation without creating product behavior. `ROADMAP.md` contains candidates only. If explanatory
text in another document conflicts with the SRS, the SRS takes precedence.

Unresolved decisions are identified by `Q-*` IDs and live in `OPEN_QUESTIONS.md`. A question is not a
requirement until its answer has been incorporated into `SRS.md`.

## Requirement language

- **shall** — mandatory and verifiable for the stated release;
- **should** — recommendation, not an acceptance criterion;
- **may** — permitted behavior;
- **TBD** — unresolved and linked to a `Q-*` item.
