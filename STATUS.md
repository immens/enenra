# Project status

Last updated: 2026-09-03

Stage: phase 7 implementation

Completed: `CORE-AFFINITY-01`. No implementation task is currently in progress.

## Current outcome

- SRS 0.103 / `DEC-175`: existing station/main is CPU1/priority 6; HTTP and MQTT are CPU0/5;
  TCP/IP is CPU0/18. Wi-Fi, default event loop, esp_timer, and mDNS retain CPU0/SDK priorities.
  Other SDK tasks are unchanged. Future GUI is assigned CPU1/4 but not implemented.
- No new task, stack, queue, scheduler, or dependency. SDK configuration and native task APIs own
  placement; generated profile checks guard the accepted values.
- `/api/diagnostics/platform` exposes HTTP execution and completed-window station execution:
  runtime affinity, observed core, and effective priority. This is not CPU utilization.
- Seven environmental drivers, VEML7700, temporary OLED, MQTT/weather, and configuration schema 8
  remain intact. Ordinary app-only flash preserved NVS and accepted inventory generation 2.

## Validation

- Clean `./tools/check.sh full` passes: normal/sanitized hosts (33 executables), formatting and
  policy/tool checks, Clang-Tidy, protected target, reproducible Web, and default/no-sensors graphs.
- Ordinary/protected images: 1,373,600 / 1,382,304 bytes (+736 each). No-sensors: 1,275,904 bytes.
  Web assets unchanged at 63,075 bytes.
- Live build `Sep 3 2026 14:18:12`, ELF digest verified at 12 seconds uptime.
  HTTP reports affinity/core/priority 0/0/5; station reports 1/1/6.
- Two 90-second runs with three bounded Web clients complete 306 JSON requests without failures.
  At four minutes all seven sensors are operational with zero acquisition errors this boot; light
  is current, MQTT has no disconnect/publication errors, and weather has completed HTTP 200.
- Separate steady windows: maximum station pass 50–67 ms, lateness 32–33 ms. Minimum remaining
  internal heap/station stack/HTTP stack: 33.4% / 41.0% / 43.1%, above the 25% requirement.
- Startup includes a 751 ms pass and 1,078 ms lateness around the initial weather request.
  This is not evidence that pinning removes service blocking or proves long-term stability.
- Context audit passes. No host-network changes, saved-setting mutations, or NVS erase by the agent.

Detailed [affinity evidence](docs/archive/CORE_AFFINITY_01_2026-09-03.md) records the official-component
gate, baseline limitations, and traceability. Prior [VEML7700 evidence](docs/archive/VEML7700_LIGHT_01_2026-09-03.md)
retains the local-light boundary.

## Limits and exact next action

Discuss and define the fixed per-family CO2 ASC policy (`CO2-ASC-POLICY-01`) before implementation;
do not add FRC, owner calibration controls, or an outdoor calibration wizard.

Before final GUI acceptance, isolate weather/DNS/TLS timing under repeatable conditions and settle
`Q-NFR-006`. Weather HTTPS still runs in the station service; no worker is authorized merely by
affinity or the startup spike. Final display/RTC, light optics and automatic brightness, long-duration
sensor stability, `Q-HW-005`/`008`, release provisioning, and the 72-hour run remain open.
