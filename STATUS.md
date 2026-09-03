# Project status

Last updated: 2026-09-03

Stage: phase 7 implementation

Completed: `SGP41-DRIVER-01`. Next queued item: `VEML7700-LIGHT-01`.

## Current outcome

- SRS 0.101 and `DEC-171`/`DEC-173` define SGP40/41 coexistence, paired compensation, blackout,
  independent VOC/NOx learning caveats, and configurable event-control index bands.
- Provider/runtime, official algorithm, nine-second conditioning, recovery, paired-input evidence,
  heater shutdown, registration, canonical sources, and history/MQTT projection are implemented.
  SGP40 exposes VOC Index; SGP41 also exposes NOx Index. SGP30 ppb/eCO2 remain separate.
- Room condition prefers current VOC Index over tVOC fallback without double counting. Independent NOx
  assessment is topology-enabled. Equal-level order is PM2.5, PM10, CO2, NOx Index, VOC Index, tVOC,
  then comfort. Capability changes reset VOC transition state; quality changes remain immediate.
- Expert Web settings include index bands/margins, factor ordering, and compatible actions, with typed
  presentation labels. No daisyUI migration occurred;
  SSD1306 retains its layout with the new action vocabulary.
- `DEC-172` preserves 24-hour RAM-only history: nine metrics occupy 41,472 bytes (+9 KiB) within a
  48-KiB guard. Target capacities derive seven drivers, ten endpoints, 25 sources, and five inputs.
  Web adapter static state is 47,296 bytes within its separate 48-KiB guard.
- Profile encoding is 179 bytes, factory version 2. Configuration schema 8 rejects older layouts without
  migration. The authorized ordinary-image flash and project-NVS reset completed on 2026-09-03.

## Validation

- Normal and ASan/UBSan suites pass (32 executables), covering driver, pipeline, assessment, and profile contracts.
- Full-gate stages pass after correcting one Clang-Tidy constness finding and continuing the remaining
  stages without another clean: policy/format/tool checks, Clang-Tidy (95 files), protected target,
  reproducible Web (62,666 bytes), and fresh default/no-sensors graphs.
- Fixed ordinary/protected images: 1,369,696 / 1,378,400 bytes; ordinary delta is +16 bytes. Unchanged
  profile-contract exclusion evidence was reused; the prior no-sensors image is 1,273,552 bytes.
- Browser fixture QA passed at 390/1280-pixel widths, including layout and profile controls; not live mutation evidence.
- Only the verified 32-KiB `enenra_data` partition at `0x12000` was erased. System NVS, PHY data,
  eFuses, and coredump were preserved. The owner completed fresh LAN/settings setup.
- Fixed ordinary image was flashed without NVS cleanup. Runtime API at 16 seconds uptime confirms build digest;
  the incrementally reused app descriptor retains `Sep 2 2026 23:56:33`.
- Owner rescan/acceptance produced inventory generation 2, matching all seven devices. At 159 seconds
  every driver is operational with zero acquisition errors. SGP41 became operational at 57.28 seconds;
  VOC/NOx indices are current, and paired SHT4x compensation is physically applied.
- Probe now checks model-response framing/CRC independently of algorithm input limits. Regression failed
  before the fix and passes for both variants, including zero/boundary words. Conditioning fixtures now
  return zero; runtime sample validation remains strict. Other six provider probes do not validate measurements.
- Fix gates pass: quick, normal/sanitized hosts, Clang-Tidy, protected/default target builds, reproducible Web,
  and cached profile exclusion. Live SGP41 startup/coexistence acceptance passes.

## Limits and exact next action

On continuation, promote `VEML7700-LIGHT-01`. SGP40 hardware and full-duration SGP41 learning/stability
remain unverified; host tests cover their contracts. Do not change the host network.
Software cannot guarantee heater shutdown during bus failure or CPU starvation; prior bus incidents,
`Q-HW-005`/`Q-HW-008`, RTC/final-display acceptance, release provisioning, and the 72-hour run remain open.
