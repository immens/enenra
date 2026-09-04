# Current-hardware soak evidence — 2026-09-04

`CURRENT-HARDWARE-SOAK-36H-01` was stopped by owner choice after 25 hours 4 minutes. It is accepted as useful
regression evidence for the then-current seven-sensor/network assembly, not as the `NFR-011` final 72-hour
assembly run.

The capture contains 1,505 successful
60-second samples from 2026-09-03 19:14:42 UTC through 2026-09-04 20:18:41 UTC. It was manually interrupted, so
there is no `run_completed` record; JSONL validation passes, there are no `sample_failed` records, sample gaps over
61 seconds, target restarts, or build changes.

All seven accepted devices remained present. SCD30, SGP41, and SPS30 completed their ordinary boot initialization;
afterward every device remained operational. Every device reports zero boot-lifetime acquisition errors, zero
consecutive errors, and no last acquisition error. No recovery or error event was retained. The one warning is the
expected boot fallback from initializing SCD30 to ready SCD41; the retained-event overwrite count of two is caused
by ordinary boot lifecycle events filling the 32-entry volatile ring.

The internal-heap low-water mark reached 82,031 bytes 52 minutes after boot and remained unchanged for the next
24 hours 12 minutes. A final read-only live capture at 25.2 hours found the station ready, all devices operational,
all canonical metrics fresh and valid, network connected, wall time valid, Weather ready, and resource/stack
headroom healthy. MQTT was intentionally disabled. Two SGP41 compensation inputs were observed in their normal
prepared/pending interval between measurement cycles, with a recent successful application; this is not an input
failure.

The only non-sensor anomaly is repeatable station-loop latency in the pre-isolation image: 11 hourly windows exceed
500 ms, with a maximum pass of 754,120 us and lateness of 654 ms. The cadence aligns with the configured one-hour
Weather refresh and is consistent with the known synchronous connected-I/O defect. `CONNECTED-FAULT-ISOLATION-01`
already moves that work to the bounded Weather worker; this run supplies the old-image baseline, not acceptance of
the unflashed fix.

The owner also observes that intermittent SGP30 response-read NACKs ceased after the core-affinity work. This run
strongly confirms non-recurrence on the post-affinity image, but does not establish causality: the earlier 16 ms
SGP30 response guard had not eliminated the class, while power, physical handling, and other firmware changes are
confounding variables. Affinity can reduce migration and CPU0 network contention, but it does not isolate the shared
I2C bus or change the SGP30 protocol. Retain this as a correlation and continue watching the boot-lifetime counter;
do not claim affinity as a sensor-NACK fix without a controlled same-image A/B.
