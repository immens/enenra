# Delivery plan

Last updated: 2026-12-09

## Resume here

Phase 7. The [shared firmware changes](docs/WORK_HISTORY.md#shared-firmware-code) are deployed
and verified. No firmware update is pending. See [Status](STATUS.md) for the tested configuration.

1. Continue `FINAL-DISPLAY-UI-01` on the existing panel. Start with readability, swipes and the
   carousel position indicator. These checks can proceed with the microSD slot empty.
2. Record the remaining [panel checks](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification)
   separately, including setup through the access point and recovery when storage is unavailable.
3. When a working card is available, repeat the cold start under `SD-STARTUP-01`.

## Phase plan

| Phase | Status | Outcome or gate |
|---|---|---|
| 0. Requirements baseline | `complete` | Foundational scope, controller, implementation policy, and initial decisions recorded |
| 1. Repository/toolchain | `complete` | Pinned ESP-IDF scaffold and reproducible build/test workflow |
| 2. Sensor confidence | `complete` | SCD41 identity and CRC-checked hardware path |
| 3. Walking skeleton | `complete` | Sensor-to-canonical-to-evaluator vertical slice |
| 4. Core contracts | `complete` | Fixed-capacity driver, data, aggregation, evaluation, and input seams |
| 5. Final common I2C contract | `blocked` | Requires accepted `Q-HW-005`/`Q-HW-008` electrical, timing, and recovery package |
| 6. Maintained sensors | `complete` | Driver integration complete. The [current bench](STATUS.md#latest-target-evidence) exercises a subset of supported devices. |
| 7. Settings/presentation/connected foundation | `in_progress` | Physical display acceptance, weather recovery and reliability evidence remain open. |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Priority | Status | Outcome |
|---|---|---|---|
| FINAL-DISPLAY-UI-01 | P1 local UI | `physical acceptance pending` | Complete [TEST-026](docs/SRS.md#15-verification-and-acceptance) on the panel. Cover viewing at 1.5 m, touch, day/night modes, faults, overflow and motion. |
| WEATHER-CONFORMANCE-01 | P1 weather | `target partial` | Obtain fresh Open-Meteo data on the station and demonstrate recovery after an outage without switching providers. [Prior target results](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance) |
| SD-STARTUP-01 | Hardware | `waiting for card` | [Empty-slot cold start passed](docs/WORK_HISTORY.md#dec-219-simplification). Repeat with a healthy card. Check LCD and touch. Keep [media and power checks](docs/HARDWARE_POC.md) separate. |
| Q-NFR-006 | Reliability | `limits open` | Evaluate delayed touch reads and a stalled station task while HTTP still responds. Use the results to set blocking and watchdog limits. [Review](docs/WORK_HISTORY.md#reliability-requirements) |
| RTC-DS3231-01 | Hardware gate | `blocked: hardware` | Verify the accepted DS3231-family contract under `Q-HW-014` and `TEST-027`. |
| REQ-I2C-01 | Hardware gate | `blocked: final populated buses` | Resolve `Q-HW-005` and `Q-HW-008` and record the `TEST-004` electrical, timing and recovery evidence. |
| FINAL-ASSEMBLY-72H-01 | Sustained operation | `duration under review` | Resolve `Q-NFR-011` using recovery times, publication gaps and resource trends. The legacy ID does not set the duration. Record the final assembly, workload and run under `TEST-020`. |
| AUDIT-EVIDENCE-HYGIENE-01 | Publication gate | `queued: before sharing` | Sanitize publication copies of imported evidence. |

Find completed slices in [Work History](docs/WORK_HISTORY.md) and the [archive](docs/archive/README.md).
Release also requires resolving the applicable [open questions](docs/OPEN_QUESTIONS.md), including
`Q-HW-015` and `Q-SEC-003`. The [dependency checkpoint](docs/audits/README.md)
tracks the next scheduled review.

## Task packet template

For each substantive task, record the following.

1. **Scope.** Give the task ID, goal, applicable requirements and what stays out of scope.
2. **Affected files.** List the files and contracts the task touches.
3. **Dependencies.** Identify prerequisites, component dependencies and blockers. Include component
   choices and resource bounds where relevant.
4. **Steps and acceptance.** List the steps and how to verify the result. Mark the last confirmed
   step and the next action.

On completion, move evidence to its owner and replace the finished packet with a short
[checkpoint](#resume-here). On pause, keep unfinished steps visible. Update [Status](STATUS.md)
in both cases.
