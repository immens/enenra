# Project status

Last updated: 2026-08-20

Stage: phase 6 complete; no implementation task active

Active item: none

## Current outcome

`DIAG-SENSOR-ERROR-02` is complete. The project-owned fixed-size I2C result retains a portable transport
category plus the adapter-native numeric result; ESP-IDF timeout, not-found NACK, invalid-response NACK,
and other bus failures remain distinguishable without exposing ESP-IDF types to drivers. All five
maintained runtime drivers preserve native detail whenever a transport failure enters lifecycle policy.
SPS30 complete-frame rejection now distinguishes non-finite, below-range, above-range, and inconsistent-
bin data and retains the failing output index plus exact raw float bits without storing a second frame.
Sensor ranges, consecutive-error accounting, recovery behavior, and the unresolved populated-bus
electrical/software-recovery contract are unchanged.

`ENG-PARALLEL-BUILD-01` is complete. The accepted workflow keeps the pinned native ESP-IDF frontend,
makes Ninja its explicit default generator, and requests native parallel scheduling from host CMake/CTest.
No machine-specific worker count is hard-coded, and an explicit caller generator remains authoritative.

`DIAG-SENSOR-ERROR-01` is complete. The accepted contract replaces ambiguous numeric or generic
sensor failures with fixed-size common status/context/detail evidence, retained by lifecycle diagnostics
and rendered symbolically by the structured logger. Every maintained driver is in scope. SPS30 additionally
uses its safe CRC-protected Device Status Register once when bounded recovery starts; a positive internal
fault is an ERROR, while a failed diagnostic read must not hide the acquisition failure or delay recovery.
Long, production-oriented, sleep-inducing, persistent, or otherwise disruptive self-tests remain explicit
maintenance operations and are not run automatically.
The status snapshot also distinguishes unsupported diagnostics from a supported SPS30 status facility
that has not yet been read: the latter is `supported=true`, `available=false`, and
`device_status_last_error=not_ready`.

`CORE-PROFILE-CAPACITY-01` is complete. Unrelated hard-coded provider, endpoint, runtime-driver, source,
input, and station-device maxima are replaced by compile-time extents derived from five metadata fields
owned by every enabled Kconfig driver family. The default profile derives five providers, five possible
instances, six board endpoints, 21 source descriptors, and three driver inputs; no-sensors derives zero.
The provider registry, endpoint/runtime composition, input graph, aggregator, and station view consume the
same generated contract. The linker remains the final whole-image fit guard, while compile-time extents
protect the internal arrays it cannot validate.

Accepted-inventory persistence is not part of this task. The accepted direction is that ordinary startup
registers/activates only providers required by trusted persisted inventory, while explicit
rescan/replacement can access the complete compiled provider set. `Q-SENS-015` retains the filtering,
rescan-mode, corrupt-inventory, and user-acceptance mechanisms.

`CORE-STATION-VIEW-01` is complete. `StationModel` now owns one presentation-neutral, allocation-free
current generation for the configured possible live-device count, one canonical metric per known capability,
and the existing evaluator-owned attention/action snapshot. It validates identity, metric kind/type/value
state, uniqueness, capacity, and expected device/metric counts; a failed or incomplete assembly exposes
no partial generation. Metric quality, reason, timestamp, provenance, and catalog-owned units remain in
their existing contracts, and device health remains separate from environmental attention.

The five-driver composition rebuilds this object after every successful evaluator cycle and invalidates
it if evaluation or assembly fails. The periodic structured snapshot log now consumes the same object
instead of independently traversing drivers and hard-coded metric fields. Display hardware, layout,
navigation, colors, settings/maintenance UI, concurrent renderer publication, and accepted-inventory
persistence remain deliberately outside the completed boundary.

`DOC-DISTRIBUTION-01` is complete. The README now exposes a complete `DISCLAIMER.md` that describes the
DIY station as informational and non-certified, warns against sole reliance for health/safety/control or
regulatory decisions, lists important non-detected hazards, and states as-is/as-available warranty and
liability boundaries without pretending to be a license. `THIRD_PARTY_NOTICES.md` records the external
ESP-IDF 6.0.2 dependency, host-only doctest v2.5.3, and Bosch SensorAPI-derived formulas with source pins,
retained terms, scope, and a maintenance rule.

SRS v0.28 adds `PROD-010`. `DEC-077` records the disclaimer and attribution policy.
Firmware behavior and dependencies are unchanged.

