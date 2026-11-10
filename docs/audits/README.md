# Audit index and dependency review checkpoint

Check the outcome of each finding before acting on it. The SRS and accepted decisions take precedence.

- [September 2026 triage](AUDIT_TRIAGE_2026-09-05.md) — current-source verification, priorities, duplicates,
  acceptance boundaries and findings from both imported reports.
- [SDK patch evidence](SDK_PATCH_2026-09-05.md) — exact installed fixes, configuration discrepancies, tool/data
  review and build-versus-target acceptance for `DEPENDENCY-PATCH-01`.
- Execution order and the next bounded packet: [PLAN.md](../../PLAN.md).
- [Correction batch evidence](AUDIT_CORRECTIONS_2026-09-05.md) — implementation boundaries, focused regressions
  and combined target acceptance, separate from the imported findings.
- Recurring review policy: [engineering baseline](../ENGINEERING_BASELINE.md#scheduled-dependency-maintenance-dec-180).

## Dependency review checkpoint

| Field | Current value |
|---|---|
| Last review | 2026-09-05: firmware/Web security, installed SDK patch, bundled host-tool delta, doctest and IANA data |
| Next routine review due | 2026-10-05, at the next active task transition; earlier on policy triggers |
| Pending acceptance | 6.0.3 clean gate and ordinary target verified; combined MQTT fault/resource acceptance remains open |
| Current pins | SDK 6.0.3; other versions retained. Authoritative versions remain in manifests, locks, source pins, and tooling |

Advance this checkpoint only after recording the reviewed scope, remaining gaps, and update/defer decisions.
This is a work-selection reminder, not a background scheduler or an automatic dependency updater.

2026-10-23 task selection: the review is overdue. `REQ-WEATHER-PROVIDERS-01` changes requirements/planning
only and adds no dependency or executable path. `DEPENDENCY-REVIEW-02` is queued before weather production
changes; review coverage remains outstanding and the last-review date is not advanced by provider research.

Original September reports, device captures and reproduction scripts are archived privately.
Remove deployment identifiers and local paths before sharing any extracts.
