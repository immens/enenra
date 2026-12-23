# Early bench measurements, August–September 2026

These runs used earlier assemblies and firmware. See the [hardware profile](../HARDWARE_POC.md)
for current wiring and [Status](../../STATUS.md) for recent evidence. Image sizes below
identify the tested profiles. They are unsuitable for comparing individual driver costs.

## Sensor identification and first measurements

On 2026-08-19 the scanner-enabled firmware was built with ESP-IDF v6.0.2, flashed through the native USB path, and run on the populated GPIO5/GPIO6 bus.

| Address | Scan result | Identification status |
|---|---|---|
| `0x3C` | ACK | Owner-reported SSD1306-compatible OLED, later moved to local-system I2C1 for the temporary output profile |
| `0x58` | ACK | Positively identified SGP30; manufacturer identity response validated |
| `0x61` | ACK | Positively identified SCD30; manufacturer identity and firmware responses validated |
| `0x62` | ACK | Positively identified SCD41; serial response validated |
| `0x69` | ACK | Positively identified SPS30, product type `00080000`; manufacturer identity response validated |
| `0x76` | ACK | Positively identified BME280, chip ID `0x60` |

The SCD41 variant and serial responses passed CRC validation. Eight consecutive periodic samples were observed without a communication or CRC error: CO2 ranged from 771 to 860 ppm, temperature from 28.710 to 29.741 degrees C, and relative humidity from 49.931 to 53.894% RH. These readings establish communication and plausible conversion only; they do not establish product accuracy, warm-up, sampling, quality, or freshness behavior.

The later `SCD41-WALK-01` target run verified the accepted software lifecycle on the same physical
sensor. The uninterrupted common driver/aggregator/evaluator stream initially reported
`degraded/warming_up`; at monotonic time `127918 ms` it changed to `valid/none`, and derived
attention quality changed to `valid` at the same point. The run remained operational without reboot,
I2C error, or source-identity change. This is lifecycle and pipeline evidence, not assembled-device
accuracy evidence.

The subsequent `BOSCH-ENV-01` run used the same GPIO5/GPIO6 bus and a fixed 100 kHz/100 ms bench adapter
for `0x62` and `0x76`. Both SCD41 and BME280 reached `operational` without an acquisition or recovery
event during an approximately 258-second observation. BME280 was selected for canonical temperature,
relative humidity, and pressure; SCD41 remained canonical for CO2. Pressure around 982 hPa was applied
to SCD41 after startup and at approximately 60-second intervals. SCD41 completed its warm-up transition,
and the evaluator reported a valid `temperature_high` attention result from the selected BME280
temperature. This proves the selected two-device data path and input pacing, not final bus recovery,
accuracy, or the identity/support of the other ACK-only devices.

`DIAG-LOG-01` isolated SCD41 DEBUG output while BME280 and the other owners retained INFO.
Device identity, health and state remained separate from canonical and evaluator output.
Both drivers remained operational with unchanged source selection.

The `SGP30-01` run extended the same selected bench topology to `0x58`. CRC-valid identity and feature-set
responses positively identified SGP30; SCD41 and BME280 retained their previous
identities. The driver emitted the first 15 fixed `0 ppb` TVOC / `400 ppm` eCO2 frames only as raw
`degraded/warming_up` diagnostics while remaining `initializing`. It then became `operational`, and TVOC
plus distinct `equivalent_carbon_dioxide` appeared as valid canonical metrics. In the observed stable
stream TVOC varied from 0 to 75 ppb and eCO2 from 400 to 561 ppm; these transient values prove conversion
and routing only, not sensor accuracy or an indoor-air claim.

In the same run BME280 remained the canonical temperature/RH source. The
the evaluator now named `absolute_humidity_magnus_v1` produced approximately 9.7-9.8 g/m3 with BME280 provenance,
and the common driver-input graph applied the first eligible value to SGP30 immediately after
initialization. At the 30-second snapshot SCD41, BME280, and SGP30 were all `operational` with no recorded
acquisition or recovery error. This proves the selected canonical-to-derived-to-physical-driver path and
initial SGP30 lifecycle; it does not prove the final populated-bus electrical/recovery contract, baseline
persistence, long-duration stability, or assembled-device accuracy.

