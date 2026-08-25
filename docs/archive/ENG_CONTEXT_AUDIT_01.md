# ENG-CONTEXT-AUDIT-01

Completed: 2026-08-25

Scope: recurring repository context health, bounded audit evidence, and aggregate-gate metrics.

## Accepted policy

`DEC-132` combines cheap continuous structural checks with event-driven semantic review. Exact token counts
are model-dependent; checked budgets therefore use reproducible words, while audit evidence reports UTF-8
bytes as well. Long lines and exact repeated prose are candidates for review rather than automatic failures.

## Automated guarantees

- `./tools/check-context.sh` enforces the four live-file and combined word budgets, validates local links in
  active Markdown, rejects completed tasks or multiple active tasks in the live queue, and prevents a
  fast-changing implementation snapshot from returning to cold-start `MEMORY.md`.
- `./tools/check-context.sh audit` excludes archives/generated trees and bounds every ranked result to ten.
  It reports active-document totals, always-read size, largest documents, lines over 300 columns, exact
  normalized cross-document prose duplicates of at least 160 characters, and local-link validity.
- `./tools/check.sh <quick|full> --metrics` reports stage/gate elapsed milliseconds and, in concise mode,
  child-output bytes captured rather than forwarded. Default output and preserved failure evidence remain
  unchanged.

## Explicit manual responsibility

Automation does not decide semantic equivalence, conflicting authority, correct contract ownership, whether
task routing is minimal/useful, whether a long table is justified, or whether content belongs live, split,
or archived. A project owner or context-aware agent reviews those questions at phase boundaries, after five
to ten substantive completions, when authority/routing documents change, when closed-task live context
reaches 85% of a budget, after repeated routing/compaction/oversized-output incidents, and before release.

## Evidence

- `./tools/check-context.sh audit`: 29 active Markdown documents, 93,322 words/723,504 bytes; always-read
  `AGENTS.md` + `STATUS.md` + `PLAN.md` at 2,599 words/19,992 bytes; checked live set including conditional
  cold-start `MEMORY.md` at 3,982/4,600 words; 397 lines over 300 columns; zero exact duplicate-prose
  candidates; all 125 active local links valid.
- `./tools/check.sh quick --metrics`: six stages passed; 13,460 ms cumulative stage time, 13,674 ms gate
  time, and 12,381 bytes of successful child output captured instead of forwarded.
- `./tools/check.sh full --metrics`: all 12 stages passed from clean output in 247,450 ms; 485,805 bytes of
  successful child output were captured. Firmware images remain default 1,000,336 bytes,
  protected-storage 1,009,424 bytes, and no-sensors 925,264 bytes.
- No firmware source, image, or target state changed; no flash was performed.
