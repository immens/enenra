# Delivery plan

Last updated: 2026-12-11

## Resume here

Phase 7. [Web refresh](docs/WORK_HISTORY.md#web-refresh-with-an-offline-sensor) passed, and the bench
confirmed [SFA40 recovery and renewed readings](docs/WORK_HISTORY.md#sfa40-return-after-reconnection).
The [adaptive Web Gases layout](docs/WORK_HISTORY.md#adaptive-web-gases-layout) and
[cause-first Web Status](docs/WORK_HISTORY.md#cause-first-web-status-deployment) are deployed
and verified. The [panel Status spacing and update changes](docs/WORK_HISTORY.md#stable-status-spacing-and-updates)
are deployed and passed SDL. [WEB-CAPTIVE-SCOPE](docs/WORK_HISTORY.md#captive-redirect-on-the-lan-listener)
passed host checks and built. The forwarded and captive paths still need target observation.
Resume [physical display acceptance](#final-display-ui-01) with the owner.

### FINAL-DISPLAY-UI-01

Continue [TEST-026](docs/SRS.md#15-verification-and-acceptance) on the physical portrait panel.
The owner confirmed LCD and touch after an [empty-slot cold start](docs/WORK_HISTORY.md#dec-219-simplification).
Keep the slot empty and preserve settings and inventory.

1. With the owner, check Status readability and update rhythm at 1.5 m, then swipes, position cue and
   wrap in both directions.
2. Check paging, Back, idle return and the remaining [panel scenarios](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification).
3. Record observations by build in [Work History](docs/WORK_HISTORY.md). Keep unobserved states,
   controlled recovery and night mode open until demonstrated. Close when all PROD-012 journeys pass.

## Current work queue

Follow the selected row into the source. Look up `Q-*` in [Open Questions](docs/OPEN_QUESTIONS.md),
`DEC-*` in [Decisions](docs/DECISIONS.md) and test IDs in [acceptance](docs/SRS.md#15-verification-and-acceptance).
Reuse applicable evidence.

| Task | Next action or blocker |
|---|---|
| FINAL-DISPLAY-UI-01 | Finish [panel acceptance](#final-display-ui-01) and settle layout and visual states (Q-UI-001, Q-UI-003). |
| WEB-CAPTIVE-SCOPE | The owner's forwarding path reached a LAN test listener with a public IPv4 peer. After deployment, verify forwarded Web access and captive navigation on the station. [Evidence](docs/WORK_HISTORY.md#captive-redirect-on-the-lan-listener) |
| RGB-SPATIAL-01 | DIY counts are fixed by DEC-228. When a strip and diffuser are available, prototype the [symmetric effects](docs/ROADMAP.md#rgb-spatial-01) and verify transport timing. |
| RGB-CONNECTION-01 | Verify the [shared reminder](docs/WORK_HISTORY.md#shared-connection-reminder) during controlled Wi-Fi, MQTT and weather outages and recovery when available. |
| WEATHER-CONFORMANCE-01 | Verify fresh Open-Meteo data and same-provider outage recovery on target. Check cancellation timing gaps against [TEST-007 evidence](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance). |
| DISPLAY-SETTINGS | Agree brightness ranges, defaults, scheduling and optional modes (Q-UI-006). Implement approved Web settings and panel behavior under [UI-024, UI-041](docs/SRS.md#8-local-user-interface). |
| Q-CFG-002 | Reconcile the enabled [settings registry](docs/SRS.md#91-configuration) with shipped defaults, limits, visibility and application rules. Settle remaining gaps. |
| INVENTORY-UI | Clarify whether rescan needs panel access. Reconcile [UI-021, UI-041](docs/SRS.md#8-local-user-interface) with conflicting [Web and panel ownership](docs/ARCHITECTURE.md#current-endpoint-and-deferred-boundaries) before changing controls. |
| Q-MAINT-001 | Decide whether any further family operations belong on the [allowlist](docs/SRS.md#103-calibration-and-maintenance). Preserve MAINT-011/012. |
| Q-HW-002 | Verify LVGL buffers, DMA, assets and renderer [placement](docs/ARCHITECTURE.md#memory-placement) against NFR-017 and final memory limits. |
| Q-NFR-006 | Test a stalled station task with HTTP responding. Set blocking and watchdog limits using [touch recovery evidence](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up). |
| SD-STARTUP-01 | Await a healthy card. Repeat the [cold start](docs/WORK_HISTORY.md#dec-219-simplification) and check LCD and touch. |
| Q-HW-015 | Measure healthy peak and startup load. Select default-off module protection and verify [HW-029](docs/SRS.md#53-presentation-hardware-usb-and-indicators) isolation on the carrier (TEST-029). |
| RTC-DS3231-01 | Await the module. Inspect, integrate and verify the [RTC](docs/HARDWARE_POC.md#accepted-rtc-contract-pending-hardware-arrival) with touch (Q-HW-014, TEST-027). |
| REQ-I2C-01 | Set pull-ups, endpoint timing and software recovery on [populated buses](docs/HARDWARE_POC.md#i2c-controller-allocation) (Q-HW-005, Q-HW-008, TEST-004). |
| ASSEMBLY | Record final identities, cold starts, publication deadlines, compensation and recovery ([TEST-018/021/025](docs/SRS.md#15-verification-and-acceptance)). |
| THERMAL | With final enclosure and panel, compare airflow and heating at display off and maximum brightness ([TEST-023](docs/SRS.md#15-verification-and-acceptance)). |
| Q-SEC-003 | P0 release blocker. Agree key block and owner provisioning procedure. Verify protected storage under [SEC-003/007](docs/SRS.md#12-security-and-privacy). Never automate eFuse writes. |
| CONNECTED | Close remaining network, Web, persistence and recovery evidence gaps on the release profile ([TEST-005–007, TEST-022](docs/SRS.md#15-verification-and-acceptance), SEC-007). |
| FINAL-ASSEMBLY-72H-01 | Duration is open despite the ID. Agree the workload and duration (Q-NFR-011). Record RTC drift and [NFR-016 reserves](docs/SRS.md#14-non-functional-requirements) with two Web clients, MQTT and WeatherAPI TLS (TEST-020). |
| RELEASE | Close applicable P0 questions, map requirements to implementation and evidence, record waivers and owner sign-off ([§16](docs/SRS.md#16-release-baseline-and-traceability), TEST-024). |
| DEC-180 | Review dependencies when [due or triggered](docs/audits/README.md#dependency-review-checkpoint). |
| PUBLICATION | Review provider terms, retention and notices under [WTHR-012](docs/SRS.md#113-mqtt-and-external-weather). |

## Phase plan

Phases 0–4 and 6 are complete. Phase 5 awaits final I2C verification. Phase 8 needs the
final assembly and release decisions. Deferred candidates such as Q-REF-001 stay in the
[Roadmap](docs/ROADMAP.md).

## Task packet template

Expand the active task under [Resume here](#resume-here).

1. **Scope.** Give the task ID, goal, applicable requirements and what stays out of scope.
2. **Affected files.** List the files and contracts the task touches.
3. **Dependencies.** Identify prerequisites, component dependencies and blockers. Include component
   choices and resource bounds where relevant.
4. **Steps and acceptance.** List the steps and how to verify the result. Mark the last confirmed
   step and the next action.

On pause, retain unfinished steps. On completion, replace the task with one [checkpoint](#resume-here).
Update [Status](STATUS.md) in both cases under the [recording rules](docs/README.md#recording-rules).