The final 208,160-byte (`0x32d20`) `SPS30-01` all-DEBUG image used the same populated bus and explicitly
launched the ESP-IDF monitor at 115200 baud. CRC-valid product-type and manufacturer-identity responses
positively identified the SPS30. Before the 30-second startup-stability gate, the
driver exposed all ten float outputs only as raw `degraded/warming_up` diagnostics and kept them out of
canonical selection. It then became `operational`; all ten outputs appeared as valid canonical metrics
with SPS30 provenance. One observed frame contained PM1.0/PM2.5/PM4/PM10 mass values
`1.557/1.633/1.633/1.633 ug/m3`, number concentrations
`10.507/12.187/12.233/12.238/12.240 particles/cm3`, and typical particle size `0.506 um`.

The particulate evaluator consumed canonical PM2.5 and PM10 and reported `degraded/warming_window`
while its bounded five-minute window was incomplete. No SPS30 acquisition or recovery event occurred
during the accepted observation. These live values prove command framing, CRC/float conversion,
lifecycle gating, canonical routing, and evaluator integration only; they do not establish sensor
accuracy, five-minute on-device completion, long-duration fan behavior, or final populated-bus
electrical/recovery acceptance.

`DIAG-UART-01` (208,144 bytes, `0x32d10`) used UART0 on GPIO43/GPIO44 and a
576000 baud console and monitor. Native USB Serial/JTAG remained baud-independent.
All four drivers produced INFO lifecycle and DEBUG measurements alongside aggregator
and evaluator records. Sustained throughput was not measured.

The subsequent `SCD30-01` run added the fifth driver without changing the common GPIO5/GPIO6 topology.
The target reported a device-specific profile of 50 kHz, 200,000 us SCL-wait, and 250 ms transaction
timeout only for `0x61`; other endpoints retained their existing configuration. CRC-valid identity and
firmware responses positively identified SCD30 and produced a deterministic internal instance. The configured measurement interval was already two seconds,
so acquisition started without a persistent write or configuration repair.

Canonical BME280 pressure around 986.5 hPa was applied through the common driver-input graph to both
SCD41 and SCD30. Early SCD30 frames, including approximately 463 ppm CO2, 28.84 degrees C, and 37.36% RH,
were retained only as raw `degraded/warming_up` diagnostics. After the 120-second gate, SCD30 entered
`operational`; valid values around 447-449 ppm became canonical CO2 because the maintained product order
prefers SCD30 over SCD41. BME280 remained canonical for temperature and relative humidity. No SCD30
acquisition, input-application, or recovery error occurred during the observed run. This proves the
selected endpoint transport, identity, input, lifecycle, and priority route; it does not establish final
populated-bus recovery, long-duration stability, or sensor/assembled-device accuracy.

## Inventory, status and recovery

On 2026-08-21 the 277,280-byte image enrolled the five identified sensors after the
identity rename and project-only erase. All became operational in the first run (>2 min).
Canonical CO2 moved from SCD41 to SCD30. After reset, generation 1 matched all five.
In 46 s, four reached operational and SCD30 was still warming up. Neither window showed
acquisition, recovery, inventory, watchdog or unexpected reboot faults.

A separate 41 s run with two controllers configured used I2C0 at 100 kHz on GPIO5/GPIO6
and the 50 kHz SCD30 exception. All five matched with the same four operational and SCD30
inside its 120 s gate. No errors appeared. I2C1 was not instantiated.

| Ordinary INFO trial at 576000 baud | Image bytes | Window |
|---|---:|---:|
| `DIAG-SENSOR-ERROR-01` | 219,888 | ~41 s |
| `DIAG-SENSOR-ERROR-02` | 223,744 | ~46 s |

