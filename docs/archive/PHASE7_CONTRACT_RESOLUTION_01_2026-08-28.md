# PHASE7-CONTRACT-RESOLUTION-01

Date: 2026-08-28

## Outcome

- `DEC-150` and SRS 0.87 define a common volatile fixed-capacity per-source measurement-conditioning seam after
  producer validation and before aggregation. Drivers, evaluator windows, trend history, and Web cadence remain
  separate owners. Exact conditioning policies and Web cadence remain `Q-DATA-007`.
- `DEC-151` closes `Q-RESET-001` with a dedicated active-high GPIO8 boot input, external nominal 10 kOhm pull-down,
  100 ms high/low debounce, project-data-only erase, release-before-restart behavior, and no Web reset authority.
- `DEC-152` limits sensor persistence to explicit slowly changed fixed integration/configuration values in project
  NVS. Automatically changing measurements, filter state, learned baselines, algorithm state, and maintenance
  progress are excluded. Exact sensor-family allowlists remain `Q-MAINT-001`.

## Validation

- `git diff --check`
- `./tools/check-context.sh audit`
- `./tools/check.sh quick`

## Remaining work

- Implement `REQ-FACTORY-RESET-UX-01` and physically verify it after the switch/pull-down is connected.
- Resolve exact per-source conditioning policies and Web display cadence under `Q-DATA-007`.
- Review official manufacturer operations and select the maintenance allowlist under `Q-MAINT-001`.
