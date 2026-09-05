# Context review — audit intake and dependency maintenance

Trigger: `DEC-132` authority/routing additions and audit intake, 2026-09-05.

`./tools/check-context.sh audit` passes active links and live budgets. Before the routing/status changes,
always-read AGENTS/STATUS/PLAN contained 3,031 words; the first post-change check reports 3,029. The combined
four-file budget changes from 4,463 to 4,461 words, with no budget increase. Small final validation notes remain
inside the same limits. No exact duplicated prose candidates were reported.

`DEC-180` and the engineering baseline define maintenance policy. The audit index tracks dates
and status. PLAN sets the order of work. The SRS still defines product requirements.

Move completed work out of PLAN to stay within budget. Review long requirements and the size of
MEMORY when updating them. Consult raw reports and JSON only as needed. Remove deployment
details before publication.
