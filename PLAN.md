# Delivery plan

Last updated: 2026-12-20

## Resume here

Continue [panel acceptance](#final-display-ui-01) when Status shows a dominant cause at night.

### Network follow-up

Lower priority (NET-005): check whether a late SNTP DNS reply can select an obsolete
server after switching profiles.

### PUBLICATION

Publication is on hold. When it resumes, review WeatherAPI notices and Yandex branding and retention under
[DEC-195](docs/DECISIONS.md#selectable-weather-providers-and-normalized-contract-dec-195).
Binary releases and [OTA](docs/ROADMAP.md#ota-release-proposal) are deferred.

### DISPLAY-SETTINGS

[Schedule and light recovery](docs/WORK_HISTORY.md#brightness-schedule-and-light-recovery)
passed the target trial. With the intended diffuser, identify each RGB room state
in darkness from 3 and 5 m without reading the LCD. Rate steady light and reminder
pulses separately (TEST-026, Q-UI-006).

### FINAL-DISPLAY-UI-01

Resume TEST-026 with the [slot empty](docs/WORK_HISTORY.md#dec-219-simplification).
Complete the [night check](docs/WORK_HISTORY.md#night-panel-readability) at minimum LCD
brightness. At 1.5 m check whether both the assessment and its cause are legible at
a glance when the second line is present. The [fault trial](docs/WORK_HISTORY.md#panel-fault-and-recovery-trial)
covered concurrent warnings and return to live data. The [storage retry](docs/WORK_HISTORY.md#panel-storage-retry)
and [local Wi-Fi recovery](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery)
passed on the panel. Check provisioning and handover during the next planned AP session.
Close when all PROD-012 journeys pass.

## Current work queue

[Open Questions](docs/OPEN_QUESTIONS.md) · [Decisions](docs/DECISIONS.md) · [Acceptance](docs/SRS.md#15-verification-and-acceptance)

| Task | Next action or blocker |
|---|---|
| DISPLAY-SETTINGS | [Night visibility and comfort](#display-settings) await the intended diffuser (Q-UI-006). |
| WEATHER-CONFORMANCE-01 | Verify fresh Open-Meteo data and same-provider outage recovery on target. Check cancellation timing gaps against [TEST-007 evidence](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance). |
| INVENTORY-TARGET | When ready, test a physical change, acceptance and restart under [DISC-019](docs/ARCHITECTURE.md#controlled-rescan-and-physical-reset-flow). Include interrupted storage in TEST-022. |
| LOCAL-RECOVERY | [Hold and cancellation](docs/WORK_HISTORY.md#device-password-cancellation) passed on the panel. With owner approval on a disposable profile, verify confirmed removal and the warning under load, then check settings and inventory after restart (SEC-009, TEST-006). |
| FINAL-DISPLAY-UI-01 | Finish [panel acceptance](#final-display-ui-01) and settle layout and visual states (Q-UI-001, Q-UI-003). |
| WEB-CAPTIVE-SCOPE | [Forwarded access confirmed](docs/WORK_HISTORY.md#shared-web-reading-rows). Verify captive navigation at the next AP session. |
| RGB-SPATIAL-01 | DIY counts are fixed by DEC-228. When a strip and diffuser are available, prototype the [symmetric effects](docs/ROADMAP.md#rgb-spatial-01) and verify transport timing. |
| RGB-CONNECTION-01 | Verify the [shared reminder](docs/WORK_HISTORY.md#shared-connection-reminder) during controlled Wi-Fi, MQTT and weather outages and recovery when available. |
| Q-CFG-002 | Compare the [settings registry](docs/SRS.md#91-configuration) with shipped defaults, limits, visibility and application rules. Flag [product choices](docs/OPEN_QUESTIONS.md#p1--конфигурация-и-хранение). |
| INVENTORY-UI | Agree [panel or Web ownership](docs/OPEN_QUESTIONS.md#p1--локальный-ui) before changing rescan controls. |
| Q-MAINT-001 | Settle [SPS30 FAN recovery and further commands](docs/OPEN_QUESTIONS.md#p1--maintenance-and-local-recovery-controls). |
| Q-HW-002 | [Panel placement verified](docs/WORK_HISTORY.md#panel-memory-and-spi-staging). During CONNECTED, exercise page changes at peak load and verify that the internal heap can still supply a contiguous 12,800-byte DMA payload plus allocator overhead. Check GUI stack and LVGL pool headroom across pages. |
| Q-NFR-006 | Test a stalled station task with HTTP responding. Set blocking and watchdog limits using [touch recovery evidence](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up). |
| SD-STARTUP-01 | Await a healthy card. Repeat the [cold start](docs/WORK_HISTORY.md#dec-219-simplification) and check LCD and touch. |
| PCB | Identify who can make and assemble the board and which parts they can source. The [carrier design](docs/HARDWARE_POC.md#verified-carrier-constraints) depends on these choices and determines the enclosure layout. |
| Q-HW-015 | Measure healthy peak and startup load. Select [default-off module protection](docs/OPEN_QUESTIONS.md#p1--аппаратные-параметры-реализации) and verify [HW-029](docs/SRS.md#53-presentation-hardware-usb-and-indicators) isolation on the carrier (TEST-029). |
| REQ-I2C-01 | Verify 3.3 V pull-ups and endpoint timing (Q-HW-005) and software recovery without per-sensor power switching (Q-HW-008) on [populated buses](docs/HARDWARE_POC.md#i2c-controller-allocation) (TEST-004). |
| ASSEMBLY | Record final identities, cold starts, publication deadlines, compensation and recovery ([TEST-018/021/025](docs/SRS.md#15-verification-and-acceptance)). |
| THERMAL | With final enclosure and panel, compare airflow and heating at display off and maximum brightness ([TEST-023](docs/SRS.md#15-verification-and-acceptance)). |
| Q-SEC-003 | P0 release blocker. Agree [key block and owner procedure](docs/OPEN_QUESTIONS.md#p0--connected-security-и-bootstrap). Verify protected storage under [SEC-003/007](docs/SRS.md#12-security-and-privacy). Never automate eFuse writes. |
| CONNECTED | [Resource cards and monitor capture](docs/WORK_HISTORY.md#panel-navigation-icons) passed a short check. Exercise six open HTTP connections (NET-008) at supported service concurrency, including recovery. Close [TEST-005–007, TEST-022](docs/SRS.md#15-verification-and-acceptance) and SEC-007 gaps. |
| FINAL-ASSEMBLY-72H-01 | Agree [duration and load](docs/OPEN_QUESTIONS.md#p1--надёжность-и-приёмка) (Q-NFR-011). Record [NFR-016 evidence](docs/SRS.md#14-non-functional-requirements). Repeat the run with two Web clients, MQTT and WeatherAPI TLS for comparison. Review [monitor evidence](CONTRIBUTING.md#build-and-monitor-comparisons) for TEST-020. |
| RELEASE | Close applicable P0 questions, map requirements to implementation and evidence, record waivers and owner sign-off ([§16](docs/SRS.md#16-release-baseline-and-traceability), TEST-024). |
| DEC-180 | Repeat [target checks and scheduled reviews](docs/audits/README.md#dependency-review-checkpoint), including bundled Tailwind helpers. |
| PUBLICATION | [On hold](#publication). Provider review remains open under [WTHR-012](docs/SRS.md#113-mqtt-and-external-weather). |

## Phase plan

Phases 0–4 and 6 are complete. Phase 5 awaits final I2C verification. Phase 8 needs the
final assembly and release decisions. Deferred candidates such as Q-REF-001 stay in the
[Roadmap](docs/ROADMAP.md).

## Task packet template

For routine work, state the goal and how to verify it. For complex, risky or extended work,
expand the task under [Resume here](#resume-here) with constraints, affected components,
remaining steps and evidence. Follow the [recording rules](docs/README.md#recording-rules).
