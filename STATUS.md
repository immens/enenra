# Project status

Last updated: 2026-09-04

Stage: phase 7 implementation

Active: `CURRENT-HARDWARE-SOAK-36H-01`; the owner has started a 36-hour observation on the unchanged
running image. Do not mutate or flash the target while this evidence run is active.

Completed and included in the running image: `WEB-UI-TAILWIND-DAISY-01`, `FINAL-UI-DESIGN-TOKENS-01`,
`CO2-EXPERT-MAINTENANCE-01`, and `WEB-STATUS-NOISE-01`.

## Current result and validation

- Status, Diagnostics and Settings use stock prefixed Daisy components and bounded Tailwind utilities while
  preserving Preact/uPlot, APIs, authorization and transactions. Responsive 390/1,280-pixel and flashed-LAN checks
  passed without horizontal overflow or browser-console errors; detailed visual evidence is archived.
- Project CSS is 1,616 bytes and embedded Web is 72,852 bytes. `./tools/check.sh full` passed; ordinary/protected/
  no-sensors images are 1,394,016 / 1,402,720 / 1,292,784 bytes. No MCU runtime state or recurring task was added.
- Status omits the redundant Hardware list; Diagnostics retains device detail, aligned inventory and readable
  provider failures. Settings uses responsive semantic columns and consistent cards.
- The [Web delivery packet](docs/archive/WEB_UI_TAILWIND_DAISY_01_2026-09-03.md) records dependency assessment,
  exact component ceiling, resource results and checks; the [token guide](firmware/presentation/design_tokens/README.md)
  explains the authoritative source and generated consumers.

## Included work

- SRS 0.106 / `DEC-178`: expert ASC/FRC and SCD4x full reset, honest read-only ASC diagnostics,
  bounded sequencer/API/UI, fake-only mutation tests and fresh-sample completion are complete.
  [CO2 delivery](docs/archive/CO2_EXPERT_MAINTENANCE_01_2026-09-03.md) retains protocol/browser evidence.
- `DEC-177`: Status hides custom-profile disclosure and available/no-action recommendations while
  retaining actual advice, metrics and independent hardware-health feedback.
- The verified running ordinary image is build `Sep 3 2026 22:01:25`, 1,394,016 bytes, ELF digest. Flash preserved NVS; the station API and
  all three LAN pages responded after restart without a browser-console error.
- Weather failed three scheduled requests on the preceding boot with `ESP_ERR_HTTP_CONNECT` (`0x7002`) but the
  first request after the final restart succeeded with HTTP 200. This is transient transport evidence, not yet a
  reproducible firmware defect; the new UI explains the known code instead of showing decimal `detail 28674`.
  [Previous delivery](docs/archive/UI_ASSESSMENT_CONSISTENCY_01_2026-09-03.md) retains flash and exact
  profile-restoration proof; [affinity evidence](docs/archive/CORE_AFFINITY_01_2026-09-03.md) retains CPU limits.

## Limits and exact next action

Next: let the owner-operated 36-hour current-hardware run complete without target mutation, then analyze its
bounded capture and record any concrete incident. It is regression evidence only and does not replace the later
`NFR-011` run on the final assembly.

After the soak, start `CONNECTED-FAULT-ISOLATION-01`: bound and exercise weather DNS/HTTP/TLS failure paths before
deciding whether measured station latency justifies a separately owned CPU0 worker. Follow it with one connected
runtime acceptance pass. Do not make an agent manage the host's active Wi-Fi/network configuration.

RTC bring-up, final display/touch, automatic light-based brightness, complete-bus `REQ-I2C-01`, and the mandatory
72-hour final-assembly run remain hardware-blocked. `Q-NFR-006` can gain network timing evidence now but cannot be
closed for the missing final display and populated I2C buses. Release provisioning remains later scope.
