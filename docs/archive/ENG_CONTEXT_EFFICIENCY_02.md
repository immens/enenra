# ENG-CONTEXT-EFFICIENCY-02

Completed: 2026-08-25

Scope: build output and the documents read at the start of a task.

## Accepted policy

Under `DEC-131`, each pinned tool schedules independent checks in parallel. Dependent stages
run in order. Hosts can limit the worker count. By default, successful checks report the stage,
result and resource use. Request verbose output for details. Failures report status and the end
of the log, with a complete temporary log where possible. Summarize broad searches before
opening individual results.

## Applied reductions

- Removed 35 completed rows from always-read `PLAN.md` into
  `docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md`.
- Replaced historical Network/Web/build narratives in disposable `STATUS.md` with a current capability
  summary; task archives and routed architecture documents retain detail.
- Removed the stale fast-changing implementation snapshot from `MEMORY.md`, corrected mandatory service/
  plaintext-development facts, and routed current implementation evidence exclusively to status/plan.
- Clarified that read-only answers and trivial non-contract edits do not require task/status churn; narrowed
  the official-component gate to substantive reusable facilities with a plausible established candidate.
- Made the clean full gate mandatory for production/build/dependency/toolchain/release work rather than every
  documentation-only change. Tightened checked live-context budgets to prevent silent regrowth.

The automatically routed `AGENTS.md` + `STATUS.md` + `PLAN.md` set fell from 26,879 to 19,651 bytes despite
adding the explicit efficiency policy, a 7,228-byte (27%) reduction. Cold-start `MEMORY.md` fell from 11,775
to 10,912 bytes. Final checked live context is 3,943 of the new 4,600-word combined budget rather than
exceeding the former 5,000-word budget during an active task.

## Documentation graph assessment

- Keep `docs/SRS.md` as one normative document. Its 399 stable IDs and section routing make selective lookup
  cheaper and safer than splitting product authority across domain files.
- Keep `docs/ARCHITECTURE.md` as one implemented-model document for now. Specialized driver, network, and Web
  guides already provide task entry points; splitting the shared ownership/data-flow model would add links
  and synchronization edges without reducing the bytes needed for a bounded section lookup.
- In `docs/DECISIONS.md`, 110 rows exceed 300 characters. Search by decision ID.
  Splitting 131 decisions into sections or indexed files would require a separate review of links.
- Use the same ID search in `docs/SRS.md` and `docs/OPEN_QUESTIONS.md`. Keep the tables for readers.
- `AGENTS.md` is the largest file read by default. Local models may lack system instructions,
  so retain the rules for permissions, safety, firmware constraints and task routing.

## Remaining tooling candidates

Direct `check-build-profiles.sh measure`, protected-target, and raw `idf.sh build/monitor` calls remain native-
verbose. The canonical aggregate gate already captures them, and direct calls are mostly focused diagnosis or
release evidence. If they repeatedly enter AI context, add the same default concise/`--verbose` wrapper at one
shared shell boundary; do not independently suppress each child tool or hide live monitor diagnostics.

## Evidence

`./tools/check-context.sh` passed at 3,943 / 4,600 words. The documentation-only final gate is
`./tools/check.sh quick`; no firmware was flashed.
