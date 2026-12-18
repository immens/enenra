# Delivery plan

Last updated: 2026-12-19

## Resume here

Continue [display trials](#display-settings) with schedule boundaries and ambient sensor recovery.

### WEATHER-CONFORMANCE-01

The [instrumented startup](docs/WORK_HISTORY.md#weather-startup-evidence) succeeded on the
first attempt. On recurrence of [HTTP 200 timeouts](docs/WORK_HISTORY.md#inventory-write-uncertainty),
capture [the first three results](docs/WEB_API.md#external-weather-representation) and
`/api/diagnostics/platform` before reboot or provider changes. Compare byte progress,
poll gaps and stack with success under WTHR-008/013, NFR-009 and TEST-007.
Keep the 15 s deadline and existing retry policy.

### UI-REVIEW

All 14 [findings](docs/audits/UI_REVIEW_2026-12-16.md) closed. [Bench verification](docs/WORK_HISTORY.md#web-and-panel-audit-follow-up) and [owner checks](docs/WORK_HISTORY.md#panel-status-line) recorded.

### PUBLICATION

Review WeatherAPI notices and Yandex branding and retention under
[DEC-195](docs/DECISIONS.md#selectable-weather-providers-and-normalized-contract-dec-195).
Binary releases and [OTA](docs/ROADMAP.md#ota-release-proposal) are deferred.

### DISPLAY-SETTINGS

Continue [DEC-237 trials](docs/WORK_HISTORY.md#fixed-and-automatic-brightness-endpoints).

1. Verify the local schedule across midnight and the [Havana exception](docs/WORK_HISTORY.md#external-audit-corrections), missing and restored
   sensor data and absence of writes on automatic transitions.
2. Check minimum LCD readability and room-state recognition and comfort at 3 and 5 m with
   the intended diffuser (TEST-026, Q-UI-006). Tune the RGB mapping if needed.

### FINAL-DISPLAY-UI-01

Resume TEST-026 with the [slot empty](docs/WORK_HISTORY.md#dec-219-simplification).
Reading distances and Back passed before the [heading update](docs/WORK_HISTORY.md#panel-assessment-hierarchy).
Confirm the revised assessment and cause at 1.5 m. At 50 cm check the
[network and fault icons](docs/WORK_HISTORY.md#independent-panel-status-icons),
the swipe to Devices and paging. Record remaining
[panel scenarios](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification)
by build, including controlled recovery and night mode. Close when all PROD-012 journeys pass.

## Current work queue

[Open Questions](docs/OPEN_QUESTIONS.md) · [Decisions](docs/DECISIONS.md) · [Acceptance](docs/SRS.md#15-verification-and-acceptance)

| Task | Next action or blocker |
|---|---|
| DISPLAY-SETTINGS | Continue [display trials](#display-settings) and resolve Q-UI-006. |
| WEATHER-CONFORMANCE-01 | Investigate [startup retries](#resume-here). Verify fresh Open-Meteo data and same-provider outage recovery on target. Check cancellation timing gaps against [TEST-007 evidence](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance). |
| INVENTORY-TARGET | When ready, test a physical change, acceptance and restart under [DISC-019](docs/ARCHITECTURE.md#controlled-rescan-and-physical-reset-flow). Include interrupted storage in TEST-022. |
| LOCAL-RECOVERY | On a disposable test profile with owner approval, verify SEC-009 hold, cancellation, confirmation and warning under load, then confirm settings and inventory survive restart (TEST-006). |
| FINAL-DISPLAY-UI-01 | Finish [panel acceptance](#final-display-ui-01) and settle layout and visual states (Q-UI-001, Q-UI-003). |
| WEB-CAPTIVE-SCOPE | [Forwarded access confirmed](docs/WORK_HISTORY.md#shared-web-reading-rows). Verify captive navigation at the next AP session. |
| RGB-SPATIAL-01 | DIY counts are fixed by DEC-228. When a strip and diffuser are available, prototype the [symmetric effects](docs/ROADMAP.md#rgb-spatial-01) and verify transport timing. |
| RGB-CONNECTION-01 | Verify the [shared reminder](docs/WORK_HISTORY.md#shared-connection-reminder) during controlled Wi-Fi, MQTT and weather outages and recovery when available. |
| Q-CFG-002 | Reconcile the enabled [settings registry](docs/SRS.md#91-configuration) with shipped defaults, limits, visibility and application rules. Settle remaining gaps. |
| INVENTORY-UI | Clarify whether rescan needs panel access. Reconcile [UI-021, UI-041](docs/SRS.md#8-local-user-interface) with conflicting [Web and panel ownership](docs/ARCHITECTURE.md#current-endpoint-and-deferred-boundaries) before changing controls. |
| Q-MAINT-001 | Settle [SPS30 FAN recovery and further commands](docs/OPEN_QUESTIONS.md#p1--maintenance-and-local-recovery-controls). |
| Q-HW-002 | Verify LVGL buffers, DMA, assets and renderer [placement](docs/ARCHITECTURE.md#memory-placement) against NFR-017 and final memory limits. |
| Q-NFR-006 | Test a stalled station task with HTTP responding. Set blocking and watchdog limits using [touch recovery evidence](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up). |
| SD-STARTUP-01 | Await a healthy card. Repeat the [cold start](docs/WORK_HISTORY.md#dec-219-simplification) and check LCD and touch. |
| PCB | Identify who can make and assemble the board and which parts they can source. The [carrier design](docs/HARDWARE_POC.md#verified-carrier-constraints) depends on these choices and determines the enclosure layout. |
| Q-HW-015 | Measure healthy peak and startup load. Select default-off module protection and verify [HW-029](docs/SRS.md#53-presentation-hardware-usb-and-indicators) isolation on the carrier (TEST-029). |
| REQ-I2C-01 | Set pull-ups, endpoint timing and software recovery on [populated buses](docs/HARDWARE_POC.md#i2c-controller-allocation) (Q-HW-005, Q-HW-008, TEST-004). |
| ASSEMBLY | Record final identities, cold starts, publication deadlines, compensation and recovery ([TEST-018/021/025](docs/SRS.md#15-verification-and-acceptance)). |
| THERMAL | With final enclosure and panel, compare airflow and heating at display off and maximum brightness ([TEST-023](docs/SRS.md#15-verification-and-acceptance)). |
| Q-SEC-003 | P0 release blocker. Agree key block and owner provisioning procedure. Verify protected storage under [SEC-003/007](docs/SRS.md#12-security-and-privacy). Never automate eFuse writes. |
| CONNECTED | [Resource cards and monitor capture](docs/WORK_HISTORY.md#panel-navigation-icons) passed a short check. Exercise six open HTTP connections (NET-008) at supported service concurrency, including recovery. Close [TEST-005–007, TEST-022](docs/SRS.md#15-verification-and-acceptance) and SEC-007 gaps. |
| FINAL-ASSEMBLY-72H-01 | Duration remains open (Q-NFR-011). Record [NFR-016 evidence](docs/SRS.md#14-non-functional-requirements). Repeat the run with two Web clients, MQTT and WeatherAPI TLS for comparison. Review [monitor evidence](CONTRIBUTING.md#build-and-monitor-comparisons) for TEST-020. |
| RELEASE | Close applicable P0 questions, map requirements to implementation and evidence, record waivers and owner sign-off ([§16](docs/SRS.md#16-release-baseline-and-traceability), TEST-024). |
| DEC-180 | Repeat [target checks and scheduled reviews](docs/audits/README.md#dependency-review-checkpoint), including bundled Tailwind helpers. |
| PUBLICATION | [On hold](#publication). Provider review remains open under [WTHR-012](docs/SRS.md#113-mqtt-and-external-weather). |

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
