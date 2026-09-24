# BME280 raw readings flagged as unavailable

Date: 2026-09-17. Requirements: `BOSCH-007`; decision: `DEC-188`.

The first spontaneous capture showed temperature raw `0x80000` 18 ms after a forced trigger, while
`ctrl_hum/status/ctrl_meas` read back as `0x01/0x00/0x24`; six acquisition errors occurred in the boot.
That snapshot did not establish whether later faults shared the same signature or whether the raw read
was transiently corrupted. No physical cause was established.

The pinned ESP-IDF I2C master and `II2cBus` were reused. Bosch SensorAPI 3.5.1 and the BME280 datasheet
were references for burst, shadow-register and status semantics. No reusable Espressif component replaced
this driver-specific, fixed-storage diagnostic latch.

The driver now preserves detailed first/latest raw-unavailable cases, eight recent chronological signatures
and saturating counts. On each raw sentinel it retains the original burst, performs one best-effort adjacent
configuration/status read, then one immediate repeat raw burst before ordinary error handling. It also
captures the previous accepted raw frame. A successful repeat never turns the original `not_ready` into
an accepted metric. Normal sampling, three-error recovery policy, and persistence remain unchanged.

The driver-owned trace is 392 bytes with a compile-time 512-byte cap, plus two fixed Web projection copies;
it is not multiplied across `StationModel` device slots. The initial all-device snapshot approach exceeded
the Web adapter's 24 KiB PSRAM bound and was discarded. Faults alone incur the extra I2C reads.

BME/BMP host tests cover multiple and overflowing failures, changed/unchanged/read-failed repeats, failed
register reads, previous-good evidence, reset/recovery preservation and unchanged lifecycle. Web mapping,
quick and full gates passed. The ordinary image was flashed without NVS erase; its SHA matched the target,
`/api/station` was ready, and the new trace was present with zero events at that brief check. Long-run
fault capture remained unverified. Prior first-capture validation is in the
[paused tasks](PAUSED_TASK_PACKETS_2026-09-16.md).

## Subsequent external-power fault evidence (2026-09-18)

The next run reached its first BME280 raw-unavailable event at monotonic 115,314,592 ms (about 32 h
after boot). At readout, the count was 49, all temperature-only; the other six accepted sensors had
zero acquisition errors this boot. The last captured fault was at 119,411,564 ms. One BME280 recovery
started and succeeded; otherwise the source was briefly unavailable and selected again. The volatile
event ring had already overwritten boot records, so these observations are not a complete event log.

The first original raw P/T/H frame was `45 7C 00 80 00 00 6D DA`; the preceding accepted frame was
`45 7E 00 7F FD 00 6D D8` (temperature `0x7FFD0`). The last original frame was
`45 79 00 80 00 00 6F 73`; its preceding accepted frame was `45 78 00 7F FF 00 6F 76`
(temperature `0x7FFF0`). Both original temperatures decode as `0x80000`. Both immediate raw rereads
were byte-identical and successful. Their `0xF2`--`0xF5` reads were `01 00 24 00`; the recent-eight
signatures all had successful rereads and `ctrl_meas=0x24`, with one isolated `status=0x04` instead
of `0x00`. The original trigger-to-read intervals were 12--18 ms.

This pattern favors investigating a boundary/sentinel collision or device-local temperature behavior
over a general bus outage, but does not prove either. In particular, the trace lacked the first
accepted raw frame after each fault. The follow-up task adds bounded accepted-frame windows before
and after the first/latest fault rather than changing the measurement validity rule on this evidence.

## Post-fault window implementation and verification (2026-09-18)

The driver now stages the last eight accepted raw bursts in a fixed 128-byte ring. A raw-unavailable
capture copies that chronological pre-fault window; its first eight later accepted measurements fill
the post-fault window, including across recovery gaps. Each sample retains the full burst and monotonic
timestamp. The first/latest captures and recent fault signatures remain bounded; no success path adds
I2C transactions. `next_accepted` is an API convenience alias of the first post-fault sample, or `null`
while pending. Neither diagnostic rereads nor later accepted data change the failed acquisition result.

Normal/sanitized host tests, Clang-Tidy, deterministic Web assets, and ordinary/protected/no-sensors
builds passed through `./tools/check.sh full`. Tests cover an eight-sample before/after threshold
sequence, two faults before a successful follow-up, first/latest retention, overflow/reset, and JSON
pending/present serialization. The default image is 1,820,976 bytes; the complete Web snapshot is
24,872 bytes of PSRAM under a 26 KiB bound. The image was flashed without NVS erase; target ELF SHA
matched, accepted inventory remained 7/7, `/api/station` was ready, and the new trace was empty after
boot. The live browser Diagnostics page loaded at desktop and phone widths, but populated windows
require the next spontaneous fault and have not yet been visually verified on target.

## Resolution (2026-09-24)

The subsequent capture crossed raw temperature `0x80000` with the channel still enabled. Bosch's
disabled-channel reset value collides with an ordinary point in the complete raw ADC code space; it is
not a distinct unavailable indication in Enenra's fixed enabled profile. `DEC-191` supersedes the former
predicate: production now compensates this code and validates the physical result. The temporary trace,
its Web/core contract, and the pending soak task were removed after regression tests were added.