`ENG-REPO-HYGIENE-01` is complete. The root EditorConfig fixes UTF-8/LF, final newlines, trimmed trailing
whitespace, a 160-column editor limit, and language-specific indentation for VS Code, CLion, and other
EditorConfig-aware tools. The stricter 100-column C/C++ `.clang-format` remains authoritative, and
vendored doctest sources retain upstream formatting. Scoped ignore rules now cover ESP-IDF/CMake/compiler
output, test/coverage state, IDE/OS metadata, caches, logs, temporary files, local environments, and local
secrets without hiding maintained defaults, manifests, locks, or source.

All project-owned text is valid UTF-8/LF, has no trailing whitespace, and ends with a newline. All
non-Markdown project files fit within 160 columns; existing Markdown tables and indivisible URLs retain
their required physical lines rather than being structurally rewritten. The tracked-ignore audit reports
only `docs/.DS_Store`; it remains a visible tracked deletion candidate because this task does not mutate
the index or rewrite history.

`DIAG-SYSTEM-01` is complete. A target-only `system` diagnostic owner is compiled only by focused/all
development profiles; it does not masquerade as a physical sensor driver or an environmental derived
metric. Its fixed-storage, 30-second snapshot covers heap/PSRAM totals, free/minimum/largest-block counts,
current/peak utilization percentages, the current station task's stack high-water mark and peak-use
percentage, scheduler lateness, and station-cycle wall elapsed time/share. Global dual-core CPU
utilization remains explicitly disabled until a separate tracing-cost decision is justified.

`ARCH-DOC-01` is complete. `docs/ARCHITECTURE.md` records the existing five-driver startup and recurring
data path, driver-input feedback, diagnostics/presentation boundary, interface inheritance, static
ownership, and non-owning fixed-capacity registrations without changing product behavior or
implementation contracts.
It now also records the implemented transactional station-view assembly and its future display-adapter
boundary.

`SCD30-01` is complete. The optional SCD30 component positively identifies CRC-valid firmware and the
complete manufacturer text serial at `0x61`, verifies the existing two-second interval without writing
it, polls readiness once per second, and atomically publishes CRC-validated CO2, temperature, and
relative-humidity frames. It uses the common bounded lifecycle, a 120-second
`degraded/warming_up` gate, six-second freshness, device-specific reset/restart recovery, and five-minute
positive re-probe. ASC, calibration, offsets, altitude, measurement interval, and other persistent
settings remain unchanged.

The common manufacturer-serial contract now losslessly carries numeric or up-to-32-byte text identity
without allocation; the 64-bit instance ID remains only a deterministic runtime correlation value.
The target I2C adapter configures only endpoint `0x61` for 50 kHz, 200 ms SCL-wait, and 250 ms transaction
timeout. SCD30 consumes the existing optional canonical-pressure input through the common graph; no
model-specific upper-layer branch was added.

## Selected-hardware evidence

The `DIAG-SENSOR-ERROR-02` ordinary INFO image was clean-built at 223,744 bytes, flashed through native
USB at `<serial-port>`, and monitored at 576000 baud for approximately 46 seconds. It positively
identified the same SCD41, SCD30, BME280, SGP30, and SPS30 instances. BME280, SCD41, SGP30, and SPS30
reached `operational`; SCD30 continued successful acquisition inside its expected 120-second warm-up.
SPS30 crossed its 30-second gate and published all ten particulate capabilities. No acquisition,
rejection, device-fault, or recovery event occurred, so this run verifies the ordinary composition but
does not force the new error rendering or establish long-duration bus stability.

The final `DIAG-SENSOR-ERROR-01` ordinary INFO image was clean-built at 219,888 bytes, flashed through
native USB at `<serial-port>`, and monitored at 576000 baud for approximately 41 seconds. It
positively identified the same SCD41, SCD30, BME280, SGP30, and SPS30 instances. BME280, SCD41, SGP30,
and SPS30 reached `operational`; SCD30 continued successful acquisition inside its expected 120-second
initialization gate. The snapshot exposed symbolic `last_error`, `error_context`, and bounded detail for
every driver, plus the SPS30 device-status capability. No acquisition, device-fault, or recovery event
occurred, so the live run did not force the new SPS30 status-register path. A final reflashed startup
observation confirmed the pre-read SPS30 state as `supported=true`, `available=false`, and
`device_status_last_error=not_ready`. This is short communication,
composition, and logging evidence, not long-duration SPS30 recovery or hardware-health acceptance.

