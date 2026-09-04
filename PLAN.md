# Delivery plan

Last updated: 2026-09-04

Plan status: the SGP4x cadence and narrow Settings corrections are flashed; `CONNECTED-FAULT-ISOLATION-01` now
needs only provider-failure/recovery target evidence.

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
| CONNECTED-FAULT-ISOLATION-01 | `in_progress; success path verified` | Isolate weather DNS/HTTP/TLS from station deadlines and verify failure containment on target |
| CONNECTED-RUNTIME-ACCEPTANCE-01 | `queued` | Exercise the maintained Web/MQTT/weather/network composition, concurrency, recovery and resource reserves |
| RTC-DS3231-01 | `blocked: hardware` | Bring up and accept the ordered DS3231-family module without making local monitoring depend on it |
| FINAL-DISPLAY-BRINGUP-01 | `blocked: hardware` | Select and validate the final panel/touch runtime, buffers and physical interaction |
| REQ-I2C-01 | `blocked: final populated buses` | Final electrical, timing and recovery contract for both complete I2C buses |
| FINAL-ASSEMBLY-72H-01 | `blocked: final assembly` | Record the mandatory uninterrupted acceptance run on the exact completed hardware profile |

Check relevant SRS IDs and open `Q-*` items before selecting work. Historical task scopes remain in the
[`completed queue`](docs/archive/DELIVERY_COMPLETED_QUEUE_2026-08-25.md).

`CURRENT-HARDWARE-SOAK-36H-01` completed by owner decision after 25 hours 4 minutes with no sensor acquisition,
recovery, restart, sampling, or sustained resource anomaly. The exact result and the pre-isolation image's hourly
Weather-linked station-loop latency baseline are in the
[`soak evidence`](docs/archive/CURRENT_HARDWARE_SOAK_25H_2026-09-04.md).

## Current task transition

### CONNECTED-FAULT-ISOLATION-01 — in progress

- Requirements: `ARCH-028`, `WTHR-013`, `DIAG-008`, `DIAG-020`, `NFR-015`, `TEST-007`; partial evidence toward
  `Q-NFR-006` without claiming to close the later display, storage or final-I2C timing bounds.
- Scope: establish theoretical and host/fake bounds for weather DNS, connect, TLS, HTTP receive, parse, cancel and
  retry paths; then measure the existing station-task progression on the target after the soak. Exercise missing
  DNS, unreachable endpoint, slow/truncated response and recovery while confirming sensor acquisition, evaluation,
  model publication, Web and local outputs continue.
- Component gate result: retain the pinned ESP-IDF v6.0.2 `esp_http_client`/ESP-TLS implementation (`adapt`). Its
  source confirms async `perform()` is a caller-driven state machine whose initial DNS resolution and timed transport
  steps do not provide task isolation. No official registry component supplies the required fixed-capacity worker;
  reviewed third-party wrappers remain blocking, incomplete, or add unrelated ownership/dependencies (`reject`).
- Architecture/estimate: one static CPU0/priority-4 worker owns transport and parse, sleeps while idle, and exchanges
  generation-tagged one-record queues with the station. Budget: 6,144-byte stack, under 1 KiB control storage, no
  duplicate 4 KiB payload/cache, and no idle polling. Target evidence must retain at least 25% stack/heap reserve.
- Result: implementation, diagnostics, compact soak evidence, SGP4x absolute-cadence correction, and responsive Web
  layout pass. Quick/full gates pass; the combined image is flashed. The first isolated-image 30-second window has
  10.6 ms maximum station work and 14 ms maximum lateness versus the old image's 754 ms / 654 ms hourly peaks;
  Weather is ready and target task affinity/stack/heap reserves pass. Provider-failure/recovery injection remains.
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