In both runs all five matched, four reached operational and SCD30 was warming up.
All ten SPS30 outputs were valid after 30 s. No acquisition, fault or recovery event
exercised the fault path. The first build also distinguished an unread SPS30 status
(`supported=true`, `available=false`, `device_status_last_error=not_ready`) from an
unsupported operation.

On 2026-09-01 the 1,346,832-byte ordinary image added the SPS30 non-clearing Device Status Register read at a
60-second Measurement-Mode cadence and was flashed through native USB. All five accepted devices reached
`operational`. The first completed periodic SPS30 status read reported `raw_status=0`, `fault_mask=0`, and no
SPS30 acquisition error; the four other maintained drivers exposed the common status capability as unsupported.
This verifies the healthy path and acquisition isolation at one sampled point. It does not reproduce the earlier
correlated SPS30/SCD30 incident or exclude a shorter electrical/mechanical/optical fault between status reads.

On 2026-09-02 the corrected sensor-bus wiring and a controlled rescan produced accepted-inventory generation 2
with six observed and six matched devices and no missing, replaced, or additional identity. The new endpoint was
positively identified as family-level `SHT4x` at `0x44`; its temperature and relative-humidity outputs became the
canonical sources ahead of BME280, and the derived absolute-humidity path applied that provenance to SGP30 through
the existing driver-input contract. This verifies the connected SHT4x family identity, acquisition, aggregation,
and downstream-input path without claiming that the electronic protocol distinguishes SHT40/SHT41/SHT43/SHT45.

## CO2 readiness and pressure commands

On 2026-08-29 focused SCD4x diagnostics established that a long missing-measurement interval was not an ESP32 reset,
an I2C NACK, or a corrupt readiness frame: the SCD41 remained addressable and returned CRC-valid `data not ready`
responses for 750,563 ms while the former lifecycle still reported it operational. A driver-specific progress
deadline then reproduced the condition, entered the bounded wake/stop/reinit/start recovery sequence, and accepted a
new measurement. A subsequent target-only A/B image preserved the pressure-input contract but suppressed the
`set_ambient_pressure` command; it delivered fresh approximately five-second samples for more than five minutes,
past the preceding run's approximately 228-second failure point. This bounded success is not proof that pressure
compensation caused an intermittent event. The device does not expose a safe runtime discriminator between a
sensor-only reset into idle mode and an internal measurement-state stall, so longer/repeated evidence remains needed.

The same run exposed an analogous SCD30 readiness timeout at 65,847 ms while that driver's ambient-pressure update
remained enabled. Its recovery succeeded at 68,863 ms and the new warm-up completed at 189,417 ms. In a second
target-only image, both SCD4x and SCD30 retained their driver-input contracts but suppressed the physical pressure
commands. SCD30 then accepted fresh samples throughout its first 138 seconds and reached operational at 123,867 ms
without recovery; SCD41 also remained fresh. The timing makes pressure-command interaction worth extended A/B
observation, but one differing run cannot exclude an intermittent electrical or internal-device fault, especially
because both runtime pressure-update forms are documented as supported by Sensirion.

## Bus timing and residual errors

On 2026-08-30 the changed-only driver-input image remained continuously powered for 12 h 6 min. SCD41, SCD30,
BME280, and SPS30 retained zero acquisition errors; all five drivers were operational. SGP30 retained 73 recovered
measurement NACKs with native `ESP_ERR_INVALID_RESPONSE`, approximately six per hour over the aggregate interval,
without a lifecycle transition. The pinned manufacturer implementation then exposed a project timing violation: a
physical SGP30 humidity command requires 10 ms completion time, but the running image could retain an earlier measurement
deadline inside that interval. The same host audit found a missing one-millisecond SCD4x pressure-command exclusion and
confirmed SCD30's existing 10 ms exclusion. The target remained on the pre-fix image for a 24-hour comparison; therefore
this evidence motivates the host correction but does not yet validate it on hardware or prove every NACK had this cause.

