# Audit index and dependency review checkpoint

Check the outcome of each finding before acting on it. The SRS and accepted decisions take precedence.

The September device probe records the API at that date. For a current MQTT observation use
`GET /api/diagnostics/overview` and inspect `mqtt` as described in the [API guide](../WEB_API.md#diagnostics-overview).
- [September 2026 triage](AUDIT_TRIAGE_2026-09-05.md) — current-source verification, priorities, duplicates,
  acceptance boundaries and findings from both imported reports.
- [SDK patch evidence](SDK_PATCH_2026-09-05.md) — exact installed fixes, configuration discrepancies, tool/data
  review and build-versus-target acceptance for `DEPENDENCY-PATCH-01`.
- [November dependency review](DEPENDENCY_REVIEW_2026-11-10.md) — exact pin decisions, reachability and follow-up batches.
- [December dependency review](DEPENDENCY_REVIEW_2026-12-08.md) — Web and display updates, exact retained
  pins, local advisory matching and commissioning checks.
- [Web build dependency patch](WEB_DEPENDENCY_PATCH_2026-11-10.md) — resolved pins, local advisory match and verification.
- [mDNS dependency update](MDNS_DEPENDENCY_PATCH_2026-11-10.md) — exact responder pin, build and target checks.
- [IANA catalogue update](TZDATA_DEPENDENCY_PATCH_2026-11-10.md) — verified archives, changed rules and Havana projection limit.
- [Pre-flash dependency recheck](PRE_FLASH_DEPENDENCY_RECHECK_2026-11-10.md) — candidate versions, constraints and update batches.
- [November 25 remediation](REMEDIATION_PLAN_2026-11-25.md) — numbered findings, fixes, verification and hardware follow-up.
- [November 25 reliability follow-up](RELIABILITY_FOLLOWUP_2026-11-25.md) — ten findings and separate Web API audit scope.
- [Web API audit](WEB_API_AUDIT_2026-11-25.md) — browser latency baseline, contract gaps, and migration options.
- [UI review follow-up](UI_REVIEW_FOLLOWUP_2026-12-04.md) — Impeccable and Unslop findings, Devices verification,
  and display prototype measurements.
- [Web and display review](UI_REVIEW_2026-12-16.md) — Ponytail and Impeccable findings for owner review
  in Russian, browser reproductions, LVGL scenarios and outstanding physical checks.
- [December architecture audit](../WORK_HISTORY.md#2026-12-06) — publication and inventory recovery, shared
  mutation intake, profile evidence, code removal and ordinary target smoke.
- [Follow-up audit](../WORK_HISTORY.md#follow-up-audit-of-untouched-subsystems) — weather cadence, local
  inactivity, MQTT handoff, and current documentation corrections.
- [Enenra simplification review](SIMPLIFICATION_2026-12-09.md) — numbered proposals for owner discussion
  in Russian, code growth measurements, trade-offs and verification.
- Execution order and the next bounded packet: [PLAN.md](../../PLAN.md).
- [Correction batch evidence](AUDIT_CORRECTIONS_2026-09-05.md) — implementation boundaries, focused regressions
  and combined target acceptance, separate from the imported findings.
- Recurring review policy: [engineering baseline](../ENGINEERING_BASELINE.md#scheduled-dependency-maintenance-dec-180).

## Dependency review checkpoint

| Field | Current value |
|---|---|
| Last review | [2026-12-29](DEPENDENCY_REVIEW_2026-12-29.md) covered SDK and bundled code, components, Web, vendor sources, tools and IANA. |
| Next actions | Update [Component Manager](DEPENDENCY_REVIEW_2026-12-29.md#update-the-host-component-manager) before the next fresh build. Review the [Web batch](DEPENDENCY_REVIEW_2026-12-29.md#web-and-host-tools) separately. Recheck bundled WASM helpers when Tailwind changes. |
| Next routine review due | 2027-01-28 during active work, or earlier on policy triggers |
| Target checks after the refresh | [Physical panel navigation and touch](../WORK_HISTORY.md#panel-navigation-with-six-web-connections) passed under Web load. Repeat LAN/captive mDNS, graceful MQTT transitions and broker interruption with the refreshed components. |
| Current pins | Manifests, locks, source pins, and tooling remain authoritative. |

Advance this checkpoint only after recording the reviewed scope, remaining gaps, and update/defer decisions.
This is a work-selection reminder, not a background scheduler or an automatic dependency updater.

Original September reports, device captures and reproduction scripts are archived privately.
Remove deployment identifiers and local paths before sharing any extracts.
