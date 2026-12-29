# SGP4x driver

The driver provides paired compensation inputs, the gas index algorithm, device lifecycle
and target registration. The station selects canonical sources and includes the indices in
history, MQTT and Room condition. Under `DEC-173`, a current VOC Index takes precedence over
tVOC. NOx is rated independently. Both assessments have expert profile controls.
SGP41 startup, both indices, paired SHT4x compensation, and SGP30 coexistence are verified on target.
SGP40 physical hardware and long-duration SGP41 learning/stability remain unverified.

Requirements: `SGP4X-001` through `SGP4X-008`, `DRV-036`, `DRV-037`, `DEC-171`, `DEC-173`.

## Manufacturer reference audit

- **Official implementation:** [Sensirion embedded I2C SGP41](https://github.com/Sensirion/embedded-i2c-sgp41)
- **Reviewed revision:** `c9a981ef4a174ae7fbc2ff8b34be5bac3cefdb2b` (2026-09-02)

- [SGP41 datasheet, v1.0 December 2021](https://sensirion.com/media/documents/5FE8673C/61E96F50/Sensirion_Gas_Sensors_Datasheet_SGP41.pdf).
- [SGP40 datasheet, v1.2 February 2022](https://sensirion.com/media/documents/296373BB/6203C5DF/Sensirion_Gas_Sensors_Datasheet_SGP40.pdf).
- [Official SGP41 protocol implementation](https://github.com/Sensirion/embedded-i2c-sgp41/tree/c9a981ef4a174ae7fbc2ff8b34be5bac3cefdb2b),
  reviewed revision `c9a981ef4a174ae7fbc2ff8b34be5bac3cefdb2b`.
- [Official SGP40 protocol implementation](https://github.com/Sensirion/embedded-i2c-sgp40/tree/00b90df363195df6afe3c946b1b89dd6153a23a7),
  reviewed revision `00b90df363195df6afe3c946b1b89dd6153a23a7`.
- [Official Gas Index Algorithm](https://github.com/Sensirion/gas-index-algorithm/tree/12188f5618ca7c68d22252ea7e61bb54830cd168),
  upstream release 3.2.2, revision `12188f5618ca7c68d22252ea7e61bb54830cd168`. The float
  implementation is byte-identical to the previous pin. The header drops C++ linkage guards,
  so the project adapter declares the upstream interface with C linkage.

The protocol references document commands, framing, conversions, minimum delays, raw ranges,
model differences and hotplate constraints. The driver excludes their global blocking HAL.
There was no matching official ESP-IDF 6.0.2 registry component. The third-party
`k0i05/esp_sgp4x` 1.2.7 manages handles and tasks differently and lacks full SGP40 support.

`sgp4x_protocol` implements exact CRC/size checks and typed decoding. Compensation uses both defaults or
a caller-validated pair, rounding only after scaling; source temperature and humidity remain separate
capabilities. Neither address ACK nor shared serial alone establishes the exact model. The one-word
model-command response is checked for exact framing and CRC, not the algorithm's input domain: initial
conditioning may return zero. Only runtime measurement samples pass the separate algorithm-usability gate.

## Gas algorithm ownership

`vendor/` contains the unchanged official **floating-point** implementation and license. The initial
fixed-point candidate was rejected after UBSan found signed overflow in its sigmoid denominator on the
first post-blackout NOx sample (`SRAW_VOC=25000`, `SRAW_NOX=15000`): saturated `exp()` plus fixed-point one
overflows `int32_t`. Do not disable overflow checking or silently patch the adaptive algorithm.

The floating implementation has two 164-byte estimator states (328 bytes total), no heap, bounded work
once per accepted one-second sample, and single-precision math. ESP32-S3 has hardware single-precision
arithmetic; `expf`/`sqrtf` are software-library operations and remain part of final target cost evidence.
The floating implementation uses eight more bytes of state than the rejected version.
The first integration build measured 1,367,200 bytes, up from 1,354,464 bytes before registration.
The 12,736-byte increase covers the whole integration. The linked driver uses 7,915 bytes of code,
458 bytes of read-only data and 1,456 bytes of static RAM. With the `DEC-173` assessment and profile,
the ordinary image measured 1,369,680 bytes (+2,480 bytes). Target timing remains unverified.

The private wrapper rejects invalid raw samples before either estimator runs, does not advance
state on a rejected packet, keeps SGP40 NOx absent, and preserves the official blackout output internally.
The runtime driver suppresses zero indices and assigns quality and lifecycle separately. No tuning,
state persistence, self-test, maintenance, or raw-to-ppb conversion is introduced.

Project formatting/header-documentation checks exclude only the exact upstream directory, preserving
source identity and notices. Host compilation retains `-Werror` except Clang's redundant-comparison-
parentheses style warning for this generated upstream C; ASan/UBSan remain enabled for the vendor code.

## Runtime sequence and timing boundary

Discovery and recovery share the same private positive probe: heater off, serial, model-specific
command/CRC response, heater off, completion delay. A NACK or ambiguous adapter response to the SGP41
command or read permits a single fallback. Identification still requires a positive SGP40 response.
CRC or unrelated bus failures do not identify a model.
Failed recovery never adopts a different serial/model silently.

Startup sends heater-off and waits five milliseconds. SGP41 then conditions for nominally nine seconds;
SGP40 starts ordinary acquisition directly. The first 46 accepted algorithm calls yield no published
index. Non-zero output is operational; accuracy caveats count 5400/21600 accepted one-second samples
independently. Missing/rejected samples neither advance learning nor restart it. Full recovery resets it.
The official algorithm requires raw input at the configured constant interval. Enenra retains the previous
planned monotonic sample slot as its one-second phase, matching FreeRTOS `xTaskDelayUntil()` semantics through
the existing shared scheduler rather than a private driver task. Command/response completion time cannot
accumulate into phase drift. A complete overrun advances arithmetically to the first non-expired aligned slot;
it never replays sensor commands, inserts zero, or runs the estimator in a catch-up burst. The
driver uses fixed storage and bounded O(1) work.

At the nine-second dispatch deadline, 500 ms of lateness is the last allowed transition boundary:
at or beyond it, attempt heater-off immediately instead of measurement. Any failed transition also
attempts heater-off in the same call, before the common retry delay. With a 100 ms transaction timeout,
a normal transition plus failed-command cleanup reserves at most 200 ms of bus calls; the remaining
margin is not a guarantee against CPU starvation, bus failure, or power loss. The station now supplies
fresh per-driver dispatch timestamps, not a pass-start timestamp delayed by previous device calls.
Target acceptance requires checking the loop and endpoint bounds and measuring dispatch lateness.

T/RH updates are cached without I2C and reported as `staged`. Each ordinary measurement rechecks both
canonical observations and carries either both values or both manufacturer defaults. Successful paired
writes advance physical-application evidence even for unchanged encoded values; defaults and failures
preserve historical evidence without claiming a new application. No driver persistence or private task exists.

## Validation and outstanding boundary

`firmware/tests/host/drivers/sgp4x/` checks published CRC/default-command vectors, serial/response lengths,
CRC failures, command-domain endpoints and non-finite rejection, raw-domain rejection, both model shapes,
blackout/reset, and 24000 accepted algorithm steps with interleaved rejected samples. These host
tests do not establish six-hour physical stability or sensor accuracy. Runtime tests
also exercise model identity, response delays, conditioning/error cleanup, staged/physical/default input
behavior, both independent learning boundaries, CRC recovery, replacement rejection, retained native
transport evidence, absolute no-drift phase under delayed completion and failed reads, whole-slot overrun
skipping without replay, saturating deadline arithmetic, and the 1/5/30/300-second recovery progression.
Public registration and canonical projection tests cover both models. History tests check that
VOC and NOx indices occupy separate columns. The MQTT test checks the ID, value and unit for
each index and for SGP30 tVOC. It checks for `accuracy_not_guaranteed` once across the payload.
Host tests, static analysis, Web reproducibility and target checks passed.
The driver flag also gates the vendor sources.

`Q-SGP4X-001` is resolved: the accepted nominal transition is nine seconds, leaving headroom below the
manufacturer's ten-second maximum. Late servicing or a failed transition must attempt immediate local
heater shutdown before recovery. Software cannot enforce a physical deadline during a bus fault or MCU
stall; target latency review remains required. The probe validation correction is flashed and host-gated
for zero/boundary model responses in both variants without weakening runtime sample validation. After
owner inventory acceptance, SGP41 reached operational at 57.28 seconds and supplied both indices with
paired SHT4x compensation; all seven drivers remained operational without acquisition errors at 159 seconds.
The index accuracy caveats still apply during the independently timed learning intervals.