The same unchanged image reached 24 h 2 min on 2026-08-31 with all five drivers operational. SGP30 retained 174
recovered measurement NACKs (7.240/h); SCD30, SCD41, and SPS30 retained zero acquisition errors. BME280 changed from
zero errors at the 12 h 6 min checkpoint to 50 `invalid_measurement` results (2.080/h), including bounded recovery
episodes. The event ring retained 32 of 91 significant events, while the common boot-lifetime counters preserved the
complete totals. Internal-heap low water was 131,823 bytes, station-pass maximum 46,484 us, and maximum scheduler
lateness 38 ms. This pre-fix evidence neither identifies the SGP30 NACK phase nor distinguishes a Bosch raw-unavailable
sentinel from compensated-domain rejection because the running image predates those diagnostic fields. It motivates the
12 ms Bosch conversion guard and split sentinel status accepted in `DEC-165`; only a subsequent independent run can
test whether either timing correction changes the corresponding boot-lifetime rate.

The corrected runtime-input/transport image was then observed for about 56 minutes before the intended long run was
stopped. SGP30 retained nine recovered `nack/measurement/read` acquisition errors while remaining operational; all
physical absolute-humidity applications reported success, and the other four drivers retained zero acquisition errors.
This localizes the residual error to the `measure_iaq` response boundary rather than the preceding humidity command.
The image used an exact 12 scheduler-ms response deadline even though the timestamp is truncated and captured before
the I2C command transfer. `DEC-167` therefore adds a bounded guard; the short observation motivates that correction but
does not yet validate it.

The first external-power run of the guarded `Aug 31 2026 11:26:25` image recorded another recovered
`nack/measurement/read` at uptime 207.437 seconds. SGP30 remained operational, the next measurement succeeded, no other
driver acquired an error, and retained humidity applications were not adjacent to the event. The 16 ms guard therefore
fixes the scheduler-boundary violation but does not eliminate the physical NACK class. The run remains useful for a
comparable 24-hour rate; further changes require an isolated transport/hardware A/B rather than another assumed delay.

## Indicator and temporary display

On 2026-08-21 a bounded WS2812B probe drove the GPIO47 candidate red and the GPIO48 candidate green. The
single on-board pixel showed green, while GPIO47 produced no visible response. The subsequent ordinary
firmware initialized one pixel on GPIO48, restored the maintained N16R8 partition table after the probe,
loaded accepted-inventory generation 1, reconciled all five devices, and published complete station
models. This proves the mapping and normal output path for this carrier; it does not characterize signal
margin, external pixel chains, enclosure lighting, or long-duration LED behavior.

