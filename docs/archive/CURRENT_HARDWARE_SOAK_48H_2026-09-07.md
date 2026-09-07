# Current-hardware connected soak evidence — 2026-09-07

`CONNECTED-RUNTIME-ACCEPTANCE-01` completed a 48-hour capture on the current seven-sensor development
assembly and final audit-correction image. This is useful connected-runtime evidence, not the `NFR-011`
final 72-hour assembly run and not complete MQTT fault-injection acceptance.

The capture contains 2,881
successful 60-second samples from 2026-09-05 11:20:57 UTC through 2026-09-07 11:20:58 UTC. It ended
normally with a final checkpoint: zero failed attempts, zero skipped intervals, no target restart, no build
change, and no sample gap beyond 63 seconds. The station was `ready` and all seven accepted devices were
present in every sample.

SCD41, SGP30, SGP41, SHT4x, and SPS30 retained zero boot-lifetime acquisition errors. This strengthens the
earlier observation that the former SGP30 response-read NACK has not recurred after affinity work, but still
does not isolate affinity as its cause. SCD30 recorded one CRC mismatch at 44.0 hours uptime, returned to
ordinary acquisition without a lifecycle transition, and remained operational.

BME280 recorded 362 `not_ready` acquisition failures between 4.5 and 25.2 hours uptime. The driver received
the documented raw-unavailable sentinel rather than a NACK, timeout, or malformed transfer. Eight groups
reached the lifecycle threshold, briefly entered recovery, and returned to operational in about one second;
the one-minute samples never observed a non-operational BME280 state. Pressure source selection became
unavailable 55 times and was selected again 56 times. No other sensor error coincided with this interval, and
no BME280 error occurred during the final 22.8 hours. A breadboard, local power/contact, sensor reset,
device-specific behavior, or conversion/trigger anomaly remains plausible, but the status is not evidence of a
generic I2C bus error. Treat it as a bounded BME280 investigation rather than silently classifying it as wiring.

The corrected connected-I/O isolation materially improves station timing over the preceding image. Excluding
the first startup window, the maximum observed station pass was 70.616 ms and maximum scheduler lateness was
91 ms; the preceding 25-hour image had reached 754.120 ms and 654 ms respectively around Weather refreshes.
The station remained responsive and its generation advanced throughout the run.

Internal-heap current free space was 132,831 bytes at the first checkpoint, 132,547 bytes at the final
checkpoint, and 132,635 bytes in the subsequent live read. The largest free block returned to 49,152 bytes.
This supplies no evidence of an unbounded leak. The boot-lifetime low-water mark nevertheless fell from
74,948 to 42,728 of 263,883 bytes and then remained there. Peak reserve was therefore only 16.2%, 23,243
bytes below the 25% `NFR-009` threshold, while MQTT and Weather had both been exercised. This is an acceptance
failure even though the allocation was transient. PSRAM and every recurring project task retained more than
25% reserve: station 4,720/8,192, Web 2,260/6,144, Weather 2,564/6,144, and MQTT 3,084/6,144 bytes.

The post-run MQTT snapshot reports 23 connections, 22 disconnects, zero publication failures, and no retained
error; MQTT was disabled by the time of the read. This is consistent with the owner's report that reconnects
occurred while the broker was unavailable and that no reconnect was observed while it remained available.
The soak collector did not sample `/api/diagnostics/mqtt`, so it cannot independently reconstruct connection
times, state dwell, PUBACK/Will behavior, or broker availability. These cases remain open and the collector
must include bounded MQTT diagnostics before another run is used as MQTT fault evidence.

A read-only live check after the capture found the same uninterrupted boot approaching 50 hours, all seven
devices operational, all 18 station metrics fresh and valid, system health healthy, network and wall time
available, Weather ready, and no additional sensor or heap low-water event. The connected runtime gate remains
open for internal-heap peak attribution/correction and explicit MQTT fault evidence. The BME280 sentinel burst
is tracked separately so it does not obscure the otherwise strong long-run result.
