# Project status

Last updated: 2026-09-03

Stage: phase 7 implementation

Completed, not flashed: `CO2-EXPERT-MAINTENANCE-01` and prior `WEB-STATUS-NOISE-01`.

Current result: accepted expert CO2 maintenance and honest ASC diagnostics are implemented and checked.
Every mutating sensor command was tested on doubles only. The
[delivery packet](docs/archive/CO2_EXPERT_MAINTENANCE_01_2026-09-03.md) records component assessment,
protocol coverage, browser limitations, full-gate stages, resources and safety boundaries.

## Implementation and validation

- SRS 0.106 / `DEC-178` accepts the CO2 expert-maintenance exception. SCD30/SCD4x now use a
  fixed driver-owned sequencer for explicit ASC/FRC; only SCD4x advertises full sensor reset.
  Read-only ASC diagnostics distinguish unknown from disabled and retain manufacturer exposure policy.
- The existing strict Web parser, depth-one mailbox, station routing and driver interface carry bounded
  parameters and explicit confirmation. Expert controls are hidden initially. Reference concentration
  has no default, rollback warnings differ, and uncertain mutation is visible without automatic replay.
- FRC preparation preserves ordinary acquisition and holds compensation updates. Driver failures abort
  preparation; command execution excludes acquisition and completion requires another sample. New waits
  include the accepted endpoint transaction budget. No project calibration backup or NVS stream exists.
- `./tools/check.sh quick` passed, including all 33 host executables, format/embedded/context/tooling
  checks. `./tools/check-host.sh sanitized` passed all 33 executables. New cases include protocol delays,
  CRC and transport failures, implicit/explicit persistence, no-op writes, no replay, driver integration,
  strict parameter parsing, and fresh-sample completion.
- The full gate began with cleanup and stopped at Clang-Tidy findings. After correction, quick,
  sanitized host, Clang-Tidy (98 files), protected target, deterministic Web and fresh default/no-sensors
  stages passed individually. The execution-permission failure is resolved.
- Web assets are 64,918 bytes (+1,697). Ordinary/protected/no-sensors images are
  1,386,080 / 1,394,784 / 1,284,848 bytes (+6,432 / +6,448 / +2,896 versus the previous baseline).
- Synthetic desktop/narrow browser checks passed. QA corrected the expert checkbox and placed feedback
  beside its action. Native confirmation automation was unreliable; deterministic confirmation/cancellation
  used a temporary test-only stub. Production confirmation code was not replaced.
- Protocol, lifecycle and API regression cases are integrated into existing host test executables.
  The temporary browser fixture is manual QA support, not a checked-in automated browser suite.
- No physical sensor command, target access, NVS erase or flash occurred. The synthetic server was stopped
  and browser tabs/viewport overrides were cleaned up. The existing unflashed Web change remains included.

## Previously completed Web change

- `DEC-177` hides the custom-profile disclosure and available/no-action recommendation panel on Status;
  metrics, actual advice and independent system-health feedback remain. This change is still unflashed.

## Previous Web validation

- The previous full gate and synthetic 1280/390 px browser checks passed. Comparison baseline:
  embedded Web 63,221 bytes; ordinary/protected/no-sensors images 1,379,648 / 1,388,336 / 1,281,952 bytes.
- No target access, settings mutation, NVS erase, reset, or flash occurred in this task. The last
  verified running image remains build `Sep 3 2026 15:22:37`, ELF digest matched at 12.6 seconds uptime.

Previous [delivery evidence](docs/archive/UI_ASSESSMENT_CONSISTENCY_01_2026-09-03.md) retains the prior
flash and profile-restoration proof; [affinity evidence](docs/archive/CORE_AFFINITY_01_2026-09-03.md)
retains CPU placement/load limitations.

## Limits and exact next action

Next implementation item: shared design tokens before the accepted Tailwind/daisyUI migration.
Deploy these completed changes only after separate owner authorization; target validation remains pending.
Do not invoke calibration/reset on physical sensors or flash without separate authorization.
Before final GUI acceptance, characterize weather/DNS/TLS timing and settle `Q-NFR-006`; affinity does
not authorize a weather worker. Final display/RTC, light optics and automatic brightness, long-duration
sensor stability, `Q-HW-005`/`008`, release provisioning, and the 72-hour run remain open.