The `CORE-PROFILE-CAPACITY-01` follow-up built and flashed the focused `debug=system` profile through
native USB at `<serial-port>`, then observed startup and a complete periodic diagnostic window at
576000 baud. The generated image is 219,792 bytes. It positively identified the same five expected
devices after the capacity refactor; BME280, SCD41, SGP30, and SPS30 reached `operational`, while SCD30
remained in its expected 120-second initialization gate during the bounded observation. No discovery,
driver-input, aggregation, or lifecycle failure was observed.

At startup the system owner reported two cores, revision 2, configured 160 MHz, 424,251 bytes of internal
heap, and 8,388,608 bytes of PSRAM. The complete 30,013 ms periodic window reported 11.79% current/peak
internal-heap use, 0.04% current/peak PSRAM use, 70.54% peak use of the 3,584-byte station-task stack, 462
station cycles, 1,447,322 us total station-cycle wall time, a 99,421 us maximum cycle, 4.82% station-cycle
wall share, and 8 ms maximum scheduler lateness. This verifies the rebuilt composition and diagnostic
profile on the selected bench; it does not verify persistence-driven provider activation, long-duration
stability, recovery, or assembled-device accuracy.

The `CORE-STATION-VIEW-01` follow-up flashed the current ordinary INFO image through native USB at
`<serial-port>` and monitored it at 576000 baud. The image positively identified all five expected
devices, published complete `station.snapshot` generations with five devices and all 16 enabled canonical
capabilities, and reached operational BME280, SCD41, SGP30, and SPS30 states during the 61-second
observation. SCD30 continued its expected 120-second initialization gate. BME280 supplied canonical
temperature, humidity, and pressure; SCD41 supplied warm-up CO2; SGP30 supplied TVOC/eCO2; and SPS30
supplied all ten particulate values after its 30-second gate. No sensor raw/poll DEBUG records or system
resource diagnostics were compiled into or emitted by this image.

The `DIAG-SYSTEM-01` acceptance run flashed the five-driver all-project DEBUG image through native USB at
`<serial-port>`. At startup it reported two cores, silicon revision 2, configured 160 MHz, 422,891
bytes total internal heap, and 8,388,608 bytes total PSRAM. The first periodic snapshot reported 11.82%
current/peak internal-heap use, 0.04% current/peak PSRAM use, and 60.71% peak use of the 3,584-byte main
task stack. Its 30,067 ms window contained 553 station cycles, 10,044,302 us total station-cycle wall
time, a 192,824 us maximum cycle, 33.41% station-cycle wall share, and 161 ms maximum scheduler lateness.
The wall share includes waits and logging and is not global or per-core CPU utilization.

The SCD30 acceptance run flashed the five-driver all-project DEBUG image through native USB at
`<serial-port>`; ESP-IDF monitor opened at 576000 on the populated GPIO5/GPIO6 bus.

- SCD41 positively matched serial `<sensor-serial>` at `0x62`.
- BME280 positively matched chip ID `0x60` at `0x76`, fallback instance `<fallback-instance>`.
- SGP30 positively matched manufacturer serial `<sensor-serial>` at `0x58`.
- SPS30 positively matched product type `00080000` and manufacturer serial
  `<sensor-serial>` at `0x69`, advertising ten capabilities.
- SCD30 positively matched text serial `<sensor-serial>`, firmware `3.66`, and deterministic
  instance `<sensor-instance>` at `0x61`, advertising three capabilities.
- The target reported the SCD30 endpoint profile as 50 kHz, 200,000 us SCL wait, and 250 ms transaction
  timeout while the other devices retained their own endpoint settings.
- Canonical BME280 pressure around 986.5 hPa was applied through the common input graph to both SCD41
  and SCD30; absolute humidity continued to feed SGP30 independently.
- Before 120 seconds, SCD30 frames such as 462.775 ppm, 28.840 degrees C, and 37.363% RH appeared only
  as raw `degraded/warming_up` diagnostics while SCD41 remained the canonical CO2 source.
- After the gate, SCD30 became `operational`; valid readings such as 446.723 and 448.988 ppm became
  canonical CO2 with SCD30 provenance because priority 40000 outranks SCD41 priority 30000.
- SCD30 reported no acquisition, input-application, or recovery failure during the observation.

This proves SCD30 positive identity, command/CRC/float conversion, endpoint-specific transport,
startup gating, priority selection, pressure-input routing, and short stable acquisition on the selected
bench. It does not prove sensor accuracy, long-duration stability, final populated-bus recovery, or
assembled-device acceptance.

