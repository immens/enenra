# Connected standalone release evidence

Working review for [SRS 0.193](SRS.md#16-release-baseline-and-traceability),
AI-S3 N16R8 PoC, `0.1.0-dev`, 2026-12-29. No release candidate, waiver or owner
approval is recorded. These conditions apply to every row. Update the record against
the selected build and actual assembly before sign-off.

## Local results

- With the [DEC-180 updates](audits/DEPENDENCY_REVIEW_2026-12-29.md#adoption)
  applied to `0d001465`, `./tools/check.sh full --clean --metrics` passed all
  15 stages in an isolated checkout. Both host runs passed 41 test executables. Clang-Tidy
  checked 124 files without reusing results. The gate rebuilt the Web assets,
  verified the ordinary driver composition and reported linked sizes.
  The separate `./tools/check-protected-target.sh clean` also passed. Neither
  image was flashed. The [CI workflow](../.github/workflows/ci.yml) selects
  quick checks on code pull requests and full checks on code pushes to master.
- TEST-016 also failed as expected on three temporary evaluator variants that
  raised the NOx cutoff from 20 to 21, ignored expert priority, or reduced the
  PM10 recovery margin from 5 to 4. The unmodified control passed.
- TEST-015 now checks all 40 source entries and the 17-entry subset, including
  canonical types, units and equivalent ranks. Changing the SCD42 humidity tier
  in a temporary header failed both tests. The catalogue test cannot by itself
  verify the descriptors a physical sensor actually publishes.
- TEST-019 rejected four malformed diagnostic selectors before invoking IDF
  (`all,network`, `wifi,`, `Time`, `wifi,,time`). The host suite checks
  monotonic arithmetic near the representation limit.

### Clean build resources

Each [application slot](../firmware/partitions.csv) holds 4,194,304 bytes.
Each image contained the SHA-256 digest of its corresponding ELF.

| Profile | Image bytes | Free bytes per slot | ELF SHA-256 |
|---|---:|---:|---|
| Ordinary | 1,887,424 | 2,306,880 | `d60030d82e2ceb498322ae17a2343f383393ce7db65579a0a58234c1c0cf07e1` |
| Protected | 1,896,544 | 2,297,760 | `11f2c93baa0f11173a7128b4e160b2189f69d5bb7d55995c3556e428f69bf3cd` |

Each image shrank by 176 bytes compared with the clean builds at `ef85db18`.
The [ordinary build comparison](../CONTRIBUTING.md#build-and-monitor-comparisons)
against `c83e6a60` showed a 174-byte decrease in compressed Web assets to
108,898 bytes on Node 26.15.1. Internal `.bss` (121,286 bytes), internal
`.data` (39,214 bytes) and external RAM (262,377 bytes) were unchanged.
Runtime heap and stack headroom still need measurements under load.

## How to read the matrix

Each inclusive range belongs to its row's ID family. Test numbers refer to
[TEST identifiers](SRS.md#15-verification-and-acceptance). Each row maps to
the checks and remaining evidence in the verification table below. Suffixes
not assigned by this SRS are omitted. UI-040 through UI-042 are prose requirements.
BOSCH-007 and UI-034 are retired. HW-027 retains a build exclusion.

Paths below are relative to [firmware](../firmware/).
`core` denotes [enenra_core](../firmware/core/enenra_core/),
`station` denotes [main/station](../firmware/main/station/) and
`platform` denotes [main/platform](../firmware/main/platform/).
Other components are grouped under [drivers](../firmware/drivers/),
[services](../firmware/services/) and [presentation](../firmware/presentation/).

| Family | IDs | Implementation or inspection boundary | TEST |
|---|---|---|---|
| PROD | 001–003,006–009,011–014 | station, system health, environment summary, display, Web, network service | 005,011,013,021,026 |
| PROD | 010 | [Disclaimer](../DISCLAIMER.md), product and distribution review | 001,024 |
| ARCH | 001–002,005,007,009,011,013,016–017 | Component dependencies, station composition and core interfaces | 001,002,009 |
| ARCH | 003–004,010,012,019,022 | Driver components, Kconfig, capacity definitions and manufacturer review in each driver README | 003,008,012,015 |
| ARCH | 006,008,014–015,028 | Bounded data structures, task placement, station scheduler | 008,020,021 |
| ARCH | 018,020–021,023–027 | Station model, subscribers, configuration, weather service, Web API and trend history | 002,006,007,011,028 |
| HW | 001–005 | Board profile, SDK manifest, platform diagnostics and [wiring](HARDWARE_POC.md) | 004,008 |
| HW | 010–017 | Board profile, ESP I2C bus, station profile and endpoint settings | 004,018,021 |
| HW | 020–021,023,025 | Display, touch, backlight, RGB and board profile | 004,026 |
| HW | 022,024,026–027 | Console, SDK defaults, component selection and USB boot path | 004,008,019 |
| HW | 028 | Bootloader, board reset input and partition selection | 004,022 |
| HW | 029 | Carrier power isolation for the complete display module | 029 |
| HW | 030,033–034 | USB supply, final mechanical and thermal arrangement | 004,023 |
| HW | 041 | Core monotonic clock and system time | 019,028 |
| LIGHT | 001–005 | VEML7700, ambient light, brightness and diagnostics | 003,021,026 |
| DISC | 001–008,013–014 | Sensor registry, driver providers and station discovery | 003,012,014,021 |
| DISC | 009–012,015–019 | Inventory, inventory NVS, station reconciliation and Web confirmation | 006,014,022 |
| DRV | 001–010,012–025,035–036 | Sensor driver, lifecycle, diagnostics, provider contracts and family implementations | 003,009,012,021 |
| DRV | 011,026–034,037 | Core driver inputs, station dispatch and compensation commands | 017,018 |
| SCD41 | 001–007 | scd4x periodic mode, status, pressure and maintenance | 003,012,018,021 |
| SCD4X | 001–003 | scd4x variant matching and source registration | 003,012,015,021 |
| SCD30 | 001–008 | scd30, endpoint pacing, compensation and maintenance | 003,012,018,021 |
| BOSCH | 001–006 | bme280_bmp280 identity, forced conversions and compensation | 003,012,021 |
| BOSCH | 007 | Reserved after SRS 0.119 | — |
| BMP58X | 001–005 | bmp58x pressure and temperature, source preferences | 003,012,015,021 |
| SGP30 | 001–008 | sgp30, absolute humidity evaluator and driver inputs | 003,012,018,021 |
| SGP4X | 001–008 | sgp4x, gas indices, compensation and attention | 003,012,016,018,021 |
| SFA4X | 001–005 | sfa4x acquisition, attention and trends | 003,012,016,021,028 |
| SHT4X | 001–007 | sht4x temperature, humidity and identity | 003,012,021 |
| SPS30 | 001–008 | sps30 frames, fan status, recovery and cleaning | 003,012,021 |
| DATA | 001–012,030–031 | Metric catalogue, driver descriptors and value validation | 002,011,015 |
| DATA | 013–023,026–029 | Metric quality, monotonic deadlines, aggregator and station model | 011,013,019,021 |
| DATA | 024–025 | Absolute humidity evaluator and driver inputs | 010,017,018 |
| MEAS | 001–005,011 | Station cycle, driver deadlines and canonical publication | 019,020,021,025 |
| MEAS | 006–010 | Driver input graph, dependency ordering and pacing | 017,018 |
| AGG | 001–012 | Core aggregator and station source preferences | 013,015 |
| EVAL | 001–006,008–014 | Evaluator graph, state and attention profile | 010,011,016 |
| AQI | 001–021 | Attention, factor selection, rolling windows and profile transaction | 010,016 |
| UI | 001–006,009–011,013–017,021–023,026–030,032–033,037–041 | Display, icons, environment summary, Web status, quality and recovery controls | 006,011,026,028 |
| UI | 008,018–019 | Model handoff, GUI task, panel startup and rendering | 020,021,025,026 |
| UI | 020,024–025,031,042 | Brightness, LCD backlight, RGB and connection reminder | 007,026 |
| UI | 034 | Retired with the temporary display | — |
| CFG | 001–005,009–014 | Configuration registry, NVS, station transactions, brightness and Web settings | 002,006,016,022 |
| CFG | 006 | Bootloader reset and project data partition | 004,022 |
| STORE | 001–003,006–009,012 | Configuration, inventory and credential persistence, project NVS | 006,007,014,022 |
| STORE | 004–005,010 | Station model, volatile trends and event ring | 011,028 |
| STORE | 011 | Partition table, SDK defaults and image sizes | 008 |
| HIST | 001–008 | Trend history, Web streaming, display and Web plots | 006,028 |
| LIFE | 001–008 | app_main, station startup, reset reporting and first model | 004,021,025,026 |
| REC | 001–004 | Driver lifecycle, station watchdog, system health and network recovery | 005,007,020,021 |
| REC | 005–006 | System control, inventory load and storage recovery | 014,022,026 |
| MAINT | 001–012 | Maintenance coordinator, station maintenance, CO2 and SPS30 drivers, Web actions | 003,006,012,021 |
| NET | 001–012 | Network service, ESP Wi-Fi adapter, captive DNS and HTTP listeners | 005,006 |
| TIME | 001–004 | System time, SNTP and POSIX wall clock | 005,019,028 |
| LOC | 001 | System location, configuration and weather service | 002,007 |
| WEB | 001–012 | Platform Web, Web status serializers and bundled Web application | 005,006,028 |
| MQTT | 001–008 | MQTT telemetry and platform MQTT adapter | 007,020 |
| WTHR | 001–019 | Weather service, provider protocols, HTTP response reader and worker | 007,020 |
| SEC | 001–002,004–006,008–009 | Input validation, owner auth, platform Web, bootstrap and redaction | 005,006,007 |
| SEC | 003,007 | Project NVS, protected build and owner provisioning procedure | 007,008,024 |
| DIAG | 001–003,009,011–012,015–017,019–021 | Platform and driver diagnostics, station model, Web and display | 006,011,017,020,026 |
| DIAG | 004–008,010,013–014,018 | SDK log selection, station events and significant event ring | 008,011,019,020 |
| NFR | 001,003–005,007,009–011,013,015–017 | Task and buffer ownership, resource diagnostics, watchdog and recovery | 005,007,008,020,021 |
| NFR | 006 | Manufacturer limits and representation of measurement quality | 001,003,026 |
| NFR | 008 | Deployable image and both application slots | 008 |
| NFR | 012 | Committed configuration and inventory generations | 014,022 |
| NFR | 014 | Build identity, assembly record and accepted inventory | 004 |

## Requirements outside the ID tables

These [SRS](SRS.md) clauses use the same build, result and waiver status as the
linked TEST rows below. The section numbers locate the text without assigning
new requirement IDs. The scope lists and definitions constrain the corresponding
component reviews. Historical notes and examples explain the rules.

| SRS section | Component and verification method | TEST |
|---|---|---|
| 1–2, scope and exclusions | Inspect the disclaimer, release contents, build profiles and component dependencies. Check that the sensor pipeline builds without display or touch code. | 001,008,009,024 |
| 3, data and authority definitions | Compare core types, inventory, and station snapshots with the glossary. Inspect Web disclosure and diagnostic outputs for equal owner authority and secret redaction, including the narrow NET-007 exception. | 006,011,014,019,028 |
| 4, four data flows | Trace raw to derived readings, external weather context, configuration transactions and compensation inputs through station composition and core tests. | 002,007,011,017 |
| 6.1 and 6.3, support matrix | Compare selectable driver profiles and actual probe identities, input directions and outputs with the table. Check Bosch chip IDs and SHT4x family identity separately from physical variant evidence. | 003,004,008,012,015 |
| 6.4, SCD4x operations | Inspect command traces during startup, pressure updates and recovery for calibration or persistent writes. Exercise the explicit maintenance path separately. | 003,012,018,021 |
| 7.1 and 7.4, capability and preference tables | Test driver rejection versus accuracy caveats, units, absolute humidity derivation, preference tiers and source fallback. | 003,010,011,013,015,017 |
| 7.6, derived outputs and profile tables | Replay bands, margins, order, advice and exclusions including the VOC fallback. Compare derived types, caveats, missing coverage and suppressed advice with Web output. | 006,010,011,016 |
| 8, UI-023/025/030/040–042 and related paragraphs | Exercise display projection, reading groups, colors, traces, clock, faults, paging and Back. Compare RGB pulse timing, precedence and reconnect behavior with live panel and indicator trials. | 006,007,026,028 |
| 9.3, history interaction | Inspect history requests while opening, hiding and closing rows. Check time slots, gaps, source changes, quality, band colors and point inspection across pointer, keyboard and touch layouts. | 006,028 |
| 10.1, startup sequence | Compare station startup order with diagnostics and first publication on the recorded assembly. | 004,021,025 |
| 11.2, Web layouts and updates | Exercise first data and refresh timing, the 27 rem group breakpoint, navigation, focus and draft retention. Check forecast selection across refresh and width changes down to 320 CSS pixels. | 006,007,028 |
| 11.3, forecast range | Replay a refresh on and between UTC hours, including completion across an hour boundary. Check cached timestamps, missing slots and coarse provider periods. | 007 |
| 12, LAN trust | Inspect authorization checks on both Web entry paths against the trusted LAN deployment boundary. | 005,006,007 |
| 16, release control | Compare revision history and reserved IDs, check the matrix for omissions or duplicates, and review applicable P0 decisions and waivers before baselining. | 001,024 |

## Verification results and limits

A local pass means the named automated suites ran successfully. It does not certify
every clause in their groups. Host paths below start in [tests/host](../firmware/tests/host/).
Historical board observations apply only to their recorded builds and conditions.
The [delivery plan](../PLAN.md#current-work-queue) tracks pending work.

| TEST | Method and evidence | Result or remaining check |
|---|---|---|
| 001 | Inspect the SRS against this matrix and the [supplementary checks](#requirements-outside-the-id-tables) | Local review of revision 0.193 covered the prose and tables. All 508 IDs mapped exactly once, including 28 TEST entries and two retired rows. |
| 002 | Run core, pipeline, configuration and presentation host suites | Local pass |
| 003 | Run [family tests](../firmware/tests/host/drivers/) for identity, framing, conversion and faults | Local pass including Bosch and SCD30. See 012 for common coverage. |
| 004 | Inspect [board profile checks](WORK_HISTORY.md#ai-s3-board-profile) and exercise the recorded assembly | Confirm final identities, bus timing, pull-ups, power, reset control and recovery on hardware |
| 005 | Network service, captive DNS and [SNTP regression](WORK_HISTORY.md#sntp-profile-switch), [phone trial](WORK_HISTORY.md#local-password-recovery-on-the-captive-ap) | Local pass and earlier AP evidence. Exercise AP-to-LAN handover, profile rollback, SNTP and loss under load on target. |
| 006 | Owner auth, Web status, Web transport and [Web scripts](../firmware/web/scripts/), [recovery trial](WORK_HISTORY.md#local-password-recovery-on-the-captive-ap), [HTTP session limit](WORK_HISTORY.md#mqtt-last-will-and-http-session-limit), [competing writes](WORK_HISTORY.md#configuration-results-for-concurrent-clients) | Repeat recovery under concurrent load and check provisioning on the release build. |
| 007 | MQTT and weather fixtures, [graceful transitions](WORK_HISTORY.md#graceful-mqtt-disable-and-re-enable), [Last Will](WORK_HISTORY.md#mqtt-last-will-and-http-session-limit), [broker recovery](WORK_HISTORY.md#mqtt-broker-stop-and-restart), [short load trial](WORK_HISTORY.md#panel-dma-during-weather-tls) | Live weather recovery, provider review, protected storage and full concurrent load remain open. |
| 008 | [Build checks](../CONTRIBUTING.md#required-checks), [resource report](#clean-build-resources) and [dependency review](audits/README.md#dependency-review-checkpoint) | Both clean profiles passed locally. Repeat for the selected release with assembly, sustained load, security and owner evidence. |
| 009 | Inspect driver test targets and run their fake I2C tests | Local pass without hardware |
| 010 | Replay deterministic evaluator inputs in [pipeline tests](../firmware/tests/host/core/pipeline/) | Local pass |
| 011 | Run core metric, registry, model, aggregator and evaluator tests | Local pass |
| 012 | Run [DRV-022](../firmware/tests/host/drivers/contract/driver_contract.cpp) with injected I²C responses and simulated time | [Local pass](WORK_HISTORY.md#shared-driver-contract) for every sensor provider. Assembly checks remain under 004, 018, 021 and 025. |
| 013 | [Aggregator tests](../firmware/tests/host/core/pipeline/aggregator_test.cpp) and station model tests | Local pass including fallback and missing-device health |
| 014 | Inventory and configuration tests, [physical replacement trial](WORK_HISTORY.md#physical-inventory-change) and 022 | Local pass and earlier physical evidence |
| 015 | [Full and subset catalogue tests](../firmware/tests/host/main/station/source_preferences_test.cpp) | Both passed. Driver descriptors matched the full catalogue in 012. |
| 016 | [Factory and expert decisions](../firmware/tests/host/core/pipeline/attention_contract_test.cpp), [quality, windows and dwell](../firmware/tests/host/core/pipeline/attention_test.cpp), [profile transactions](../firmware/tests/host/core/configuration_test.cpp) and Web status tests | Local pass for all eleven factors, 33 band boundaries, tie priority, advice, reset, invalid generations, rollback and factory restoration. |
| 017 | [Driver input tests](../firmware/tests/host/core/driver_input_test.cpp) and aggregator tests | Local pass for graph validation, input eligibility and pacing |
| 018 | Family command tests, [SGP30 guard](WORK_HISTORY.md#sgp30-humidity-timing) and [SGP41 backup](WORK_HISTORY.md#sgp41-compensation-with-a-valid-backup) | Verify actual compensation application on the selected assembly. A reading alone cannot demonstrate it. |
| 019 | Core smoke tests and diagnostic tag validation above | Local pass |
| 020 | [Monitor](../tools/capture-soak-evidence.py), [resource observations](WORK_HISTORY.md#workload-based-resource-acceptance) and final reconciliation | Agree duration and workload under Q-NFR-011, then run on the assembled station. |
| 021 | Driver, pipeline and storage tests, [I2C delay](WORK_HISTORY.md#adapter-blocking-trial) and [watchdog](WORK_HISTORY.md#station-watchdog-recovery) | Local pass and earlier isolated trials. Repeat startup, loss and recovery on the populated buses. |
| 022 | [Storage interruption trial](WORK_HISTORY.md#storage-interruption-on-target) | Earlier target pass across 92 resets at operation boundaries |
| 023 | Compare airflow and temperature with display off and at maximum | Needs final enclosure, panel and assembly |
| 024 | Review each result, exception and owner decision | No sign-off. Q-SEC-003 is still open. |
| 025 | Observe first valid canonical values at StationModel publication, compare with LIFE-008 | Needs exact final assembly. [Isolated LCD startup](WORK_HISTORY.md#isolated-panel-startup) covers only delayed display startup. |
| 026 | [Panel fault trial](WORK_HISTORY.md#panel-fault-and-recovery-trial), [night check](WORK_HISTORY.md#night-panel-readability) and [brightness](WORK_HISTORY.md#brightness-schedule-and-light-recovery) | Verify diffuser visibility and remaining provisioning journeys. |
| 028 | [Trend service](../firmware/tests/host/services/trend_history/trend_history_test.cpp), display and [Web history tests](../firmware/tests/host/presentation/web_status/web_status_test.cpp) | Rollover, source changes, reset and streaming passed. A manual one-hour correction changed the anchor and left the selected 288-bucket series byte-identical. |
| 029 | Measure module current and demonstrate isolation on the carrier | Needs protected hardware and owner selection under Q-HW-015 |
