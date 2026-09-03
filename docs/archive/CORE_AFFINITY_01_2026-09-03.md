# CORE-AFFINITY-01

Completed: 2026-09-03. Historical evidence, not a normative product contract.

Requirements: `ARCH-014`/`020`/`021`/`028`, `DIAG-015`, `NFR-009`/`013`; rationale
[DEC-175](../DECISIONS.md#dual-core-task-placement-dec-175). Final GUI timing and `Q-NFR-006`
remain open.

## Pre-implementation assessment and delivered boundary

Use the exact ESP-IDF v6.0.2 FreeRTOS startup/current-task APIs, `esp_task.h`, system/lwIP Kconfig,
HTTP server configuration, and default event-loop source. Use pinned ESP-MQTT 1.1.0 task-core Kconfig
and client priority configuration. No SDK patch, scheduler, task wrapper, additional task/stack/queue,
runtime task enumeration, or dependency is needed.

The official Registry's [esp_lvgl_port 2.9.0](https://components.espressif.com/components/espressif/esp_lvgl_port/versions/2.9.0/readme?language=en)
already provides the later GUI task/affinity seam; reviewed, not installed. GUI runtime/buffers remain
separate work. Initial estimate: tens of bytes of static diagnostic storage and less than 1 KiB of
code, with execution capture only on request or completed station observation window.

The existing lifetime main task is CPU1/priority 6. HTTP and MQTT are CPU0/5; TCP/IP is CPU0/18.
Wi-Fi, default event loop, esp_timer, and mDNS remain CPU0 with upstream priorities. Other SDK tasks
are unchanged. Future GUI is assigned CPU1/4 but no GUI task is created here. Shared memory, peripheral
interrupts, and station-owned asynchronous weather HTTP/TLS do not become isolated by task affinity.

## Traceability and verification

| Requirement | Implementation / evidence |
|---|---|
| ARCH-014/028 | Shared sdkconfig defaults, one priority assignment to existing main, native HTTP/MQTT controls; generated default/no-sensors profile assertions |
| ARCH-020/021 | Existing complete-model publication and mutex-protected copies retained; no rendering or new callbacks inside publication |
| DIAG-015 | Fixed task-execution snapshots, HTTP request capture and station 30-second-window capture; bounded JSON tests including unbound affinity and absent startup window |
| NFR-009/013 | No additional task stack; target heap/stack reserves, measured pass/lateness and bounded Web load; no CPU-utilization claim |

- `./tools/check.sh full` passes from clean generated outputs: normal/sanitized host suites
  (33 executables), formatting/policy/portability/tool tests, Clang-Tidy, protected target,
  reproducible Web assets, and fresh default/no-sensors graph checks.
- Ordinary/protected/no-sensors images: 1,373,600 / 1,382,304 / 1,275,904 bytes.
  Ordinary and protected growth: 736 bytes each; no-sensors growth: 720 bytes.
  Web assets remain 63,075 bytes.
- Ordinary app-only flash, without NVS erasure. At 12 seconds uptime the device reports
  `Sep 3 2026 14:18:12`, ELF digest.
- HTTP runtime affinity/observed core/priority are 0/0/5; each completed station-window capture
  reports 1/1/6. Other task placement is verified through configured SDK paths, not task enumeration.
- Accepted inventory generation 2 remains valid: seven accepted, reconciliation OK, no additional
  devices. The owner enabled MQTT and weather for this test.
- At four minutes uptime all seven environmental drivers are operational with zero acquisition
  errors this boot; VEML7700 is current with zero errors. MQTT has one connection, zero disconnects,
  zero publication failures, and advancing publications. Weather completes HTTP 200 at 32.022 seconds.

## Bounded load and limitations

Three concurrent read-only clients poll station/history/system diagnostics every 1/5/2 seconds;
platform windows are sampled every 15 seconds. A 90-second old-image baseline and two 90-second
new-image runs each complete 153 valid JSON responses with no failed requests.

| Observation | Maximum pass within captured windows | Maximum lateness within captured windows |
|---|---|---|
| Old image, already running about 55 minutes | 106–242 ms | 94–185 ms |
| New image, startup/weather overlap | Up to 751 ms | Up to 1,078 ms |
| New image, separate steady run at 150–240 seconds | 50–67 ms | 32–33 ms |

The largest client response in the new-image runs is about 793 ms; pinning is not a demonstrated Web
latency improvement. The baseline has a different uptime/history payload and lacks a matched cold
weather request, so these are observations, not a controlled performance or causal comparison.

After the new runs: internal heap minimum free 93,747 / 280,891 bytes (33.4% reserve); station stack
minimum free 3,360 / 8,192 bytes (41.0%); HTTP stack minimum free 2,648 / 6,144 bytes (43.1%).
All exceed the 25% requirement. No reboot, watchdog, or stalled publication was observed.

Before final GUI acceptance, time the weather/DNS/TLS stages under repeatable conditions and resolve
the display blocking budget. The startup spike alone does not identify a cause or authorize another
worker; any worker needs its separately reviewed bounded ownership contract. No final display, long
stability, sensor-NACK fix, or per-core CPU-utilization claim is made. Host networking and NVS were
untouched. Context audit and final whitespace/link checks pass.
