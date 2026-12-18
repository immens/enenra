# Runtime fault corrections

Target verification was partial. See the [weather acceptance checks](WEATHER_CONFORMANCE_2026-11-10.md#target-acceptance).

## Scope and requirements

Requirements: `BOSCH-003`, `SCD30-005`, `HIST-007`, `HIST-008`, `WEB-006`, `WEB-009`,
`WTHR-013`, `TEST-003`, `TEST-007`, and `TEST-028`.

The task accepted enabled BME280/BMP280 midpoint raw codes and removed the invalid raw-unavailable trace;
classified SCD30 CO2 outside 400--10000 ppm as usable `accuracy_not_guaranteed`; added a bounded history
suffix; and gave ESP-TLS connection establishment one request deadline so the pinned async connector could
not repeatedly reuse descriptor sets mutated by short `select()` timeouts.

The exact ESP-IDF v6.0.3 ESP-TLS/HTTP sources and examples were reviewed. ESP-TLS remained the adapted
transport because the convenience HTTP client could not enforce the project deadline through every body
processing loop. Bosch SensorAPI and Sensirion SCD30 sources remained manufacturer references. History
slicing and scheduling were project-specific transformations.

The change removed roughly one KiB of temporary trace state and added no task, allocation, persistence,
history storage, or sensor I/O. SCD30 added fixed comparisons at its two-second cadence; weather retained
its worker, queues, buffers, and 15-second deadline.

## Evidence and remaining boundary

Focused tests, normal/sanitized host gates, and `check.sh full` passed. The image was flashed without NVS
erase and its SHA matched. All seven devices became operational without consecutive errors. BME280 showed
no false `not_ready` in the bounded target check, and the bounded history request returned quickly.

`DEC-192` later supersedes only the three-hour/all-column ordinary Web history projection introduced here.
