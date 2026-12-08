# Documentation and context review · 2026-12-08

`DOC-CONTEXT-01` / `DEC-132`. This review used the tracked guides, project skills, current sources,
dependency manifests, verification tools and existing target evidence. Requirements and release gates
remain in the [SRS](../SRS.md). Active work is in [Plan](../../PLAN.md).

## Corrections

- The active queue described already-verified work as pending alongside real release blockers. Current
  status and next action now link to the original evidence. The full physical-display, weather and
  final-assembly checks remain pending.
- The SRS mixed current requirements with more than 100 older revision entries. The
  [revision notes](SRS_REVISION_NOTES_2026-12-08.md) are preserved separately. The
  [resolved questions](RESOLVED_QUESTIONS_2026-12-08.md) also moved out of the open list.
- The roadmap, hardware note and Web skill had stale display or migration states. The README described
  ordinary logs as INFO and the default full gate as clean. The network guide expected a portal smoke
  that had already passed. Corrected these against checked-in defaults, code and linked evidence.
- Agent routing now points to the specific owner for each contract and workflow. Context checking uses
  Git's tracked and non-ignored working-tree paths and excludes archive documents. Ignored local critique
  output is outside the check. The regression covers a tracked exception, a draft, an ignored file and a deletion.

## Validation and size

| Scope | Before | After |
|---|---:|---:|
| Always-read context (`AGENTS.md`, `STATUS.md`, `PLAN.md`) | 3,275 words | 1,271 words |
| Active repository Markdown (same 60 files, excluding archives and ignored files) | 186,717 words | 175,298 words |
| SRS requirement rows | 516 | 516 |

The ordered requirement rows match the previous revision exactly and all IDs are unique. All 111
`Revision note` entries and the resolved-question table remain available in the archive. The quick gate
and context audit passed. Both Web skills passed frontmatter validation. A separate local heading-link
check found no missing Markdown anchors in the active set and the updated archive pages. No firmware
change or new target test was needed for this review.

## Completed task index

| Former active ID | Evidence |
|---|---|
| `BMP58X-01` | [BMP58x verification](../../firmware/drivers/bmp58x/README.md#verification) |
| `DISPLAY-FIXED-PAGES-01`, `DISPLAY-LOCAL-RECOVERY-01` | [Devices and recovery checks](../audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification) |
| `DISPLAY-NAVIGATION-POLISH-01`, `DISPLAY-LIVE-PAGES-01` | [Selected-panel deployments and owner checks](DISPLAY_LIVE_PAGES_2026-11-17.md) |
| `FINAL-DISPLAY-BRINGUP-01` | [Physical peripheral bring-up](../HARDWARE_POC.md#selected-presentation-hardware-and-remaining-work) |
| `SERVICE-FAILURE-DIAGNOSTICS-01` | [MQTT broker power interruption](../WORK_HISTORY.md#mqtt-broker-power-interruption). Weather acceptance remains in `WEATHER-CONFORMANCE-01`. |
| `DEPENDENCY-MDNS-PATCH-01` | [LAN and captive checks](../WORK_HISTORY.md#captive-ap-mdns) |
| `DEPENDENCY-SDK-SECURITY-01` | [SDK migration evidence](../WORK_HISTORY.md#esp-idf-611-migration) |
| `RUNTIME-FAULTS-01` | [Follow-up remediation](../WORK_HISTORY.md#follow-up-audit-of-untouched-subsystems). Weather acceptance remains in `WEATHER-CONFORMANCE-01`. |
| `TOOL-CLEAN-01` | [Cleanup regression and preview](../WORK_HISTORY.md#project-build-cleanup) |

## Retained bring-up evidence

The 2026-08-24 reference run started captive AP, DHCP, mDNS, the then eight-route Web server,
OLED bootstrap and five accepted sensors without reset or stack overflow. After initialization,
on-demand diagnostics showed 4,976 of 8,192 free station/main-task stack bytes (39.26% peak use),
2,896 of 6,144 free Web-task stack bytes (52.86% peak use), and 166,515 of 303,771 free internal heap
bytes. These observations preceded legacy DNS/redirect compatibility. See
[clean commissioning](../WORK_HISTORY.md#clean-commissioning) for later portal evidence. These runs
are bounded observations of their own build profiles.
