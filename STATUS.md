# Project status

Last updated: 2026-09-03

Stage: phase 7 implementation

Completed: `WEB-STATUS-NOISE-01`. Deployment is deferred to the next batch by owner request.

## Current outcome

- SRS 0.105 / `DEC-177`: Web Status no longer announces a custom profile or lists excluded factors.
  An available assessment with action `none` has no recommendation panel. Actual advice, loading,
  unavailable-assessment feedback, system-health alerts, and metric tiles remain visible.
- The condition uses typed API fields, not English text. Profile diagnostic/configuration metadata,
  factor participation, acquisition, OLED/RGB, storage, and network behavior are unchanged. Removed the
  obsolete disclosure CSS without adding a dependency, request, MCU state, or recurring work.
- The preceding input grouping, next-hour weather range, and assessment-participation changes remain
  intact. Tailwind/daisyUI migration stays separate; the current Preact/CSS stack is retained.

## Validation

- `./tools/check-web-assets.sh`: type check and byte-identical double build passed; embedded Web
  63,221 bytes, down 94 bytes from the preceding delivery.
- `./tools/check.sh full`: passed from generated-output cleanup through normal/sanitized host tests,
  static/format/policy checks, protected target, deterministic Web, and fresh driver/OLED target profiles.
  Ordinary/protected/no-sensors images: 1,379,648 / 1,388,336 / 1,281,952 bytes (each down 96 bytes).
- Browser QA used synthetic local fixtures, not private deployment data. Default/custom no-action,
  actual advice, starting, unavailable assessment, and hardware mismatch behaved as required.
  Desktop 1280 px and narrow 390 px checks showed no horizontal overflow; metrics and independent
  hardware warnings remained visible without the recommendation panel. Temporary server/tab stopped
  and viewport override reset. Context audit passed with no duplicate prose or broken active links.
- No target access, settings mutation, NVS erase, reset, or flash occurred in this task. The last
  verified running image remains build `Sep 3 2026 15:22:37`, ELF digest matched at 12.6 seconds uptime.

Previous [delivery evidence](docs/archive/UI_ASSESSMENT_CONSISTENCY_01_2026-09-03.md) retains the prior
flash and profile-restoration proof; [affinity evidence](docs/archive/CORE_AFFINITY_01_2026-09-03.md)
retains CPU placement/load limitations.

## Limits and exact next action

Include this Web change in the next owner-authorized flash batch; it is not yet on the device. Next
planned discussion is the fixed per-family CO2 ASC policy (`CO2-ASC-POLICY-01`), without FRC or a wizard.
Before final GUI acceptance, characterize weather/DNS/TLS timing and settle `Q-NFR-006`; affinity does
not authorize a weather worker. Final display/RTC, light optics and automatic brightness, long-duration
sensor stability, `Q-HW-005`/`008`, release provisioning, and the 72-hour run remain open.
