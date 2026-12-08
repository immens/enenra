# Delivery plan

Last updated: 2026-12-09

## Phase plan

| Phase | Status | Outcome or gate |
|---|---|---|
| 0. Requirements baseline | `complete` | Foundational scope, controller, implementation policy, and initial decisions recorded |
| 1. Repository/toolchain | `complete` | Pinned ESP-IDF scaffold and reproducible build/test workflow |
| 2. Sensor confidence | `complete` | SCD41 identity and CRC-checked hardware path |
| 3. Walking skeleton | `complete` | Sensor-to-canonical-to-evaluator vertical slice |
| 4. Core contracts | `complete` | Fixed-capacity driver, data, aggregation, evaluation, and input seams |
| 5. Final common I2C contract | `blocked` | Requires accepted `Q-HW-005`/`Q-HW-008` electrical, timing, and recovery package |
| 6. Maintained sensors | `complete` | SCD41, SCD30, SHT4x, BME280, SGP30, SGP41, and SPS30 integrated and observed |
| 7. Settings/presentation/connected foundation | `in_progress` | Connected foundation and local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Priority | Status | Outcome |
|---|---|---|---|
| SD-STARTUP-01 | Hardware | `physical verification` | Repeat the [empty-slot cold start](docs/WORK_HISTORY.md#dec-219-simplification) with a healthy card. Check LCD and touch. Keep [media and power checks](docs/HARDWARE_POC.md) separate. |
| FINAL-DISPLAY-UI-01 | P1 local UI | `physical acceptance pending` | Run `TEST-026` on the selected panel, including commissioning, touch, readability, overflow and effects after the SDK update. |
| WEATHER-CONFORMANCE-01 | P1 weather | `target partial` | Verify Open-Meteo against a reachable endpoint and same-provider outage recovery. [Evidence](docs/WORK_HISTORY.md#follow-up-audit-of-untouched-subsystems) |
| RTC-DS3231-01 | Hardware gate | `blocked: hardware` | Verify the accepted DS3231-family contract under `Q-HW-014` and `TEST-027`. |
| REQ-I2C-01 | Hardware gate | `blocked: final populated buses` | Resolve `Q-HW-005` and `Q-HW-008` and record the `TEST-004` electrical, timing and recovery evidence. |
| FINAL-ASSEMBLY-72H-01 | Sustained operation | `duration under review` | Use bench observations to resolve `Q-NFR-011`. Record the tested assembly, workload and duration under `TEST-020`. |
| AUDIT-EVIDENCE-HYGIENE-01 | Publication gate | `queued: before sharing` | Sanitize publication copies of imported evidence. |

Find completed slices in [Work History](docs/WORK_HISTORY.md) and the [archive](docs/archive/README.md).
Release also requires resolving the applicable [open questions](docs/OPEN_QUESTIONS.md), including
`Q-HW-015` and `Q-SEC-003`. The [dependency checkpoint](docs/audits/README.md)
tracks the next scheduled review.

## Task packet template

For multi-step work, record the goal, applicable requirements, blockers and how to verify the result.
Note resource bounds and component choices when relevant. Keep the last confirmed step and the next
action current. On completion, move useful evidence to its owner and remove the packet.