## Validation record

- `DIAG-SENSOR-ERROR-02`: `./tools/check.sh quick` and the escalated `./tools/check.sh full` pass. Normal
  and ASan/UBSan host suites pass 14/14; formatting, embedded policy, shell syntax, patch whitespace,
  Clang-Tidy, the five-driver integration analyzer, and clean default/no-sensors target profiles pass.
  Target compile-time checks cover the ESP-IDF NACK mappings, while every maintained driver test retains
  a non-zero fake native transport detail through lifecycle/event diagnostics. SPS30 tests cover all four
  specific rejection classes plus index/raw-bit evidence.
- The clean ordinary INFO image is 223,744 bytes versus 219,888 before this task: +3,856 bytes (+1.75%).
  The no-sensors image remains 133,264 bytes, target-composition static RAM remains 23,112 bytes, and the
  ordinary image leaves 79% of the 1 MiB app partition free. It was flashed and observed as recorded above.

- `DIAG-SENSOR-ERROR-01` and `ENG-PARALLEL-BUILD-01`: `./tools/check.sh quick` and the escalated
  `./tools/check.sh full` pass. Normal and ASan/UBSan host suites pass 14/14 with parallel CTest execution;
  formatting, embedded policy, shell syntax, patch whitespace, Clang-Tidy, the five-driver integration
  analyzer, and clean default/no-sensors target profiles pass. Wrapper version/help and explicit generator
  override checks also pass.
- The clean ordinary INFO image is 219,888 bytes versus 215,552 bytes before typed sensor diagnostics:
  +4,336 bytes (+2.01%). The no-sensors image remains 133,264 bytes. Target-composition static RAM is
  23,112 bytes versus 22,872 bytes: +240 bytes (+1.05%). The ordinary image leaves 79% of the 1 MiB app
  partition free and was flashed and observed as recorded above.

- `CORE-PROFILE-CAPACITY-01`: `./tools/check.sh quick` and `./tools/check.sh full` pass. Both normal and
  ASan/UBSan host suites pass 14/14; formatting, embedded policy, shell syntax, patch whitespace,
  Clang-Tidy, the five-driver integration analyzer, and clean default/no-sensors target profiles pass.
  Generated target evidence is `providers=5`, `instances=5`, `endpoints=6`, `sources=21`, and `inputs=3`
  for the maintained profile, with every field zero for no-sensors.
- The clean ordinary image is 215,552 bytes versus 215,120 bytes before this task: a 432-byte increase.
  The no-sensors image remains 133,264 bytes. Exact-profile storage reduces target-composition static RAM
  from 28,336 to 22,872 bytes, saving 5,464 bytes. The focused `debug=system` image is 219,792 bytes,
  4,240 bytes above ordinary INFO, and was flashed and observed as recorded above.
- `CORE-STATION-VIEW-01`: focused `station_model_test`, `./tools/check.sh quick`, and
  `./tools/check.sh full` pass. Both normal and ASan/UBSan host suites pass 14/14; formatting, embedded
  policy, shell syntax, patch whitespace, Clang-Tidy, the five-driver integration analyzer, and clean
  default/no-sensors ESP-IDF profiles pass.
- The clean ordinary image is 215,120 bytes and the no-sensors image remains 133,264 bytes. The ordinary
  image grew by 1,248 bytes from the prior 213,872-byte profile. Target layout evidence reports a 4,112-
  byte `StationModel` in static ownership; `station_model.cpp` contributes 590 bytes of direct object
  code. Target-composition static RAM is 28,336 bytes, 4,112 bytes above the same composition without the
  model. The later ordinary-profile hardware follow-up flashed this image and observed complete
  five-device/16-capability generations.
- A current-source `all` DEBUG rebuild is 232,656 bytes versus 215,120 bytes for ordinary INFO: a 17,536-
  byte or 8.15% increase relative to INFO. INFO uses 20.52% and DEBUG uses 22.19% of the 1 MiB app
  partition, leaving 833,456 and 815,920 bytes respectively. ESP-IDF section attribution reports that
  DEBUG adds 14,572 bytes of flash code, 1,268 bytes of flash read-only data, and 1,681 bytes of total
  DIRAM occupancy; static data plus BSS changes by only 93 bytes. The DEBUG comparison includes all
  project-owned sensor/orchestration call sites and the optional `system` diagnostic owner.

