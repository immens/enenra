# Delivery plan

Last updated: 2026-12-10

## Resume here

Phase 7. All 13 audit items were checked. The MQTT receipt was already fixed.
The ordinary image passed the full gate and was restored after the touch and memory bench runs.
Evidence is in [Work History](docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up)
and [Status](STATUS.md).

The [coordinate-only weather location](docs/WORK_HISTORY.md#coordinate-only-weather-location)
passed host, build and Chromium checks. After the owner commissioned schema 11, LAN verified
the running image, coordinate-only Weather settings and fresh data. Continue with the audit
follow-up and physical display acceptance below.

## Audit follow-up

Touch fault injection passed. The normal read canceled activation and recovered after SCL was
released. Keep final assembly timing and watchdog evidence under `Q-NFR-006`.

The connected heap sampler saw 65,999 free bytes, 36 above the 25% floor, while Web clients and
MQTT overlapped a WeatherAPI TLS attempt. Use the same workload as one case in the sustained
`TEST-020` run. `NFR-016` acceptance remains open pending connected workload and reserve evidence.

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
| FINAL-DISPLAY-UI-01 | P1 local UI | `physical acceptance pending` | Start with readability, swipes and carousel position with an empty card slot. Complete [TEST-026](docs/SRS.md#15-verification-and-acceptance) and the [panel scenarios](docs/audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#combined-display-verification). |
| WEATHER-CONFORMANCE-01 | P1 weather | `target partial` | Obtain fresh Open-Meteo data on the station and demonstrate recovery after an outage without switching providers. [Prior target results](docs/archive/WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance) |
| SD-STARTUP-01 | Hardware | `waiting for card` | [Empty-slot cold start passed](docs/WORK_HISTORY.md#dec-219-simplification). Repeat with a healthy card. Check LCD and touch. Keep [media and power checks](docs/HARDWARE_POC.md) separate. |
| Q-NFR-006 | Reliability | `limits open` | Use the completed bench touch fault test. Exercise a stalled station task while HTTP still responds, then set final blocking and watchdog limits. [Review](docs/WORK_HISTORY.md#reliability-requirements) |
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
