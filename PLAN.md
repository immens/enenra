# Delivery plan

Last updated: 2026-12-31

## Resume here

[New features are on hold](docs/DECISIONS.md#station-scope-dec-251). Continue acceptance
tests and fix reliability and usability issues.

Continue the [remaining panel journeys](#final-display-ui-01) at the next
provisioning session. Test RGB visibility when the diffuser is available.

### DISPLAY-SETTINGS

[Schedule and light recovery](docs/WORK_HISTORY.md#brightness-schedule-and-light-recovery)
passed the target trial. With the intended diffuser, identify each RGB room state
in darkness from 3 and 5 m without reading the LCD. Rate steady light and reminder
pulses separately, including the [red channel during the fade](docs/WORK_HISTORY.md#mqtt-broker-stop-and-restart)
(TEST-026, Q-UI-006).

### FINAL-DISPLAY-UI-01

Continue TEST-026 with the [slot empty](docs/WORK_HISTORY.md#dec-219-simplification).
The [night check](docs/WORK_HISTORY.md#night-panel-readability) covered both lines.
The [fault trial](docs/WORK_HISTORY.md#panel-fault-and-recovery-trial)
covered concurrent warnings and return to live data. The [storage retry](docs/WORK_HISTORY.md#panel-storage-retry)
and [local Wi-Fi recovery](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery)
passed on the panel. [AP setup and captive navigation](docs/WORK_HISTORY.md#local-password-recovery-on-the-captive-ap)
passed with a phone. Check Wi-Fi credential submission and AP-to-LAN handover
during the next planned provisioning session.
Close when all PROD-012 journeys pass.

## Current work queue

[Open Questions](docs/OPEN_QUESTIONS.md) · [Decisions](docs/DECISIONS.md) · [Acceptance](docs/SRS.md#15-verification-and-acceptance)

| Task | Next action or blocker |
|---|---|
| DISPLAY-SETTINGS | [Night visibility and comfort](#display-settings) await the intended diffuser (Q-UI-006). |
| WEATHER-CONFORMANCE-01 | Defer the target trial until Open-Meteo is reachable. Verify fresh data and same-provider outage recovery, then review cancellation timing against [TEST-007 evidence](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance). |
| FINAL-DISPLAY-UI-01 | Finish [panel acceptance](#final-display-ui-01) and settle layout and visual states (Q-UI-001, Q-UI-003). |
| RGB-CONNECTION-01 | [MQTT reminder observed](docs/WORK_HISTORY.md#mqtt-broker-stop-and-restart). Verify the [shared reminder](docs/WORK_HISTORY.md#shared-connection-reminder) during controlled Wi-Fi and weather outages and recovery when available. |
| SD-STARTUP-01 | Await a healthy card. Repeat the [cold start](docs/WORK_HISTORY.md#dec-219-simplification) and check LCD and touch. |
| PCB | Identify who can make and assemble the board and which parts they can source. The [carrier design](docs/HARDWARE_POC.md#verified-carrier-constraints) depends on these choices and determines the enclosure layout. |
| Q-HW-015 | Measure healthy peak and startup load. Select [default-off module protection](docs/OPEN_QUESTIONS.md#p1--аппаратные-параметры-реализации) and verify [HW-029](docs/SRS.md#53-presentation-hardware-usb-and-indicators) isolation on the carrier (TEST-029). |
| REQ-I2C-01 | Verify 3.3 V pull-ups and endpoint timing (Q-HW-005) and software recovery without per-sensor power switching (Q-HW-008) on [populated buses](docs/HARDWARE_POC.md#i2c-controller-allocation) (TEST-004). |
| ASSEMBLY | Record final identities, cold starts, publication deadlines, compensation and recovery ([TEST-018/021/025](docs/SRS.md#15-verification-and-acceptance)). |
| THERMAL | With final enclosure and panel, compare airflow and heating at display off and maximum brightness ([TEST-023](docs/SRS.md#15-verification-and-acceptance)). |
| Q-SEC-003 | P0 release blocker. Agree [key block and owner procedure](docs/OPEN_QUESTIONS.md#p0--connected-security-и-bootstrap). Verify protected storage under [SEC-003/007](docs/SRS.md#12-security-and-privacy). Never automate eFuse writes. |
| CONNECTED | [Concurrent reads during a weather refresh](docs/WORK_HISTORY.md#lan-discovery-and-concurrent-reads) and [competing settings writes](docs/WORK_HISTORY.md#settings-writes-with-six-web-connections) passed separately. Check feedback when another client replaces the result. Verify peak overlap and [password recovery](docs/WORK_HISTORY.md#local-password-recovery-on-the-captive-ap) on a disposable profile under concurrent Web load (NET-008, NFR-016). Close [TEST-005–007](docs/SRS.md#15-verification-and-acceptance) and SEC-007 gaps. |
| FINAL-ASSEMBLY-72H-01 | Agree [duration and load](docs/OPEN_QUESTIONS.md#p1--надёжность-и-приёмка) (Q-NFR-011). Record [NFR-016 evidence](docs/SRS.md#14-non-functional-requirements). Repeat the run with two Web clients, MQTT and WeatherAPI TLS for comparison. Review [monitor evidence](CONTRIBUTING.md#build-and-monitor-comparisons) for TEST-020. |
| RELEASE | Complete the [evidence matrix](docs/RELEASE_EVIDENCE.md) for the selected assembly and release build. Close applicable P0 questions, repeat the [clean builds and resource report](docs/RELEASE_EVIDENCE.md#clean-build-resources) for that revision and record exceptions and owner sign-off ([§16](docs/SRS.md#16-release-baseline-and-traceability), TEST-024). |
| DEC-180 | Check captive mDNS at the next provisioning session. Continue [scheduled reviews](docs/audits/README.md#dependency-review-checkpoint). |
| README | Retry the dynamic ESP-IDF badge after Shields.io timeouts. Check the version from the [manifest](firmware/main/idf_component.yml) against `./tools/idf.sh --pinned-version` in GitHub's rendered README. Add a release badge after the first firmware release. |

## Platform reviews

These reviews do not block release or authorize implementation.

- **Compensation.** During ASSEMBLY, check how often [SGP41 uses defaults despite a valid
  backup](docs/WORK_HISTORY.md#sgp41-compensation-with-a-valid-backup) and whether it affects
  the indices. Compare alternatives only if the effect matters. Keep source selection
  in the aggregator and preserve provenance.
- **Driver integration.** With the next [sensor driver](docs/DRIVER_INTEGRATION.md), compare
  registration, profile and source preference edits with the changes that introduced
  [BMP58x](docs/DECISIONS.md#bmp58x-barometer-dec-204).
  Look for repeated declarations that can drift. Try removing duplication before
  considering code generation.

Revisit [platform extensions](docs/ROADMAP.md#platform-extension-questions) when a build needs them.
