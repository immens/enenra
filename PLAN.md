# Delivery plan

Last updated: 2026-09-04

Plan status: `CURRENT-HARDWARE-SOAK-36H-01` is in progress on the unchanged running image. The target is
reserved for that observation; `CONNECTED-FAULT-ISOLATION-01` is the next implementation task.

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
| 7. Settings/presentation/connected foundation | `in_progress` | Inventory foundation complete; configuration, diagnostics, network, Web, and final local UI work remain |
| 8. Connected product verification | `blocked` | Requires remaining implementation, resolved release-security choices, and final assembly evidence |

## Current work queue

| ID | Status | Outcome |
|---|---|---|
| CURRENT-HARDWARE-SOAK-36H-01 | `in_progress; owner-operated` | Regression evidence for the current sensor/network assembly without target mutation |
| CONNECTED-FAULT-ISOLATION-01 | `ready; target stage waits for soak` | Bound weather/DNS/HTTP/TLS work and prove network failure cannot delay local monitoring |
| CONNECTED-RUNTIME-ACCEPTANCE-01 | `queued` | Exercise the maintained Web/MQTT/weather/network composition, concurrency, recovery and resource reserves |
| RTC-DS3231-01 | `blocked: hardware` | Bring up and accept the ordered DS3231-family module without making local monitoring depend on it |
| FINAL-DISPLAY-BRINGUP-01 | `blocked: hardware` | Select and validate the final panel/touch runtime, buffers and physical interaction |
| REQ-I2C-01 | `blocked: final populated buses` | Final electrical, timing and recovery contract for both complete I2C buses |
| FINAL-ASSEMBLY-72H-01 | `blocked: final assembly` | Record the mandatory uninterrupted acceptance run on the exact completed hardware profile |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

## Current task transition

### CURRENT-HARDWARE-SOAK-36H-01 — in progress

- Purpose: observe the current physical sensor/network assembly for 36 hours after the recent acquisition,
  recovery, compensation and diagnostics changes. This is useful regression evidence, not the `NFR-011`
  72-hour acceptance run because the final RTC/display/input assembly is not present.
- Evidence: retain reset reason and uninterrupted uptime, boot-lifetime acquisition-error/recovery counts,
  permanent failures, resource low-water marks, scheduler lateness/cycle maxima and final accepted-inventory
  reconciliation. Environmental values may help correlate an incident but are not persistent product history.
- Safety: do not flash, reset, invoke maintenance, rescan/accept inventory or change target network/settings while
  the run is active. An actual fault is evidence; stop early only when continuing would lose evidence or risk hardware.
- Completion: ingest the owner's bounded external capture, separate firmware/sensor/bus/power hypotheses, record
  unexplained incidents and either accept the regression result or create one concrete corrective task. Do not call
  the run final hardware acceptance.

### CONNECTED-FAULT-ISOLATION-01 — next implementation task

- Requirements: `ARCH-028`, `DIAG-008`, `NFR-015`, `TEST-007`; partial evidence toward `Q-NFR-006` without
  claiming to close the later display, storage or final-I2C timing bounds.
- Scope: establish theoretical and host/fake bounds for weather DNS, connect, TLS, HTTP receive, parse, cancel and
  retry paths; then measure the existing station-task progression on the target after the soak. Exercise missing
  DNS, unreachable endpoint, slow/truncated response and recovery while confirming sensor acquisition, evaluation,
  model publication, Web and local outputs continue.
- Component gate: inspect the pinned ESP-IDF HTTP/TLS/event facilities and official Espressif registry/examples
  before changing ownership. Prefer the existing asynchronous client if its individual service steps are bounded.
- Architecture gate: do not add a task merely as a precaution. If evidence shows a material station deadline risk,
  propose one statically created bounded weather worker on CPU0 with fixed-capacity command/result ownership,
  latest-result coalescing, explicit cancellation/shutdown and no project-owned dynamic allocation. Record its
  stack, priority, cadence and failure behavior before implementation.
- Acceptance: deterministic host failures and target evidence show that provider/network loss cannot starve local
  monitoring; weather diagnostics retain the typed cause; memory/task bounds and ordinary image reserves pass;
  no display, RTC, evaluator or public-API behavior changes.
- Safety: target fault injection starts only after the soak and must not make an agent change the host's active network.
  Captive/network transitions that require host-side Wi-Fi control remain owner-operated.

### CONNECTED-RUNTIME-ACCEPTANCE-01 — queued after isolation

- Re-run the maintained LAN/captive Web, MQTT and weather failure/recovery/concurrency cases against one image;
  confirm `NFR-015` isolation and `NFR-016` image/heap/task-stack reserves at accepted concurrency.
- Reuse deterministic host coverage and request only the physical cases that add hardware/network evidence. This
  is connected-iteration evidence, not the final release sign-off or a combinatorial build-profile matrix.

## Blocked task summary: `REQ-I2C-01`

Requirements: HW-010 through HW-015; REC-001, REC-002; DIAG-002, DIAG-004; TEST-004

Blocked by `Q-HW-005` and `Q-HW-008`; the eventual task owns the final timing, pull-up, recovery, and
populated-bus evidence contract.

## Completion rule

A coding task is complete only when implementation, tests, requirement links, affected documentation,
and `STATUS.md` agree. Passing compilation alone is insufficient. Unapproved assumptions remain blockers.