- `DOC-DISTRIBUTION-01`: `./tools/check.sh quick` passes all 13 host executables, the five-driver
  integration contract, formatting, embedded policy, shell syntax, and patch-whitespace checks. A direct
  `git diff --check` also passes. Manual provenance inspection confirms that the notice register covers
  the pinned external ESP-IDF dependency, vendored doctest license/header, and Bosch-derived formulas;
  the Gaia/Aura research references are not copied dependencies.
- `ENG-REPO-HYGIENE-01`: `./tools/check.sh quick` passes all 13 host executables, the five-driver
  integration contract, formatting, embedded policy, shell syntax, and patch-whitespace checks. The
  focused `./tools/check-static.sh` also passes after the long check-pattern literals were split without
  changing their combined values.
- A repository-wide project-text audit passes UTF-8, LF-only, trailing-whitespace, final-newline, and
  non-Markdown 160-column checks. Representative ESP-IDF, CMake, CLion, VS Code, log, temporary, Python,
  environment, and build artifacts match the intended ignore rules. `git ls-files -ci
  --exclude-standard` reports only the already tracked `docs/.DS_Store`.
- `DIAG-SYSTEM-01`: final `./tools/check.sh quick` and `./tools/check.sh full` pass; the latter includes
  13/13 normal and sanitized host tests, formatting, embedded policy, shell syntax, patch whitespace,
  Clang-Tidy, the five-driver integration analyzer, and clean default/no-sensors target profiles.
- The ordinary INFO image remains 213,872 bytes and contains no `system.platform`, `system.resources`, or
  `system.scheduler` event strings. The all-DEBUG image is 219,664 bytes; direct object attribution for
  `system_diagnostics.cpp` is 2,746 bytes with no static data or BSS.
- The all-DEBUG firmware was flashed and its startup and periodic resource/utilization records were
  observed on the reference board at 576000 baud.
- `ARCH-DOC-01`: `./tools/check.sh quick` passes all 13 host executables, the five-driver integration
  contract, formatting, embedded policy, shell syntax, and patch-whitespace checks. The architecture
  guide was compared with the current interfaces, concrete driver headers, and target composition.
- `./tools/check.sh quick`: passes; normal host suite passes 14/14 CTest executables.
- `./tools/check.sh full`: passes; the same 14/14 pass under ASan/UBSan, followed by formatting,
  embedded policy, shell syntax, patch whitespace, Clang-Tidy, the five-driver integration analyzer,
  and clean default/no-sensors target profiles.
- SCD30 protocol/provider/driver tests cover official commands, CRC/float/text-serial/firmware behavior,
  positive/negative identity, configuration mismatch, readiness, atomic frame validation, warm-up,
  freshness, pressure input, all recovery stages, complete failed-to-reprobe timing, unsupported
  maintenance, shutdown, conformance, and static registration.
- Ordinary enabled image: 213,872 bytes; no-sensors image: 133,264 bytes; dependency-closure delta:
  80,608 bytes.
- Direct SCD30 attribution: 5,225 bytes code, 386 bytes read-only data, and 744 bytes static RAM. Shared
  core, Sensirion codec, I2C, and target-composition costs are reported separately.

## Current blockers and limits

- `REQ-I2C-01` remains blocked on the final `Q-HW-005`/`Q-HW-008` timing, clock-stretching, electrical,
  default-endpoint timeout, and software-recovery contract. The working endpoint profiles are evidence,
  not that final common contract.
- Accepted-inventory persistence and explicit new/replaced-device acceptance remain unimplemented;
  `Q-SENS-015` stays deferred to its P1 persistence slice.
- SPS30 manual cleaning/interval control, SGP30 baseline persistence, numeric release budgets, CI, long
  hardware runs, and assembled-product accuracy methods remain outside the completed slice.
- SCD41 enters lifecycle `operational` after its first accepted frame while retaining
  `degraded/warming_up` metric quality; SCD30 and SPS30 retain lifecycle `initializing` through their full
  warm-up gates. The distinction is currently permitted by their accepted profiles but deserves a
  separate consistency review before presentation maps lifecycle state.
- The OLED-like device at `0x3C` remains outside the active headless profile.

## Recommended next action

Run `REQ-ROUND-04` as a focused owner-decision round for the remaining PoC settings/persistence,
reliability, acceptance, and presentation requirements before starting phase 7. Display hardware remains
a separate deferred selection. If implementation should continue without that decision round, perform
the narrow lifecycle-state consistency review already identified above; `REQ-I2C-01` remains blocked on
the final populated-bus electrical/timing/recovery answers.
