# Project status

Last updated: 2026-09-17

Stage: phase 7 implementation

Active: BME280 fault-trace target verified; joint external-power observation pending.
`FINAL-DISPLAY-UI-01` and its observed defects remain paused.

## Current result

- SFA40 is in accepted inventory generation 3 after a controlled rescan: 7/7 matched, no missing or additional
  devices. Its separate HCHO metric is live in ppb, not a VOC proxy or Room-condition input. No HCHO assessment
  thresholds have been accepted. The station is ready for a joint external-power observation, not yet proven stable.
- `BOSCH-007` now retains driver-owned first/latest complete raw-unavailable evidence, an eight-entry
  chronological signature ring with overwrite and P/T/H counts, and the previous accepted raw burst. Faults
  alone cause one best-effort `0xF2`--`0xF5` read and one repeat raw burst. Web Diagnostics projects these
  volatile facts without changing accepted measurements or recovery. The ordinary image is now on target.

## Validation

- Host tests cover first/latest retention, overflow, previous-good comparison, repeat results and read failures,
  reset/recovery, Web JSON, and unchanged `not_ready` behavior. `./tools/check.sh quick` and
  `./tools/check.sh full` pass; the latter builds ordinary/protected/no-sensors profiles. Image sizes:
  1,819,616 / 1,825,216 / 1,744,096 bytes. The detailed trace is 392 bytes with a 512-byte compile cap;
  the Web snapshot remains within its 24 KiB PSRAM bound.
- On external power the first captured BME280 fault was temperature `0x80000` at 18 ms after the forced
  trigger, with `0xF2`--`0xF4` = `01/00/24`; six acquisition errors accumulated while other connected
  sensors reported none. This is insufficient to identify a physical cause because only the first frame
  was retained. The active packet expands bounded volatile comparison evidence before further observation.
- The new target ELF SHA matches the rebuilt local image; `/api/station` is ready with 7 devices, BME280
  operational, its trace present with count 0, and valid SFA40 HCHO. Inventory storage remains valid at
  generation 3 with 7 accepted and no additional devices; NVS was not erased. Web Diagnostics rendered;
  its detailed fault state needs a real event. This brief check does not resolve the intermittent fault.
- The earlier [48-hour soak](docs/archive/CURRENT_HARDWARE_SOAK_48H_2026-09-07.md) is baseline evidence;
  boot heap low-water was 42,728/263,883 bytes (16.2%), below `NFR-009`.
- That soak recorded 362 BME280 raw-unavailable sentinels and eight successful recoveries; no physical
  cause or general bus failure was established.
- Waveshare 29318 passes LCD, direct four-corner touch, event-driven input, and read-only card bring-up. Slice 2 renders
  the portrait 320 by 480 four-group `StationModel`/36-bucket summary with fixed external projection storage, bounded
  coalescing, and simulator state coverage. The module-specific display-function init supersedes the earlier X-mirror
  compensation; direct four-corner touch and the separately introduced 40 MHz SPI clock pass physically.
  Boot heap reserve remains below `NFR-009`; readability, sustained resources, and `TEST-026` remain open. The known
  panel-uniformity band and `HW-029` card isolation are separate.

## Exact next action

Move the station to external power for a joint observation window; switching power resets
volatile history and the BME280 trace. Compare first/latest/recent signatures and HCHO freshness/quality/errors
after an anomaly. Do not change display layout or Bosch measurement policy before reading that evidence.
Protection-device sizing remains `Q-HW-015`.

RTC/final-bus/final-assembly gates remain hardware-blocked; final-display UI review is paused. Imported evidence
publication hygiene and release provisioning are separate outstanding gates, not implied by development
flashing.
