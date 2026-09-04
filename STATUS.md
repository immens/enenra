# Project status

Last updated: 2026-09-04

Stage: phase 7 implementation

Active: `CONNECTED-FAULT-ISOLATION-01`. The combined image is flashed; provider-failure/recovery target evidence
remains.

## Current result

- SGP40/SGP41 raw acquisition now retains an absolute one-second monotonic phase independent of response
  completion. Whole expired slots are skipped without command replay, synthetic samples, or algorithm catch-up;
  deterministic normal/error/overrun/saturation driver tests pass with no extra per-instance RAM.
- The time-zone setting stacks label/catalogue metadata above a full-width native selector at 390 px and retains an
  aligned two-column row at 1280 px. Ordinary and expert target pages were visually verified; expert was restored off.
- Weather pacing, retry, freshness, and cache ownership remain in `WeatherService` on the station task. DNS,
  socket, TLS, HTTP receive, and response parsing now execute in one statically allocated CPU0 worker at priority
  4 with a 6,144-byte stack, one-command/one-result queues, and generation-based cancellation.
- The worker adds no duplicate 4 KiB payload/cache and sleeps indefinitely when idle. Station-facing provider calls
  are bounded queue operations; resolver latency can no longer stall sensor acquisition or model publication.
- The diagnostics API exposes Weather worker stack reserve, observed core, configured affinity, and priority; the
  existing Web resource grid presents its stack headroom without introducing a new widget family.
- The soak-evidence helper now keeps the same worker resource/placement fields in compact samples and summaries,
  accepts captures made by the currently running pre-worker image, and leaves output location to the caller.
- The pinned ESP-IDF transport is retained; the official-source/registry and third-party assessment is recorded in
  `PLAN.md`, `DEC-179`, and the engineering baseline.
- The owner-ended 25-hour 4-minute baseline contains 1,505 successful minute samples, no acquisition errors,
  recoveries, restarts, build changes, or sampling gaps. All seven devices finished normal boot initialization and
  remained operational. The heap low-water mark stabilized at 82,031 bytes for the remaining 24 hours.
- A final read-only live capture at 25.2 hours found fresh valid metrics, healthy resource/stack headroom, connected
  network, valid wall time, and ready Weather. Eleven hourly old-image station-loop passes over 500 ms (maximum
  754,120 us / 654 ms late) provide the expected pre-isolation Weather-I/O baseline.

## Validation

- `./tools/check.sh quick` and `./tools/check.sh full` pass. Full includes host tests, sanitizers, Clang-Tidy,
  protected-storage build, reproducible Web assets, and driver/OLED profile checks.
- Full-gate images are ordinary 1,395,888, protected 1,404,624, and no-sensors 1,294,368 bytes; Web assets are
  72,976 bytes. `./tools/idf.sh -p <serial-port> flash` passes without erasing NVS.
- At 101 seconds all seven accepted devices are operational with no current error. The latest 30-second station
  window reports 10,572 us maximum work and 14 ms maximum lateness; Weather worker is CPU0/priority 4 with 32.3%
  stack reserve, station is CPU1/priority 6, and internal heap headroom is healthy.
- Focused soak-tool tests (11 cases), context audit, active links, and `git diff --check` pass.
- The accepted regression result is recorded in
  `docs/archive/CURRENT_HARDWARE_SOAK_25H_2026-09-04.md`; the source JSONL is valid and hash-identified but remains
  external evidence rather than a committed 2.3 MB artifact.

## Exact next action

Exercise Weather DNS/unreachable/slow/truncated failure and recovery while observing station-loop lateness,
sensor/model continuity, typed diagnostics, at least 25% worker-stack/internal-heap reserve, CPU0 placement, and the
diagnostics card at narrow and wide widths. Do not make an agent manage the host Wi-Fi configuration.

RTC, final display/touch, automatic brightness, complete-bus `REQ-I2C-01`, and the mandatory 72-hour final-assembly
run remain hardware-blocked. Release provisioning remains later scope.
