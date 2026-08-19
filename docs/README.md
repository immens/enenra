# ESP32 Indoor Air Quality Station — requirements

- [SRS.md](SRS.md) — the single normative Software Requirements Specification.
- [OPEN_QUESTIONS.md](OPEN_QUESTIONS.md) — decisions required to complete and baseline the SRS.
- [DECISIONS.md](DECISIONS.md) — accepted design decisions.
- [SRS_AUDIT.md](SRS_AUDIT.md) — findings from the review of the original 105-document draft and the consolidation rules used.
- [HARDWARE_POC.md](HARDWARE_POC.md) — concrete PoC hardware record and remaining bring-up selections.
- [ENGINEERING_BASELINE.md](ENGINEERING_BASELINE.md) — accepted implementation constraints, walking-skeleton strategy, and open tooling choices.
- [CODING_STANDARD.md](CODING_STANDARD.md) — enforceable embedded resource, source-layout, API-documentation, and build-profile contract.
- [ARCHITECTURE.md](ARCHITECTURE.md) — implemented startup/runtime data flow, driver-input feedback, class hierarchy, and ownership map.
- [DRIVER_INTEGRATION.md](DRIVER_INTEGRATION.md) — complete optional sensor-driver registration checklist and scalable validation strategy.
- [ROADMAP.md](ROADMAP.md) — non-normative post-PoC candidates and deferred questions.
- [../DISCLAIMER.md](../DISCLAIMER.md) — prominent non-certified-use, non-reliance, warranty, and liability warning.
- [../THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) — repository-wide third-party dependency and attribution register.

Repository-level files control work by coding agents and local models:

- [AGENTS.md](../AGENTS.md) — mandatory operating contract and document precedence;
- [MEMORY.md](../MEMORY.md) — project facts and references;
- [PLAN.md](../PLAN.md) — phase order, gates, work queue, and local-model task-packet format;
- [STATUS.md](../STATUS.md) — current focus, blockers, validation, and exact handoff.
- [CONTRIBUTING.md](../CONTRIBUTING.md) — contributor workflow and complete local validation gate.

## Document precedence

`SRS.md` is the only normative product requirements document. `ENGINEERING_BASELINE.md` constrains implementation without creating product behavior. `ROADMAP.md` contains candidates only. If explanatory text in another document conflicts with the SRS, the SRS takes precedence.

Unresolved decisions are identified by `Q-*` IDs and live in `OPEN_QUESTIONS.md`. A question is not a requirement until its answer has been incorporated into `SRS.md`.

## Requirement language

- **shall** — mandatory and verifiable for the stated release;
- **should** — recommendation, not an acceptance criterion;
- **may** — permitted behavior;
- **TBD** — unresolved and linked to a `Q-*` item.
