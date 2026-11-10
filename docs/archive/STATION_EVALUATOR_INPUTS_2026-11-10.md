# Station evaluator startup correction

`STATION-EVALUATOR-INPUTS-01` closes the target regression under `EVAL-001`, `EVAL-004`,
`EVAL-010`, and `AQI-021`. The first schema 10 deployment erased the 32 KiB project settings
partition and verified the erase by readback. The ordinary image then displayed STARTING and
reported `invalid_input` every cycle. The station supplied canonical formaldehyde but omitted
it from the external-input declaration. The correction registers it and sizes the existing
input buffer from the declaration.

`./tools/check.sh full` and the focused `network` DEBUG build passed. The corrected DEBUG app
(1,907,520 bytes) was written to `ota_0` with verified contents. It emitted the volatile setup
code over USB and had zero evaluator/model failures in an 18-second boot capture. The owner
confirmed that measurements appeared on the display before connecting the station to LAN.

## Connected baseline on the DEBUG image

- `/api/station` reported `ready` with advancing generations and 17 metrics. All seven sensors
  were operational with zero acquisition errors at the first sample. The accepted inventory
  matched seven of seven with zero missing, replaced or additional entries.
- The configured station reached STA `connected` and the captive AP was `closed`. A multicast
  DNS A query returned the station address, and the station served the Web API by its `.local` name.
- The catalogue returned `2026f` with 597 entries. The wall clock reported valid SNTP time.
- At about 8.6 minutes uptime, internal heap was 104,823 bytes free, with a 49,452-byte lifetime
  minimum and a 31,744-byte largest free block. Diagnostics marked headroom `degraded`.
  At the earlier 6.5-minute sample, the station loop reported 10.6 ms maximum pass and 12 ms maximum lateness.
- The weather worker reported CPU0, priority 4 and 5,604 bytes of minimum free stack out of 6,144.
  This is an idle baseline with weather disabled. The raw SFA40 measurement was valid.

## Ordinary-image restart

The corrected 1,835,232-byte ordinary application was written to `ota_0` and verified. It
returned by its `.local` name with the configured STA profile, captive AP inactive, and inventory
generation 1 matching seven of seven. At 135 seconds the model was ready and all seven sensors
were operational with zero acquisition errors.

| Uptime | Free internal heap | Lifetime minimum | Largest free block | Headroom |
| --- | ---: | ---: | ---: | --- |
| 41 seconds | 119,699 B | 72,912 B | 32,768 B | healthy |
| 91 seconds | 115,911 B | 46,600 B | 31,744 B | degraded |
| 135 seconds | 117,871 B | 46,600 B | 32,768 B | degraded |

The completed window at 91 seconds reported 11.2 ms maximum pass and 13 ms maximum lateness.
Weather was disabled. The DEBUG run included captive provisioning, while this run started with
saved settings. These snapshots do not isolate the effect of DEBUG on heap. ESP-IDF reports the
sum of matching heap regions' individual minimums.

Captive AP mDNS, controlled STA reconnect, and live weather requests remain separate checks.
The 30-minute HCHO condition transition needs per-domain evidence beyond the raw metric and
overall Web status.
