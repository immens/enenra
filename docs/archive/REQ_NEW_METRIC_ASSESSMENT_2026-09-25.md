# New-metric assessment gate

Completed: 2026-09-25

Requirements: `ARCH-007`, `EVAL-014`, `AQI-020`.

Every new canonical environmental capability with human exposure, pollution, ventilation, or comfort
meaning now requires an explicit Room-condition assessment disposition. The normal result is a complete
versioned evaluator/profile addition. An informational or observation-only result requires an explicit
SRS rationale; a temporary exception also requires a tracked blocking question/task. Driver, canonical,
history, diagnostics, and presentation integration no longer suffice to call such a capability complete.

The rule does not force auxiliary diagnostics or equivalent representations into Room condition, and it
does not add sensor-model branches to the evaluator. Drivers that provide already modelled capabilities
continue to integrate through capability mappings and source preferences.

SFA40 formaldehyde remains the current explicit observation-only exception. Its independent HCHO
measurement, history, diagnostics, and presentation behavior are unchanged. `REQ-HCHO-ASSESSMENT-01` and
`Q-AQI-007` now own the evidence-backed bands, time basis, quality treatment, window/recovery behavior,
factor/action/tie order, profile representation, and tests required before HCHO affects Room condition.

Validation: `./tools/check.sh quick`, `./tools/check-context.sh audit`, and `git diff --check` passed.
