# Enenra delegation

Keep the current lead. Delegate a distinct task when it saves effort after briefing,
review and integration, or improves the result. Start with one worker. Add workers
only for independent tasks. Workers cannot delegate.

## Assign work

Choose by capability. Use a lightweight model for focused tests, documentation and
evidence, a coding model for implementation and a visual model for visual review.
Use deeper reasoning for diagnosis, complex changes and independent code review.
Follow local model preferences when available. The lead covers unavailable roles
and reports any missing independent review.

Start with fresh context and read-only access. Give one deliverable, relevant paths,
constraints, acceptance cases, permitted checks and a brief handoff covering results
and uncertainties. For edits, assign exact files. Agree on interfaces first and
protect existing edits. Give every file, fixture and output directory one writer,
including the lead. Isolate host builds. Wait for a writer to finish before integration
or reassignment, even after a timeout. Stop and reconcile conflicts.

Implementers may edit assigned module internals, tests and module documentation. Test and
documentation workers edit only their assigned tests and module docs.
The lead owns design, shared contracts and documents, dependencies, build configuration
and full checks. Only the lead may use authorized device access, change settings, mutate
Git state or publish. All [owner permissions](../../AGENTS.md#authority) still apply.

## Review the integrated change

The lead inspects all edits, tests, new files and affected callers. Check failure paths,
recovery, simplicity and firmware resource costs. Run the [relevant checks](../../CONTRIBUTING.md#required-checks).

For independent review, pause edits and fingerprint the integrated files, including
new files and tests. Ask a non-author to examine the change read-only without suggesting
a verdict. Verify findings and compare the final files against the reviewed version.
Repeat affected checks. Request another review of the delta only if it could change
the conclusions. Keep host results, device observations and owner acceptance distinct.
