# Delivery plan

Last updated: 2026-11-25

MQTT waits for valid UTC. [Verification](docs/audits/REMEDIATION_PLAN_2026-11-25.md#mqtt-clock-prerequisite). Audit item 2 moves to GUI development.
[Web API verification](docs/audits/WEB_API_AUDIT_2026-11-25.md) covers the deployed diagnostics, command and Settings slices.
Target operations require an explicit owner command.

See `docs/SRS.md` for requirements and `docs/archive/` for completed work.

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
| AUDIT-RELIABILITY-02 | P1 | `target smoke passed` | [Reliability verification](docs/audits/RELIABILITY_FOLLOWUP_2026-11-25.md) |
| WEB-API-FINAL-01 | P1 Web API | `target verified` | [Receipts and contention](docs/audits/WEB_API_AUDIT_2026-11-25.md#settings-receipts-and-target-contention) |
| WEB-DIAGNOSTICS-LIVE-01 | P1 Web | `target verified` | [Live overview and detail reload](docs/audits/WEB_API_AUDIT_2026-11-25.md#live-diagnostics-overview) |
| BMP58X-01 | P1 sensors | `target smoke passed` | BMP58x enrolled at 0x47, canonical pressure active, SCD30 compensation applied |
| DISPLAY-FIXED-PAGES-01 | P1 local UI | `queued: layout` | Fixed screens, direct transitions and reachable overflow (`UI-023`/`040`, `DEC-202`) |
| DISPLAY-BUFFER-SIZE-01 | P1 local UI | `measured` | PSRAM 20→48 rows: FPS 8→11, render 89→66 ms; strongest tested candidate |
| DISPLAY-INTERNAL-BUFFERS-01 | P1 local UI | `measured` | Internal vs PSRAM: median 9 vs 8 FPS, render 85.5 vs 89 ms; no large acceleration |
| DISPLAY-CPU-COMPARISON-01 | P1 local UI | `measured` | CPU 160→240 MHz: 7–8→8–9 FPS, render ~105→90 ms |
| DISPLAY-SCROLL-PERFORMANCE-01 | P1 local UI | `measured` | Native baseline: 7–8 FPS, median render/flush 104/11 ms |
| DISPLAY-NAVIGATION-POLISH-01 | P1 local UI | `slide owner-verified` | Slide works; vertical scrolling nearly unchanged, tracked by the performance slice |
| DISPLAY-LIVE-PAGES-01 | P1 local UI | `deployed; owner verified` | Real data/transitions work; seven devices operational, zero errors, weather HTTP 200 |
| SERVICE-FAILURE-DIAGNOSTICS-01 | P1 fault visibility | `deployed; recovery pending` | MQTT outage and weather TLS evidence verified on ordinary image; live broker recovery remains pending |
| WEATHER-CONFORMANCE-01 | P1 weather acceptance | `target partial` | Provider-switch recovery verified. Open-Meteo success awaits reachability. Same-provider outage recovery remains pending |
| DEPENDENCY-MDNS-PATCH-01 | P1 network hardening | `STA/reconnect verified; AP pending` | Multicast A and Web recovered on the same boot. Verify captive AP on an unconfigured target or after local recovery is available |
| DEPENDENCY-SDK-SECURITY-01 | P1 SDK follow-up | `deferred: tagged release` | Verify Wi-Fi and hardware AES-GCM fixes in a released SDK before adopting it |
| RUNTIME-FAULTS-01 | P1 runtime correctness | `target partial; weather externally blocked` | BME280, Web history, and SCD30 passed the bounded target smoke test; weather failure handling passed but success awaits provider reachability |
| FINAL-DISPLAY-BRINGUP-01 | P1 hardware/UI gate | `verified: hardware; UI deferred` | LCD, touch, and read-only microSD pass; final rendering/runtime/resources remain future work |
| FINAL-DISPLAY-UI-01 | P1 local UI | `paused: physical review` | Validate portrait summary readability, touch, states, and sustained resources |
| AUDIT-EVIDENCE-HYGIENE-01 | P3 publication gate | `queued: before sharing` | Sanitize imported environment identifiers/local paths in publication copies |
| RTC-DS3231-01 | Hardware gate | `blocked: hardware` | Bring up DS3231-family RTC without making monitoring depend on it |
| REQ-I2C-01 | Hardware gate | `blocked: final populated buses` | Final electrical, timing and recovery contract for both buses |
| FINAL-ASSEMBLY-72H-01 | Acceptance gate | `blocked: final assembly` | Mandatory uninterrupted run on the exact completed hardware profile |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

The [audit disposition](docs/audits/AUDIT_TRIAGE_2026-09-05.md) owns prior finding-to-task mapping.
Release protections remain required under `SEC-003`/`Q-SEC-003`; review does not authorize blanket upgrades.

At task selection, consult the [dependency checkpoint](docs/audits/README.md); `DEC-180` schedules routine review
and small update batches without network-dependent normal builds. The completed
[25-hour soak](docs/archive/CURRENT_HARDWARE_SOAK_25H_2026-09-04.md) remains baseline evidence, not a fault-bound proof.

## Current task transition

### DISPLAY-FIXED-PAGES-01

Next layout slice: use Devices as the first overflow case. Mock up list/detail navigation at 320x480
and check required content remains reachable with a full inventory. Apply the accepted layout to the
remaining screens. Check optional element motion on hardware (`TEST-026`). Exact layout is `Q-UI-001`.
Main artwork remains deferred. Buffer and CPU defaults are separate (`Q-HW-002`).

### FINAL-DISPLAY-UI-01 — paused packet

- Physical review remains paused with display defects unchanged. Resume using `DEC-184`/`DEC-185`, the
  [paused packet archive](docs/archive/PAUSED_TASK_PACKETS_2026-09-16.md), and `Q-UI-001`/`003`/`006`.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Task packet template

When activating a slice, replace its queue state and add one bounded packet with:

- ID, scope/non-goals, SRS IDs, dependencies and blocking questions.
- Exact source/component assessment with `use`/`adapt`/`reject` before infrastructure code.
- MCU cost estimate, ownership and affected contracts/files.
- Observable acceptance, focused checks and required handoff gate.
- Outcome, unresolved risks, evidence and exact next action; archive on completion.