The first RGB implementation was then reset repeatedly both by the board reset control and by removing
power. The owner observed retained/final amber, a sub-second blue interval, and amber again, but no
perceptible breathing. That negative human-interface result motivated a guaranteed human-visible startup
cue in `DEC-097`. The next revision produced exactly one recognizable breath, but its 100 ms brightness
steps and non-zero starting level remained visible. A later two-breath revision improved the curve, while
its off-to-breath onset still appeared abrupt and its base transition too short. Code inspection found
that pending sensor-discovery waits did not service RGB deadlines; the scheduler now corrects that path.
The August candidate directly indexed 320 physical 8-bit samples per breath at 10 ms spacing and used
fixed physical progress tables at the same cadence. The [December trial](../WORK_HISTORY.md#rgb-transition-trial)
retained the startup table and introduced fractional levels during color transitions (`DEC-225`).

A 35% post-projection master-brightness trial made the limited 8-bit physical levels more visible rather
than less. The open-bench profile then defaulted to the calibrated bright palette (`DEC-114`). With SGP30
physically disconnected, the owner observed the intended cyan recovery followed by double-magenta
accepted-device fault while the amber environmental base remained present without passing through off.
The rapid repetition looked like an urgent alarm rather than a service reminder. A calmer physically
observed candidate was materially better, but the owner selected a final one-pulse/30-second recovery and
double-pulse/60-second persistent-fault cadence. Cold power-up with the accepted SGP30 missing also exposed
startup, environmental-base, and fault timelines interleaving into a confusing sequence. The August
candidate serializes the two startup breaths, first base transition, and any queued overlay; it preserves
400 ms direct overlay edges and begins the queued pattern at phase zero. The 30-/60-second cadence,
serialized cold-start sequence, and directly sampled near-zero behavior still require physical observation
and are not inferred from host timing tests alone.

On 2026-08-21 the 276,512-byte build replaced zero-timeout RMT polling with a
completion callback and lock-free flag. No timeout or RMT error appeared in ~11 s.
Both that build and the 276,128-byte physical-table build matched all five devices
at generation 1. UART observations did not establish visual acceptance.

On 2026-08-21 the temporary SSD1306-compatible OLED was moved to local-system I2C1 GPIO15/GPIO7 and
positively probed at 7-bit address `0x3C` and 400 kHz. The owner physically accepted the eight-row
geometry, stable value/unit columns, evaluator-ranked metric arrangement, alternating header,
and overflow message behavior. That review changed the display-local token vocabulary: `>` now marks an
environmental metric needing attention, while header `!` is reserved for accepted-device fault; metric
quality retains its independent final column. The final 319,280-byte candidate was flashed and verified,
then again probed/initialized the OLED and reconciled all five accepted devices without display, bus,
inventory, watchdog, or reboot failure during the bounded startup observation. This accepts the temporary
development adapter, not the final product display or populated local-system bus.

On 2026-08-22 owner observation corrected the recorded horizontal capacity: the pinned fixed-width 5x7
font advances five pixels, so the panel exposes 25 complete columns (125 pixels), not the originally
calculated 21. The correction expands the message viewport and moves right-edge health/quality symbols;
it does not change the accepted information hierarchy, meanings, timing, or final-display selection.

## Network startup and captive access

On 2026-08-24 the 999,824-byte `network` DEBUG image first composed the ordinary captive/history/Web graph
on the reference target. Initial attempts exposed two real integration faults: ESP-IDF Wi-Fi required its
separate default system NVS to be initialized, and nested system-NVS/netif/Wi-Fi/mDNS startup overflowed
the 3,584-byte ESP-IDF main-task default. The corrected image initialized only the system `nvs` through the
network adapter, retained plaintext project `enenra_data`, configured the lifetime station/main task for
8,192 bytes, and then started the device-specific `Enenra-XXXXXX` AP, DHCP, mDNS, all eight read-only
HTTP routes, the OLED
bootstrap projection, and all five accepted sensor paths without reboot or watchdog failure. The volatile
eight-digit captive passphrase appeared only in the explicitly selected network DEBUG record.

The owner reached `/api/diagnostics/platform` through the captive AP after complete initialization. It
reported 166,515 of 303,771 internal-heap bytes free (54.19% peak use), 4,976 of 8,192 station/main-task
stack bytes free (39.26% peak use), and 2,896 of 6,144 Web-task stack bytes free (52.86% peak use). PSRAM
use remained 0.06%; enabled-feature facts reported the complete five-driver station, network, history,
read-only Web, RGB, and SSD1306 graph with protected storage disabled. This verified captive HTTP
reachability and met the former reserve criterion, since superseded by `DEC-234`. Web mutations,
HMAC provisioning, concurrent six-client limits, final release composition and sustained operation
under `NFR-011` were outside that test.

On 2026-08-25 the 1,000,336-byte image started SoftAP, DHCP and wildcard DNS,
advertised the AP as DNS and registered eight routes with captive fallback.
All five sensors matched and acquisition began without a watchdog event or reboot.
One iOS device opened the portal automatically. Direct access worked and an unknown
path redirected to the main page. Other clients still need a direct-address fallback.
