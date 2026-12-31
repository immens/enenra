# Work history

[Open tasks](../PLAN.md) · [Station status](../STATUS.md) · [Recording rules](README.md#recording-rules)

## 2026-12-31

### Settings write during a scheduled weather request

On the same [ordinary image](#configuration-results-for-concurrent-clients),
one LAN host reused six HTTP/1.1 connections for 45 rounds at uptime
888–933 s. Each round read Station, Overview, Platform, Weather, temperature
history and configuration. Two authenticated writes replaced configuration
reads. The first changed the MQTT interval from 60 to 15 s. Weather reported
`fetching` both before submission and after the matching applied result.
The second restored 60 s. Admission took 692 and 549 ms respectively.
Both updates applied once. Exposed settings and accepted inventory matched
the baseline and a subscriber confirmed fresh retained state and `online`.

All 268 round reads returned 200 with complete JSON (median 200 ms, p95
373 ms, maximum 1,305 ms). Station generations advanced in every round.
All five devices stayed operational with no acquisition errors. MQTT
reported zero publication failures.

Platform samples were at most 2.24 s apart. Minimum sampled free internal
heap was 88,411 bytes before the refresh and 70,547 during it. Free heap
returned to 111,211 bytes after closing the connections. The largest free
block stayed at 31,744 bytes and the SDK regional low-water sum at 40,396.
Minimum free/configured stack bytes stayed at station 4,748/8,192, Web
2,028/6,144, MQTT 3,788/6,144, weather 2,036/6,144 and GUI 2,080/7,680.
This covers overlap with an active request. It cannot establish the exact
TLS allocation peak, protected-storage costs or password recovery behavior.

### Configuration results for concurrent clients

Two browser tabs submitted the same change from the same revision using
the MQTT form and a local API fixture. Delaying the first observer until
the second write finished reproduced a 12 s timeout in the successful tab.
With [per-client results](WEB_API.md#implemented-configuration-transaction),
the same tabs showed saved and revision conflict respectively. Both
refreshed to the saved value. Host tests cover selection, invalid queries,
cancellation, eviction and the latest result without a selector.

The ordinary app grew by 848 bytes to 1,888,272 bytes, including 11 extra
bytes of compressed Web assets. Static internal data grew by 208 bytes.
The running ELF matched `f6668ba1d8b3` after application-only flashing.
All five Web assets matched the build after decompression.

On the station, two of six concurrent Web connections requested the same
MQTT interval change while four read Station, Overview, Platform and Weather.
Both submissions returned 202. Changing 60 to 15 s and restoring 60 s each
advanced the revision once. Both pairs returned one applied result and one
conflict by ID. The first pair was still readable after the second. The
unfiltered route returned the latest conflict. Four invalid queries returned
400 and an unknown ID returned idle. All settings and the accepted inventory
matched the baseline. At uptime 139 s all five devices were operational with
fresh readings and no acquisition errors.

### Settings writes with six Web connections

Ordinary ELF `b28e98fbbaf6` on AI-S3 N16R8, five devices, MQTT connected
and weather ready. One LAN host reused six HTTP/1.1 connections across
58 rounds at uptime 1,823–1,885 s. Each round launched reads of Station,
Overview, Platform, Weather, temperature history and configuration together.
After ten control rounds an authenticated PATCH replaced the configuration
read to change the MQTT interval from 60 to 15 s. After 36 rounds at 15 s,
two concurrent PATCH requests replaced the last two reads to restore 60 s
from the same revision. Ten more read rounds followed.

All 345 round reads returned complete JSON (median 202 ms, p95 415 ms,
maximum 1,230 ms). All three submissions returned 202 in 716, 587 and
1,242 ms. Separate operation and configuration reads confirmed revision 76
at 15 s and a single advance to 77 at 60 s. Only the latest result remained
visible after the competing writes, a matching `revision_conflict`. The
[two-tab regression](#configuration-results-for-concurrent-clients) confirmed
the resulting timeout and verified the fix.

On each change a subscriber saw `offline`, `online` and fresh state.
The next state intervals were 15.1 and 15.1 s, then 60.1 s after restore.
Settings and accepted inventory matched the baseline. Publication failures
stayed at zero. Station generations advanced each round, maximum age 206 ms.
All five devices stayed operational with no acquisition errors.

Platform samples were at most 2.04 s apart. Minimum free internal heap
was 90,439 bytes in control rounds and 89,247 across the run. Free heap was
110,627 bytes 57 s after the last round. The largest block stayed at 31,744
bytes and the SDK regional low-water sum at 42,116. Minimum free/configured
stack bytes stayed at station 4,748/8,192, Web 2,024/6,144, MQTT 3,756/6,144,
weather 2,036/6,144 and GUI 2,280/7,680. Sampling can miss transient allocations.
The [scheduled request trial](#settings-write-during-a-scheduled-weather-request)
later exercised writes during a weather refresh.

### Graceful MQTT disable and re-enable

On ordinary ELF `b28e98fbbaf6`, two authenticated Web API updates changed
only `mqtt.enabled`. Both completed with `applied`. Mosquitto recorded a
disconnect and a new connection. A live subscriber saw QoS 1 `offline`,
then QoS 1 `online` about three seconds later and a fresh QoS 0 state.

While disabled, a new subscriber received retained `offline` and state
generation 76050 while the station reached 78126. After re-enable the
retained pair was `online` and generation 78163 with 16 metrics and five
devices. Wi-Fi stayed connected and publication failures stayed at zero.
The settings revision advanced from 73 to 75. All exposed settings and
the accepted inventory matched the baseline.

## 2026-12-30

### MQTT Last Will and HTTP session limit

Restored ordinary ELF `b28e98fbbaf6` by flashing the application only.
The running digest matched. Settings revision 73 and inventory generation 4
with five accepted devices were unchanged.

With the broker running, a USB reset interrupted the station without an
MQTT disconnect. The station stayed in the ROM loader. A subscriber saw
QoS 1 `offline` about 64 s after reset. A new subscriber received retained
`offline` and the previous retained QoS 0 state. The interval depends on
when the broker last heard from the client. The first reset out of the
loader did not restore LAN access. An esptool watchdog reset started the
application. The subscriber saw QoS 1 `online` followed by a fresh state
from the new boot. Both were retained. [Graceful disable](#graceful-mqtt-disable-and-re-enable)
was checked separately.

With six persistent HTTP/1.1 connections after complete Station reads, a
seventh read returned 200 in 264 ms and displaced the first idle connection.
Refreshing the first before admitting the seventh displaced the second
instead (86 ms). All six remaining connections served another complete
response in each run. After releasing one slot the displaced client retried
successfully. This covers idle session eviction, leaving concurrent writes
and busy-handler responses open. All five Web assets matched the local build
after decompression. HTML revalidation returned 304.

At uptime 136 s all five devices were operational with zero acquisition
errors and successful reads within the last second. MQTT reported one
connection and zero publication failures. A new subscription returned
the same generation as the station's latest send with all 16 metrics.
CO₂, VOC and NOx carried `accuracy_not_guaranteed`.

### MQTT broker stop and restart

On ordinary ELF `b28e98fbbaf6`, two Mosquitto stops interrupted MQTT for
about 386 and 395 s. Web Diagnostics showed the disconnect, automatic retry
and suspended publication. Across 217 offline samples the last sent generation
stayed fixed during each outage while station generations advanced. Wi-Fi
stayed connected, time remained valid and all five devices reported zero
acquisition errors.

The station reconnected about 4 and 8 s after broker startup. Each time a
new subscriber received retained `online` at QoS 1 and a fresh state at
QoS 0 with 16 metrics from five devices. Settings revision and accepted
inventory were unchanged. The [Last Will trial](#mqtt-last-will-and-http-session-limit)
used a running broker.

During the repeat at 0 lx with Poor active, the owner found the
[RGB reminder](#shared-connection-reminder) smooth in person. The red
channel looked slightly abrupt without the diffuser. Recheck it with
the intended diffuser before adjusting the palette.

### LAN discovery and concurrent reads

Ordinary ELF `b28e98fbbaf6` on the AI-S3 N16R8 prototype, five accepted
devices, MQTT and WeatherAPI enabled. Uptime advanced from 2,037 to 2,791 s.

The station's advertised mDNS name resolved to its LAN address. Requests by
name returned the Web page and the same running ELF as direct IPv4 access.
All eight history metrics with samples returned ordered five-minute buckets
in the advertised units. The two completed buckets in each three-bucket query
matched the corresponding full series.

Between load runs, two HTTP clients on one host polled Status by name and Diagnostics by IPv4,
closed both connections for three seconds and resumed with the previous ETags.
Both 44-second passes completed, with 130 HTTP 200 and 174 HTTP 304 responses
in total. All 88 Station generations advanced and the oldest snapshot was
181 ms old. This exercised client reconnection on a working LAN.

Each load run reused six HTTP/1.1 connections for concurrent reads of Station
twice, Overview, Platform, retained temperature history and Weather. Rounds
paused for one second after completion. Times include reading the response body.

| Run | Rounds | Reads | Median / p95 / max (ms) | Minimum sampled free internal heap (bytes) |
|---|---:|---:|---:|---:|
| Control 1 | 47 | 282 | 289 / 429 / 493 | 97,039 |
| Control 2 | 47 | 282 | 307 / 438 / 580 | 92,087 |
| Scheduled weather refresh | 46 | 276 | 312 / 434 / 576 | 74,335 |

All 840 reads returned HTTP 200 with complete JSON. WeatherAPI returned 200
at uptime 2,718 s with six forecast records. Each run saw a new local MQTT
send. Disconnect and publication failure counters stayed at zero. QoS 0
leaves broker receipt unconfirmed. All five devices remained operational
with zero acquisition errors. Both Station reads reported 16 metrics in
every round. The settings revision and accepted inventory were unchanged.

Platform samples taken each round and about every 20 s between runs showed
a largest free internal block of 31,744 bytes. Free internal heap returned
to 108,543 bytes 35 s after closing the final sockets. The SDK regional
low-water sum fell from 42,472 to 41,352 bytes during the refresh.
Minimum observed free/configured stack bytes were station 4,748/8,192,
Web 2,016/6,144, MQTT 3,756/6,144, weather 2,036/6,144 and GUI 2,032/7,680.
Sampling can miss short allocations. Peak writes, outages, protected storage
and sustained operation remain open under NFR-016.

### Web bundle on the station

Flashed only the ordinary application with the DEC-180 updates. The running ELF digest
matched the local incremental build. The settings revision, inventory generation
and five accepted devices were unchanged. All five gzip responses matched the
embedded arrays byte for byte (108,898 bytes). The old HTML ETag returned 200
with the updated page and the current ETag returned 304. Fingerprinted assets
retained immutable caching.

An open LAN tab reconnected after restart. Reloading it showed fresh readings.
Selecting an interval in the daily temperature chart showed the mean, range
and sample count. Diagnostics and Settings loaded, and the hourly weather
details expanded on return to Status. No settings were submitted.

After warm-up, Diagnostics showed five operational devices with fresh samples
and no acquisition errors. MQTT connected and weather was fresh. SCD30 reported
about 169 ppm before the flash and 146–148 ppm after warm-up on the new build.
Status showed limited accuracy as specified by SCD30-005. This check covered
presentation only. No reference measurement or calibration was performed.

## 2026-12-29

### Shared driver contract

The [TEST-012 suite](../firmware/tests/host/drivers/contract/) ran the same
DRV-022 checks on nine production providers and 14 model profiles. With a
simulated I²C bus and clock, each driver produced its declared outputs without
optional inputs. Together they covered all 40 catalogue entries exactly once.
The suite checks input rejection, pacing and application, then injects a malformed
frame, a timeout and a NACK. It verifies diagnostics, recovery, compensation
reapplication, shutdown and a fresh instance without inherited input state.

Two temporary SGP30 variants failed as expected. One hid its input descriptor
while degraded. The other reused cached humidity after reinitialization. The
unmodified control passed. Physical acquisition and recovery still require
the recorded assembly.

### SNTP profile switch

For NET-005 a host probe used the pinned lwIP `sntp_stop` and `sntp_dns_found`
functions with a simulated resolver and send counter. A delayed success from
the previous profile reached the send function once after restart. With the
[adapter](../firmware/main/platform/network/sntp_dns.cpp) the old callback made
zero sends and the current one made one. No network traffic was sent.

The [regression](../firmware/tests/host/platform/sntp/sntp_dns_test.cpp) covers
stop, restart, reused names, stale failures, synchronous resolution and recovery.
In a nested failure callback the same name previously queued another request.
It now returns `ERR_VAL` to select the SDK retry timer. A different name still
starts immediately.
The ordinary ESP32-S3 map links the adapter from lwIP SNTP only. Its lookup
state occupies 52 bytes of BSS. The image grew from 1,887,344 to 1,887,600 bytes.
Physical network transitions remain part of TEST-005.

### AI-S3 board profile

For HW-003 the ESP32-S3 compiler accepted the [PoC wiring](HARDWARE_POC.md#verified-carrier-constraints)
with the default pull-ups and with both disabled. A compile-only check used
the flags for `app_main.cpp` and changed the sensor SDA in a temporary copy
of the profile. GPIOs 6, 8, 18, 42 and 48 collided with other assignments.
GPIOs 0, 19, 22, 35 and 43 were unavailable. All ten builds failed the wiring
assertion. The compiler also rejected a reset pin change, 8 MiB flash and
40 MHz PSRAM. These checks cover configuration, not physical operation.

### SGP30 humidity timing

The host regression for SGP30-007 dispatched at 995 ms and simulated an 8 ms
write. The old driver scheduled measurement at 1005 ms, only 2 ms after
completion. With the bus completion timestamp, the driver issues no command
at 1012 ms and starts measurement at 1013 ms. An instantaneous write still
allows measurement at 1005 ms. These are simulated bus timings.

## 2026-12-27

### Source publication

The GitHub ZIP for `7477abe1` built on macOS with ESP-IDF 6.1.1 and all ten
drivers. All 39 host tests passed in both normal and sanitized builds.
The SDL simulator passed its navigation check.

Gitleaks 8.30.1 scanned 252 commits across the current and previous histories
and eight CI logs. Only three Open-Meteo field names matched. Screenshots
and metadata showed no private deployment details.

[LICENSE](../LICENSE) matches GitHub's GPLv3 template. The [weather terms review](../README.md#license)
covered source distribution with weather disabled by default, without keys or provider data.
See the [disclaimer](../DISCLAIMER.md).

## 2026-12-25

### Weather summary interaction

Tap anywhere on the current weather summary to open details. The source link sits
beside the update age. At 390 px the collapsed section shrank from 327 to 297 px.
Chromium fixtures covered hover, keyboard focus, tap, independent hour
selection and long provider and condition names at widths from 320 to 1440 px.

USB app flash replaced `3e8eee02fd42` with ordinary ELF `6bbae45905f9`.
The image grew by 144 B to 1,887,200 B. Embedded Web assets grew by 149 B
to 109,072 B. Web checks and both asset builds passed. All five LAN assets,
settings revision 73, non-secret values and six accepted identities matched.
At 125 s all six sensors were operational with samples under a second old.
Time and MQTT were live. The first request timed out after HTTP 200 and
the next two weather attempts also timed out. At 320 and 1440 px the source
remained visible without an empty details control. Chromium used the installed
assets and a synthetic weather response at 320, 390 and 1440 px to verify the
populated layout.

On a later boot of the same image, current conditions and six forecast hours
were fresh at 50 s. Chromium on the LAN matched the provider name and URL,
temperature and six timestamps to the live response at 320, 390 and 1440 px.
Touch emulation kept current details open while selecting each hour. Desktop
hover and keyboard focus left the panel height unchanged. Desktop WebKit
checked the current summary at 390 and 1440 px. No physical phone was used.

### History comparison and weather tooltips

USB app flash replaced `37956d60eb9e` with ordinary ELF `3e8eee02fd42`.
The image grew by 752 B to 1,887,056 B. Embedded Web assets grew by 753 B
to 108,923 B. Web checks and both asset builds passed. All five LAN assets
matched the build. Settings revision 73, non-secret values and six accepted
sensor identities matched the pre-flash snapshot.

Chromium fixtures at 320, 390, 640, 820 (touch), 1024 and 1440 px covered
three simultaneous rows, shared five-minute selection across gaps, independent
touch controls and weather details. A separate run covered per-row retry,
hidden and visible transitions, a 304 and expiry of the last retained sample.
On the station at 390 and 1440 px, Chromium opened temperature, humidity and
pressure with one full read per row. The three desktop markers aligned. Weather
details left the desktop panel height unchanged and expanded inline on touch.
Desktop WebKit verified keyboard inspection and weather details at both widths.
At 125 s all six sensors were operational with samples under two seconds old.
Time was valid, MQTT was connected and six forecast hours were available.
The restart cleared RAM history, so the full-day test used synthetic data.

## 2026-12-22

### Web branding rebuild

The owner accepted the Web changes. Ordinary ELF `37956d60eb9e` measured 1,886,304 B
(+16 B over `fde1acc91f78`). Both logos matched the revised SVG. All five LAN assets
matched the build (108,170 B compressed). Preview widths of 320, 390 and 639 px showed
the mark, while 640, 1024 and 1440 px showed the horizontal logo. Navigation back to
Status worked from Settings and Diagnostics in preview and on the station (390/1440 px).

After USB reconnection and the app-only update, the ELF matched. Settings revision 73,
public values, password protection and six identities at generation 3 survived. At 130 s
all six sensors were operational with zero acquisition errors and all 17 readings under
two seconds old. Time, MQTT and weather were live.

## 2026-12-21

The five app-only updates below preserved settings revision 73, public values and six accepted
identities. All five LAN assets matched each build. Sizes and changes are in bytes, relative
to the preceding build starting with `140594856edc`.

| Change | Ordinary ELF | App (delta) | Web gzip (delta) | Uptime / age of all six sensors |
|---|---|---:|---:|---|
| Forecast | `fde1acc91f78` | 1,886,288 (+624) | 108,150 (+614) | 130 s / <1 s |
| Weather wording | `2718e9518066` | 1,885,664 (+32) | 107,536 (+35) | 176 s / <2 s |
| Diagnostics | `c8c5d26820df` | 1,885,632 (+16) | 107,501 (+12) | 129 s / <2 s |
| Settings | `1f0a01d004d9` | 1,885,616 (+864) | 107,489 (+866) | 124 s / <1.6 s |
| Navigation | `2d5bf01e4879` | 1,884,752 (+2,000) | 106,623 (+2,007) | 126 s / <1.1 s |

All six sensors were operational, time was valid and MQTT connected at each check.
Weather was ready except on the Diagnostics build.

### Compact weather on Web Status

Chromium fixtures covered six hours at 320, 390, 768, 1024 and 1440 px,
missing periods, stale and expired sections, missing fields and both
precipitation interval conventions. On the station, Chromium opened and
closed current details and individual hours at 320, 390 and 1440 px.
At 390 px the section was 327 px tall with all six hours visible.
In a simulated refresh, select the fourth hour and open Details. Remove the
first record, then remove the selected time. Chromium kept the same UTC hour
after the first refresh and closed its panel after the second. Details stayed open.
Desktop WebKit verified expansion and collapse on the station at 390 and
1440 px. The first wide run missed the initial readiness check and passed on retry.

### Weather result wording

Chromium checked the smaller Room condition heading and simulated timeouts with and
without an HTTP status. Weather recovered on `c8c5d26820df` before the update. A timeout
after HTTP 200 recurred on the next image and automatic retry succeeded. The wording
changed. The cause remained unknown.

The initial compact weather prototype used example data.
The six hourly slots fit without horizontal scrolling at five widths from
320 to 1440 px in Chromium.

### Status and live diagnostics

Chromium fixtures at 320–1440 px covered equal PM ratings with one highlighted
label, neutral values, a lost connection and alignment across all six assessment
cards. Simulated failures, a 304 and a slow inventory response covered retry,
visibility and cancellation. Desktop WebKit checked the station at 390 and
1440 px, including logo navigation back to the top of Status.

On the station Chromium recorded two sequential four-request cycles with
a 10.15 s gap from the first events request to the next platform request.
No detail request followed in the 10.8 s after collapse. Weather failed twice,
most recently with a timeout (detail 28683, HTTP 200).

### Responsive Settings on the station

Chromium exercised all eight Settings rows at eight widths from 320 to
1440 px, including both sides of the 1024 px layout change. Setup links
used simulated responses. On the station, Chromium checked 390, 1024 and
1440 px and retained a Wi-Fi draft across section changes and resizing.
Desktop WebKit verified the logo and form position at 390 and 1440 px.
These checks did not submit settings or exercise a physical phone.

### Web navigation on the station

Chromium tested the [expandable rows](DECISIONS.md#web-navigation-and-disclosures-dec-250)
at 320, 390, 768, 1024 and 1440 px. Simulated faults and setup states covered
sensor focus across a refresh, an empty network, a long SSID and both setup
shortcuts. On the station, Chromium at 390 and 1440 px retained the Wi-Fi
draft across collapse and deferred platform reads until Technical details
opened. A focused sensor row stayed open across an overview refresh and
responded to Enter and Space. Desktop WebKit at 390 px checked the navigation, icons, sensor and
password rows and Expert. No form was submitted or AP handover repeated.

### Web asset caching

In the initial trial, Chromium loaded both the ICO and PNG icons from the station
and both matched the Web build. The shared SVG build (`140594856edc`) replaced
that trial (`2917d54f2956`). The image shrank by
8,928 B and the gzip assets by 9,150 B. All five LAN resources matched
the reproducible build. A matching HTML validator returned 304 with no
body and a stale one returned 200. Chromium (1440 px) transferred zero
JS, CSS and sprite bytes on the second visit. WebKit (390 px) rendered
all 16 Status symbols on both visits.

A separate local WebKit test counted one sprite download for six symbols
and none on the second visit. Switching to a build with only the site icon
changed fetched HTML and the new SVG. This client requested HTML without
a validator. The station API retained its existing cache policy.

The first post-flash scan missed SCD30 and the weather provider request
failed. A USB restart of the same image restored six matches and weather.
Settings revision 73 and accepted identities were unchanged. The cause
of the initial discovery miss was not established.

### Local password recovery on the captive AP

LOCAL-RECOVERY and WEB-CAPTIVE-SCOPE. Temporary ELF `2a4f75faf577` used a
separate, initially blank 32 KiB area for settings, password and inventory.
The owner read the AP credentials and address on Network → Wi-Fi setup.
The phone opened the portal automatically. With the unset-password warning
visible, the owner saved Fixed Medium, then set a test device password.
The warning disappeared. Inventory generation 1 had six matches.

With one phone polling Status, the owner held the panel control for about
four seconds, released it and tapped Remove password. Both the panel and
the open page showed the warning without a manual refresh. Reloading Settings
kept the warning and offered Set device password. After a USB restart and
reconnection, the owner confirmed the warning, Fixed Medium and six matches
at generation 1. An HTTP request to a different host (`enenra.test/check`)
redirected to the displayed station address and opened Status.

This covers the local confirmation and warning with one active browser
(SEC-009, part of TEST-006). The test profile had no LAN credentials.
It did not exercise AP-to-LAN handover or peak traffic.

After restoring ordinary ELF `0fe4a6f2408a`, the operator verified the
partition map and application header, erased only the temporary area and
checked that it was blank. LAN diagnostics confirmed password protection,
the original public settings and revision, and the same six accepted
devices at generation 3. At 130 s uptime all six were operational with zero
acquisition errors. All 17 readings advanced between samples 2.2 s apart.
MQTT was publishing and weather was ready.

### Password warning in the browser

LOCAL-RECOVERY. In Chromium at 390 × 844 and 1440 × 900, the bundled Web UI
initially hid the warning. A simulated System poll changed authority from
configured to open with a new ETag. The warning and Set password appeared
on the open Status page within 1.3 s in both runs. The warning remained on
Settings, on return to Status and after reload. The fixture used a captive
setup hint and returned 503 for unrelated data. It exercised no password
operation, live AP or concurrent traffic.

### Storage interruption on target

TEST-022 passed on ESP32-S3 with ESP-IDF 6.1.1. Temporary ELF `21a47b7bf99e`
ran the production repositories and NVS adapters with synthetic records on a
separate 32 KiB partition. The live partition table matched the build. Both
the test area and an adjacent 4 KiB results sector were blank before use.

| Transaction | Previous or absent | New | Total |
|---|---:|---:|---:|
| Enroll six devices | 10 | 7 | 17 |
| Replace six with five | 9 | 8 | 17 |
| Restore six in the reused slot, with page reclamation | 13 | 12 | 25 |
| First settings record | 9 | 4 | 13 |
| Replace both settings, with page reclamation | 13 | 7 | 20 |

Recreate the same starting records before each cut. Keep a complete record
of the other type alongside the one under test. Change both a boolean and a
768-byte payload for settings. For the two reclamation cases, use repeated
updates to unrelated keys to fill seven pages, leaving too little room for
the next record. Require an actual erase in each of these transactions.

Advance the reset by one operation per run. Linker wrappers called
`esp_restart` before `nvs_set_blob`, after each successful partition write,
raw write or erase, after the set and commit calls and after each inventory
verification size or data read. End each series with a reset after the
repository reported success. On boot, reopen NVS and compare the entire
record, generation and unchanged companion against the fixtures. Require
the previous state before writing and the new state from successful
`nvs_set_blob` onward. All five sequences were contiguous. All 26 resets
from successful set onward recovered the new generation. No mixed record
or lost companion occurred. Counts describe chosen cuts, not probabilities.

The [host tests](#physical-inventory-change) also cover unsuccessful calls.
The settings regression changes two fields together and checks both after
reopening storage. These tests cover transaction boundaries. Power loss
within a flash program or erase pulse was not exercised (NFR-012).

The test NVS was blank after the last run. The separate results sector
matched the saved report byte for byte before erasure. Readback confirmed
that both temporary areas were blank.
Ordinary ELF `02c2e05ce84d` loaded settings revision 73 and inventory
generation 3 with all six original identities.

### Physical inventory change

INVENTORY-TARGET (DISC-018/019, NFR-005). With power removed, disconnect
SHT4x and start the station. Generation 1 retained all six identities and
reported one missing device. After Web rescan, all five matched sensors had
successful reads within the last second while the proposal was pending.
Accepting it produced generation 2 with five matches. After reconnecting
SHT4x with power off, ordinary boot still showed only those five. Rescan
found the original SHT4x as the sole addition. Temperature still came from
BMP58x and humidity was unavailable during warm-up. Accepting the proposal
triggered a software restart into generation 3. SHT4x supplied both readings.

The removal timing was lost during USB collection (ELF `0e2d65d2f11e`,
USB reset observed). For the return, temporary ELF `9339f1256db0` carried
durations across software restart in RTC memory and reported them
via Platform. [InventoryRepository::commit](DECISIONS.md#adapter-blocking-limits-dec-249)
took 20,269 µs including verification of both slots. From the last station
watchdog checkpoint to just before `esp_restart` took 137,988 µs including
the commit and restart delay. This single successful transaction met the
five-second limit. Page reclamation and worst-case latency remain unmeasured.
Ordinary ELF `4d391204015e` loaded the original six identities at generation 3
and unchanged settings revision 73. At 130 s all six drivers were operational
with zero acquisition errors. All 17 readings were at most 2.11 s old.
CO2, VOC, NOx and HCHO still carried `accuracy_not_guaranteed`. MQTT
publication advanced and weather was ready. No trial code remains.

For TEST-022, host tests reopen the stored bytes after injected timeouts
and failed verification reads of either slot for enrollment and replacement.
They compare complete multi-device inventories. A truncated third generation
in the reused first slot fell back to generation 2. See also the [SDK write
experiments](#inventory-write-uncertainty). No live write was interrupted.

## 2026-12-20

### Isolated panel startup

LCD-STARTUP. On the six-sensor station, temporary ELF
`a75a8b15fd93` delayed the startup task twice for ten seconds. Repeat with
`vTaskDelay` under the LVGL lock just before `lvgl_port_add_disp` and once on
entry to the first `wait_for_pixels` call. Track USB timing and poll Station
and Platform. The trial used an 800 ms station wait. HTTP returned generation
339 at 5.555 s, 631 at 9.458 s, 764 at 12.202 s and 1166 at 20.191 s. The
panel task finished at tick 2102 (100 Hz) with 1,596 of 6,144 stack bytes
remaining. The GUI task appeared in the first completed diagnostics window.
No reset occurred. The delays model blocked waits. They do not prove survival
of a wedged MCU SPI peripheral. ESP-IDF polling commands can still starve an
idle task if the controller never finishes.

The ordinary build allows 1,200 ms for the usual startup path, including
the first render. This avoids flagging the roughly one second observed with
injected sleeps subtracted. The UI-018 deadline remains five seconds. The
owner confirmed live readings and swipes between Status and Devices on
`238aa587fd1b` before the timeout lifetime fix. Card-present startup remains
SD-STARTUP-01.

Temporary ELF `c3d63290c0d1` used the final wait and wrapped `lv_init` at link
time to delay the real call by 7.5 s. The port timed out after five seconds.
At 12 s the test found `lcd_start` suspended with its notification pending.
Station advanced from generation 417 at 6.559 s to 1186 at 21.300 s without
the panel. No second registration, task deletion or MCU restart was needed.

Compared with `d49fd07331eb`, ordinary ELF `efdae26ab145` adds 592 image
bytes (1,881,888 B, 2,312,416 B remaining per slot) and 6,272 linked internal
RAM bytes. The fixed startup stack accounts for 6,144 B of that increase.
At 133 s all six sensors were operational with zero acquisition errors,
17 readings were fresh, MQTT was connected and weather ready. Settings
and accepted inventory matched the baseline.

An initial six-connection trial lost a socket while a separate startup
monitor also polled the station. With that monitor stopped, all 72 reads
in 12 rounds of the [six-connection workload](#six-web-connections) used
the same sockets at 139–156 s. Responses took 47–479 ms. Minimum sampled
internal free heap was 100,203 B and the largest free block stayed at least
31,744 B. The SDK low since boot was 42,624 B. Stack minima in bytes were
4,764 station, 2,564 GUI, 2,020 Web, 2,036 weather and 3,852 MQTT. This
short check did not establish peak overlap with TLS or sustained reserve.

### Adapter blocking trial

For [DEC-249](DECISIONS.md#adapter-blocking-limits-dec-249), temporary ELF
`a8cff0e78ddc` ran the ordinary scheduler and watchdog. From uptime 25 to
37 s, substitute a FreeRTOS delay of twice the configured wait followed by
`IoStatus::timeout` for each station I2C transfer (500 ms for SCD30, 200 ms
otherwise). Leave touch and the physical buses alone. Count successful
publications during the fault and measure their spacing from the preceding
checkpoint through the first publication at or after 40 s.

USB recorded 35 injected failures across six environmental sensors and VEML7700.
The station published 41 generations during the fault. The maximum measured
gap was 1,723,706 µs. No reset occurred. All six sensors reported three
acquisition errors each and recovered without intervention. At 194 s all
17 readings were fresh. This exercises cumulative waits and driver backoff.
ESP-IDF 6.1.1 uses separate waits for bus ownership, commands
and completion, so doubling the timeout is a test load, not a worst-case bound.
Discovery checks in per completed endpoint. Sensor warm-up and recovery delays
are scheduled across passes.

Loading accepted inventory from NVS took 4,584 µs on this boot. No write or
erase was requested. Measure commit latency separately on the planned inventory
change. Runtime display updates overwrite one-slot queues. Prior trials covered
a [paused consumer](#inventory-continuity-and-audit-bench-checks) and a
[failed touch read](#touch-fault-and-connected-reserve-follow-up).
During startup both `lvgl_port_add_disp` and the station's UI setup use
`lvgl_port_lock(0)`, which waits indefinitely before station supervision
begins. The first synchronous refresh (`lv_refr_now`) can also wait for
SPI bus access or transfer completion without a timeout. These are source
findings. The trial did not stall panel setup.

After removal of the instrumentation, ordinary ELF `d49fd07331eb` ran with
unchanged settings and accepted inventory. At 133 s all six sensors were
operational with zero acquisition errors and all 17 readings were fresh.

### Station watchdog recovery

Repeated the [station pause](#station-progress-while-http-responds) with
[DEC-248](DECISIONS.md#station-progress-watchdog-dec-248). In temporary ELF
`7b39e690f232`, insert an eight-second FreeRTOS delay just after the main loop's
`wait_until` at uptime ≥46 s. Set a retained RTC marker before yielding and
skip the delay after a task watchdog reset to prevent a test loop. Observe
USB logs and poll Station and Platform over LAN.

The pause started at 46.032 s. HTTP kept returning generation 2372 through
50.416 s, when its age reached 4,536 ms. After 4.9 s the watchdog named
`main (CPU 1)` and restarted the MCU before the delay completed. At 6.237 s
into the next boot, Platform reported `task_watchdog` (6) and Station was
ready at generation 416. Publication continued past the injection point.

Removed the injection and flashed ordinary ELF `b398f16ca79e` (1,881,296 B
application image, up 1,536 B). Active settings and accepted inventory matched
the baseline. At 134 s all six devices were operational with zero acquisition
errors and all 17 readings were fresh. MQTT was connected, time valid and
weather ready. This trial does not establish worst-case adapter blocking times
or sustained reliability.

### SGP41 compensation with a valid backup

A temporary host test used the code from the [station pause trial](#station-progress-while-http-responds)
before the watchdog change. It passed two synthetic temperature and humidity sources
through `Aggregator`, `DriverInputGraph` and the SGP41 driver. The simulated
I2C bus captured the preferred pair (21 °C, 100% RH) when valid and the backup
(23 °C, 60% RH) when the preferred driver failed.

With only the preferred humidity marked `degraded`, the aggregator retained both
preferred values under [AGG-008](SRS.md#74-aggregation-and-source-selection).
The input graph rejected humidity and the driver sent both defaults (25 °C,
50% RH) per `SGP4X-005`. The valid backup remained unselected as required by
`DRV-034`. This confirms the current policy. Frequency and impact on real VOC
and NOx indices remain [open for review](../PLAN.md#platform-reviews).

### Station progress while HTTP responds

Q-NFR-006. Temporary ELF `d5f6a5fcfbd1` yielded the station task once for
eight seconds at uptime 46 s, before servicing the next cycle. No transaction
or bus lock was held. Before DEC-248 the five-second task watchdog watched only
idle tasks. This trial let them run. It did not simulate CPU starvation or prove
recovery from a deadlock.

All 38 LAN sample rounds completed between 39.894 and 63.036 s. Thirteen
unconditional Station responses retained generation 1955, created at 45.973 s.
The last reported model age was 7,642 ms. PM2.5 age reached 7,999 ms with
the snapshot's original `valid` quality. Station still said `ready` and System
said `healthy`. Twelve conditional reads returned HTTP 304. The Web client
treats these as successful polls and retains the old sample. The client behavior was verified in
source only. The physical display was not checked.

At 54.236 s the API reported generation 1968 with model age 32 ms. Platform
recorded 7,990 ms maximum scheduler lateness. MQTT was connected after the
pause. The MCU did not reset. The delay ended by construction, independently
of any watchdog. HTTP availability alone cannot establish publication progress.

The temporary delay was removed. Ordinary ELF `6a42e7278ffa` ran with unchanged
settings and inventory. At 131 s all six devices were operational with zero
acquisition errors, all 17 readings were fresh, MQTT was connected and SNTP
and weather were current.

### Panel DMA during weather TLS

Q-HW-002. Temporary ELF `98874806dbc1` on the same six-device assembly used
ordinary SPI staging. From 33 to 66 s it cycled the four root pages 64 times
through the GUI task and returned to Status. The first weather request was
deferred until 44 s. A LAN collector restarted after an early missing GUI
stack field. Six persistent sockets then spanned the request (Platform
samples at 35.880–72.183 s). All 180 concurrent reads in 30 rounds succeeded.
MQTT was connected in all samples. WeatherAPI returned HTTP 200 on the first
attempt at 52.662 s.

The SPI setup probe sampled the largest internal DMA block just before and
after each full 12,800 B TX setup. All 1,560 full strips staged in internal RAM.
No measured setup or collected transaction result failed. The handshake window
includes waits between calls. It and the send/read window each covered all
four pages. Times below are first and last observed full setups per phase.

| Phase | Uptime (s) | Strips | Min largest before (B) | Min largest after (B) |
|---|---|---:|---:|---:|
| Outside weather | 33.150–65.995 | 1,252 | 31,744 | 31,744 |
| Connecting | 44.682–44.688 | 2 | 38,912 | 31,744 |
| TLS handshake | 44.695–49.936 | 197 | 31,744 | 18,432 |
| After handshake through cleanup | 49.948–52.657 | 109 | 31,744 | 18,432 |

LVGL reported a peak of 27,012 / 65,536 B. The smallest sampled largest free
pool block was 35,292 B. GUI stack headroom was 2,468 / 7,680 B at 64.898 s
before USB reporting and unchanged afterwards. Minimum sampled internal free
heap via Web was 62,711 B. The SDK regional low-water sum was 20,760 B.
These measures differ from the DMA samples. This covers actual allocation
demand on the root pages, not an absolute TLS peak, every detail page,
recovery under load or sustained operation. Keep the existing buffers.

The four instrumented files matched their original hashes after removal.
Restored ordinary ELF `95ef123fae6e` matched the pre-trial image size of
1,879,760 B. At 134 s all six devices were operational with 17 fresh readings,
MQTT connected and weather fresh. Settings and accepted inventory matched
the pre-trial snapshots.

### Panel navigation with six Web connections

On ordinary ELF `8b78f4e3a289` at uptime 585 s, the owner cycled the physical
panel, opened Readings and returned normally during the [six-connection
workload](#six-web-connections). All 55 rounds of six concurrent reads passed
in 80.23 s with a one-second pause per round. Both Station reads reported ready
in each round. The host summary failed after the loop due to a tuple index
error. No latency distribution is available for this run. Seven retained
Platform samples (rounds 1, 11, 21, 31, 41, 51 and 55) showed a largest free
internal block of at least 31,744 B. The GUI stack low fell from 2,052 to
1,892 B of 7,680 B and the SDK internal heap low from 41,904 to 41,324 B.

After the stop signal, the corrected collector completed 78 reads in 18.15 s
(median 290 ms, p95 440 ms, maximum 633 ms). Neither low decreased further.
At 705 s all six devices were operational with zero acquisition errors,
17 readings were fresh and MQTT was connected. This checks navigation under
Web load. Peak TLS overlap, DMA allocation headroom and the on-target LVGL
pool remain unmeasured.

### Six Web connections

Q-HW-002 / CONNECTED. Ordinary ELF `8b78f4e3a289`, six devices, MQTT connected.
One LAN host opened six independent HTTP/1.1 connections using two Station reads
and one each for Overview, System, Inventory and Platform. At uptime 140–142 s
it reused all six sockets for three concurrent rounds with a one-second pause.
All 18 reads completed in 51–267 ms. Station returned ready after disconnect.
The three Platform responses showed at least 106,883 B free internal heap and
a largest block of at least 31,744 B. The SDK low since boot was 48,880 B.
Minimum free stack bytes were station 3,084, Web 2,684, MQTT 3,836, weather
2,036 and GUI 2,468.

The separate headless SDL navigation test sampled up to 43,296 B in the 65,536 B
LVGL pool. This run did not exercise physical page changes, synchronize with
weather TLS or measure DMA-capable contiguous memory at allocation time.

### SPS30 warm-up status

Q-MAINT-001, [DEC-247](DECISIONS.md#sps30-status-at-warm-up-dec-247). Scripted I2C
tests covered a measurement spanning the deadline, FAN at the first check, a failed
check after recovery, and a clean check followed by a new frame. Aggregator tests
reproduced selection of a diagnostic warm-up frame on the inclusive freshness
boundary after a transition to degraded. A repeated frame also reached the historical
fallback. Both now stay diagnostic. Operational warm-up readings remain eligible.

On the six-device bench, ordinary ELF `8b78f4e3a289` used 1,879,760 B (+144 B
from `5feb52741def`). LAN diagnostics recorded clean SPS30 reads at uptimes
32.823 and 93.375 s. The StationModel at 32.963 s contained ten valid particulate
outputs sampled at 32.826 s, within LIFE-008. At 149 s all six devices were
operational without acquisition errors, all 17 readings were fresh, MQTT was
connected and SNTP valid. Public settings and accepted inventory matched the
pre-flash snapshots. Physical FAN failure and power cycling were not tested.

### Settings registry and Expert drafts

Q-CFG-002. Compared the seven component registrations, the Web editors and
the public descriptors on ordinary build `17f96cc2f481`. All 25 settings
were live. Four were write-only with null active and default values. Four
were expert settings (evaluator profile, IP/time profile, weather refresh
and MQTT publication intervals). All 15 factory evaluator fields matched
the API example. The comparison required no default, range or storage changes.
The Web form exposed part of the expert network profile. Hidden drafts could
still change both intervals and the SNTP list.

Browser regression for WEB-007 and [DEC-245](DECISIONS.md#expert-network-profile-dec-245).
Use a ready configuration fixture with password confirmation and configured
coordinates. Intercept writes locally. Return HTTP 400 for settings patches
to keep the same revision and observe rejected edits.

1. Open Wi-Fi settings from the first-run prompt. Check that credentials
   are visible and IP and time is absent. Enable Expert, edit both intervals,
   static IP and SNTP, enter confirmations and turn Expert off.
2. Both service Apply buttons must be disabled until an ordinary edit.
   Change just the broker host and weather enable flag. Each patch must contain
   only its visible edit. Reopen Expert. Check drafts and blank confirmations.
   Submit again and check both intervals. Yandex must omit the interval.
3. Accept the IP/time request in the fixture, hide Expert during the trial
   and publish matching success. Check that the handover link remains visible.

The original forms reproduced the hidden submissions. The updated production
bundle passed at 390 and 1,200 px in Chromium. The LAN check on `5feb52741def`
confirmed ordinary → Expert → ordinary visibility without submitting changes.
The fixture did not exercise physical AP-to-LAN handover.

### Panel memory and SPI staging

Q-HW-002, ESP32-S3 at 160 MHz, octal PSRAM at 80 MHz, LCD SPI at 40 MHz,
ESP-IDF 6.1.1. The ordinary ELF `4e2654455f20` placed the LVGL pool (65,536 B),
Status projection storage (4,720 B), diagnostics views and mailbox (21,852 B)
and platform scratch (480 B) in external BSS. With both partial draw buffers
these allocations total 118,188 B in PSRAM before allocator overhead. Seven
font bitmaps (75,971 B) and 34 icon masks (22,224 B) were in flash rodata.
The internal 4,408 B adapter includes the 1,568 B Status mailbox and 2,316 B
UI object. The mailbox isolates producer and consumer. The UI retains the
current view for page changes and the producer suppresses unchanged updates.

At uptime 414–534 s, 25 of 25 five-second LAN samples succeeded with MQTT
connected and six devices. Minimum sampled internal free heap was 113,503 B,
minimum largest block 34,816 B and SDK low since boot 48,148 B. Stack minima
(free/configured bytes) were station 3,084/8,192, Web 2,016/6,144, MQTT
3,756/6,144, weather 2,036/6,144 and GUI 2,276/7,680. Sampling cannot establish
DMA allocation headroom at the instant of peak demand.

Temporary ELF `236609636862` invalidated Status repeatedly for one minute.
It alternated the SPI2 pixel buffer preference every five seconds in the
ESP-IDF DMA setup helper. USB counters compared source and prepared pointers,
timed the helper and checked transaction results. Between reports at 12.032
and 73.832 s the mean setup time for a 12,800 B strip was 118 µs with staging
(1,896 strips) and 255 µs with direct PSRAM (2,040 strips). All 1,946 staged
payloads including partial updates used internal copies. All 2,095 direct
payloads reused the source. The maximum internal free-heap drop over the first
eight full setups per mode was 12,804 B and 0 B respectively. No setup or
collected result reported an error. One result can remain outstanding until
the next draw. The LVGL peak was 27,028 B on this route. All 17 LAN samples
at five-second intervals succeeded. These timings exclude wire time and do
not measure frame rate or pixel integrity.

Keep the ordinary staging path. Direct DMA saved transient RAM but increased
setup time. Source review also identified a recovery risk, unobserved on the
bench. On external TX underflow, `spi_device_get_trans_result` can consume a
result and return an error before the LCD driver decrements its outstanding
count. The LVGL port ignores the failed draw, so a flush may wait indefinitely.

The probe was removed. The restored ordinary ELF `17f96cc2f481` matched the
original profile and section sizes. Both ordinary images occupied 1,879,632 B
with 2,314,672 B free in each 4 MiB slot. The running ELF matched the restored
build. Public settings and accepted inventory were unchanged. At 135 s all six
devices were operational, all 17 readings were fresh and MQTT was connected.
Peak concurrency and sustained acceptance remain open under NFR-009, NFR-011
and NFR-016.

### Device password cancellation

On ordinary build `c7cd831a4e9d` the owner opened System → Services → Device password.
Remove password stayed disabled on entry and after a one-second press. After a
completed hold, Back returned directly to System. Reopening the page required a
new hold. The owner did not press Remove password.

Before and after the check, diagnostics reported configured password protection,
the same configuration revision, public settings and six accepted devices.
The station stayed up. The SDL check also covered release at 2,999 ms, loss of
contact and release at 3,000 ms. Only the simulator exercised removal outcomes.

The SDL regression reproduced the skipped Services screen. All 16 scenarios
passed after the fix, including re-entry with Remove password disabled. The
ordinary image stayed at 1,879,632 bytes. After the app-only flash the running
ELF matched `4e2654455f20`. The owner confirmed that Back returned from Device
password to Services, then to System. Password protection, the public settings
and the accepted inventory were unchanged.

### Panel storage retry

The inventory, system health and display projector host tests and the SDL storage
scenario passed. On the station, temporary build `200b1caaf96e` returned an I/O
error on inventory slot reads after a hardware reset. A software restart used the
ordinary reader. This exercised the startup path before sensor discovery without
changing the stored slots.

After USB flashing, project storage remained healthy. The inventory reported
`storage_error` with the injected detail `0x54455354`, system health reported
`inventory_unavailable` and the station published zero metrics. The owner could
distinguish the retry action from the physical reset instructions. One tap on
**Restart and retry** returned the panel to Status. Diagnostics confirmed a
software restart and a valid inventory at the original generation. All six devices
matched. At 128 s all 17 readings were fresh. The configuration revision and public
settings were unchanged.

The temporary change was removed. The rebuilt ordinary image differed from the
original only in its build timestamp, checksum and digests. After the app-only
flash the running ELF matched `c7cd831a4e9d` and the original inventory loaded
on the first hardware restart. At 134 s all six drivers were operational with
zero acquisition errors and all 17 readings were fresh.

This covers the successful local retry for a transient read error (UI-029,
REC-006). Persistent media damage, interrupted writes, password removal and
factory reset were outside this trial.

### Night panel readability

On 2026-12-30 the owner checked both lines at 1.5 m on ordinary ELF
`b28e98fbbaf6`. Status showed Poor with VOC as the cause. The VEML7700
reported 0 lx in automatic mode with Night as its lower limit. Both lines
were readable with effort, which the owner found acceptable.

On the ordinary build `362418593b41`, the station ran at Fixed Night with the
VEML7700 reporting about 0.54 lx. At 1.5 m the owner could read “Good” with
some concentration and found that acceptable. No dominant factor was active,
so the second line could not be assessed. At 50 cm the owner found all text
and icons readable and navigation clear, including Devices → SCD30 → Readings
and Back. CO2 had limited accuracy during the check.

The test changed only the shared brightness level. Restoring Fixed High returned
all public settings to their original values. The six accepted devices matched,
all 17 readings were fresh and the station ran continuously without a restart.

### Panel fault and recovery trial

Two temporary applications (`96b63a8eb087`, `ded784ba9cd1`) simulated faults in
the display's copy of the data. The owner checked eight steps, starting with live data,
then offline Wi-Fi, limited and stale CO2, an unavailable SPS30, simultaneous network
and SPS30 warnings with high humidity, and temperature and humidity attributed to
SCD30 while SHT4x appeared unavailable. On return to live data the clock replaced
the step number, the fault indicator cleared and both readings returned to SHT4x.
This exercised presentation and navigation. The network and sensors stayed connected.

The owner compared three humidity treatments and chose [label-only emphasis](DECISIONS.md#panel-status-line-dec-241).
The stale age now precedes the fixed clock icon. Devices → Readings highlights the
quality and age together. The host tests cover age boundaries and quality transitions.
All 16 SDL scenarios passed, including color recovery and stale-age spacing. Peak
carousel use stayed at 43,360 of 65,536 bytes.

All 15 checks passed. The ordinary image grew by 96 bytes to 1,879,632 bytes.
After USB app-only flashing, the running ELF matched `362418593b41`. All four Web
assets matched the local build. The configuration revision, public settings,
fixed brightness mode and six accepted devices matched the pre-flash state.
At 130 s all six drivers were operational with zero acquisition errors. All 17
readings were fresh. CO2, VOC Index and NOx Index reported limited accuracy.
SNTP had synchronized and MQTT was connected.

### Panel carousel and reading age

On the [ordinary build](#brightness-schedule-and-light-recovery) with Automatic brightness,
the owner immediately read both “Very poor” and “High VOC index” at about 1.5 m.
At 50 cm the owner could read Status and identify the source, age and quality in Readings.
Swiping between Status and Devices, opening a device on page two and returning with Back
worked. The dots alone suggested an end to the carousel. The owner selected small chevrons
on both sides of the dots over labels naming the adjacent screens.

In the simulator, “Accuracy not guaranteed / 2 s ago” used 308 px in a 300 px column.
The third line was clipped. “Accuracy limited” keeps the age on line two. The SDL check
now detects clipped labels as well as objects outside the viewport. It reproduced the
original failure. All 16 scenarios passed with the new caption and the passive root cue.
Peak SDL carousel use rose from 42,576 to 43,360 bytes within the 65,536-byte budget.

All 15 repository checks passed. The ordinary image grew by 736 bytes to 1,879,536
bytes. After USB app-only flashing, the running ELF matched `8518f7ba0064`. Public settings,
configuration revision, all six accepted devices and the four served Web assets matched
the pre-flash state. Automatic brightness stayed enabled. At 50 cm the owner found
the new chevrons slightly faint but acceptable. At 130 s all six drivers were operational
with zero acquisition errors. All 17 readings were fresh, with limited accuracy flagged for
CO2, VOC Index and NOx Index.

### Brightness schedule and light recovery

Following the [USB reset](#fixed-and-scheduled-usb-resets) and [cold start](#cold-start-brightness)
checks, a temporary build ran a trial before network startup on the station. It fed UTC
timestamps to the local calendar and applied the shared LCD and RGB policy using settings
in RAM. It left the system clock untouched and restored the process time zone.

All 18 LCD PWM samples matched the schedule. The default interval selected Night at
23:00, held it across midnight and selected High at 07:00. With a 01:00 end, both
`America/Havana` and `Cuba` selected High at the skipped November 2026 rollback and
the March 2027 boundary. The November 2027 rollback repeated midnight and kept Night.

For Automatic, the trial seeded a bright reading and passed an unbound I2C endpoint
to one VEML7700 sample. The driver retained the prior sample and scheduled a 30 s retry.
All 72 PWM observations during loss and initialization stayed at 4,096. The actual
sensor supplied a fresh reading at 30.42 s. After five seconds of confirmed lower light,
the first observed duty change was at 36.03 s and duty settled at 91 by 39.60 s.
Counters at the project NVS adapters recorded zero write or erase attempts throughout.
This exercised driver recovery from a simulated bus error. It did not test a physical
disconnect or assess optical comfort through a diffuser.

All 39 host suites passed in normal and sanitized builds. The temporary changes were
removed. The rebuilt ordinary application (`35eda18d414d`) retained its size of
1,878,800 bytes. After flashing, the running ELF matched the build. The configuration
revision and public settings were unchanged, and all six accepted devices matched.
At 127 s the light sample was current and all 17 environmental readings were fresh.
No light or sensor acquisition errors were reported. SNTP synchronized and MQTT published.

## 2026-12-19

### Network startup comparison

Three resets before the change gave first SNTP synchronization at approximately
34.4, 5.6 and 5.7 s. ELF `0c59e1f24a9e` starts SNTP after usable IP. The full gate passed.
After app-only flashing and two further resets, SNTP synchronized at 8.1, 6.7 and 7.6 s.

The subsequent build `977b12ee7299` synchronized at 10.0, 8.3 and 7.9 s. Quick checks,
static analysis of affected translation units and the target build passed. The image
grew by 784 B to 1,878,800 B. The web snapshot used 27,640 of 27,648 B. After warm-up
all six devices were operational with zero acquisition errors, all 17 readings were
fresh and MQTT was connected.

### Cold start brightness

On the [segmented LCD build](#segmented-lcd-transition-trial), the station reported
power-on after each manual power cycle. The owner observed no flash in Automatic
or on two Fixed Night starts, and smooth brightening on two Fixed High starts.
All three Scheduled starts reached the daytime level. SNTP synchronized about
31, 33 and 35 s after startup. On the third run the owner watched the clock appear
and saw smooth brightening begin immediately. The wait was before the clock appeared.
The configured night level applies until then. No optical timing was recorded.
The cause of the synchronization delay remains unconfirmed.

The final readback matched all six original brightness settings, including Automatic
mode. All six accepted devices matched. No firmware or clock configuration changes.

## 2026-12-18

### Fixed and Scheduled USB resets

On the [segmented LCD build](#segmented-lcd-transition-trial), the owner saw no flash
on two Fixed Night resets and smooth brightening on both Fixed High resets.
With a temporary daytime schedule, the station reported unavailable time before SNTP
synchronized about 35 s after each of two resets. A further reset synchronized in
about 5.6 s. The owner saw dim startup followed by brightening as the time appeared
on both a slow and a fast synchronization. These observations cover USB reset only.

Readback confirmed restoration of all six brightness settings including Automatic mode.
All six accepted devices matched. No firmware or clock configuration changes.

### Segmented LCD transition trial

After the [hardware split](#lcd-backlight-extraction), leave startup, RGB, ambient
confirmation and LCD endpoints unchanged. During ordinary transitions the existing GUI
timer runs at 40 ms instead of 100 ms. Blend linear and smoothstep progress equally
before quadratic duty conversion. Reuse the pinned LEDC gradient primitive, with up to
four scale candidates per segment. Retry early callbacks after one 5 ms GUI tick.
No new task, allocation, sensor reads or persistent writes.

A temporary host harness with simulated LEDC checked 901 startup levels, every pair of
calibrated-range integer levels, 16,218 transitions, timer wrap, reversal, early retry,
stall and fallback. For full-range 800 ms, 2 s and 4 s sweeps, the shortest programmed
segments were 31.6, 34 and 35 ms respectively. These are command timings only.
Quick checks, focused Clang-Tidy and the ordinary build passed. USB app-only flash
matched ELF `14dbe74315a6` (1,877,456 B, +256 B over the extraction). Automatic mode,
settings revision 51 and all six inventory matches survived.
The owner reported no visible issues in Automatic mode during brightening, dimming,
direction changes, small adjustments in dim light or page navigation. LCD and RGB
appeared coordinated. Their relative timing was not measured.

### LCD backlight extraction

Under UI-024 and DEC-237, moved GPIO18, LEDC, duty conversion, startup timing and GPIO
fallback into `LcdBacklight`. The display still owns the first-frame handshake, level
mapping and normal LVGL animation. No additional polling, task or allocation.

An isolated host harness exercised the actual adapter with simulated hardware calls.
All 901 startup levels reached the calibrated endpoint within register limits. Early
writes were suppressed until the deadline. Initialization, ramp and runtime failures
preserved the fallback paths. Clang-Tidy and the ordinary build passed. The image grew
from 1,877,072 to 1,877,200 B (+128 B). No flash or new physical acceptance.

### First automatic backlight target

On Reset the owner saw a dim start, a pause and an abrupt increase with the
[initial ramp](#lcd-startup-ramp). The station published the Automatic midpoint before
starting VEML7700 acquisition. At 31 lx the response curve would move LCD duty from
about 20% to 35%. The actual startup lux and PWM waveform were not captured.

Automatic now runs up to six ready setup steps before panel initialization. The existing
ST7796 reset and sleep-out delays cover the 203 ms integration wait. The station tries
the due sample, then releases the GUI fade. A missing or early sample keeps the midpoint.
The first failure stops setup and normal retry scheduling continues. No extra task,
sleep or persistent state. Fixed and Scheduled keep their existing targets.

Quick checks, focused Clang-Tidy and the ordinary build passed. Host regressions cover
settling, failed identification and subsequent recovery. The image grew by 272 B to
1,876,288 B. The owner still saw the pause and abrupt increase on this image.

### Backlight timing

Temporary RAM tracing on the board recorded a single 586/1000 target. LVGL drove duty
from 1 to 165 to 1,155 of 4,096 counts with 280 and 310 ms gaps. The final duty was 1,407.
The pause occurred inside one transition with no change in ambient target.

An independent ESP-IDF 6.1.1 `esp_timer` one-shot at 10 ms still showed 278 and 281 ms
gaps during startup. The trace rules out a purely GUI-local delay. Removed this experiment.
The SDK `ledc_fade` example ramps duty linearly in whole PWM cycles. At 5 kHz and 1,407 steps
the default time helper would quantize 800 ms to two cycles per step (about 563 ms).
Postponing the LVGL animation until after station initialization still left a 301 ms gap.

Use one autonomous `ledc_set_fade` gradient at startup. Choose the smallest scale that
fits the 10-bit step count, put the division remainder in the starting duty and round
the number of cycles per step. Across LCD levels 100–1,000 this gives 711–887 ms.
An independent register trace read duties 68, 532 and 1,016 at 1,149, 1,429 and 1,719 ms
after boot, consistent with two counts per six PWM periods even across long sampling gaps.
The last duty reached 1,416. These are register samples, not an optical measurement.
Temporary traces were removed. Normal brightness changes keep the existing LVGL curve.

A temporary host harness compiled the production calculation with simulated LEDC calls.
All 901 perceptual levels reached the exact endpoint within register limits. The monotonic
handoff deadline followed the last step. Quick checks and focused Clang-Tidy passed.
USB app-only deployment matched ELF `aa4d72ca8264` (1,877,072 B, +1,056 B from the
weather diagnostics image). Automatic mode, settings revision 51 and all six inventory
matches survived. VEML7700 returned 30.1 lx without errors. The owner confirmed a smooth
Automatic startup on both Reset and cold power-on after several seconds without power.

### Weather startup evidence

ELF `303d99b7605f` retains three completed attempts in RAM across recovery.
Only [the exact startup query](WEB_API.md#external-weather-representation) includes the evidence.
A simulated incomplete response
distinguished repeated waits from a delayed read. Weather service, HTTP response and
Web status host tests, the flagged Clang-Tidy unit recheck and the quick gate passed.
The image grew from 1,874,224 to 1,876,016 B. Transfer deadlines and retries stayed unchanged.

USB app-only deployment matched the ELF digest and preserved settings revision 51 and
inventory generation 1 with six matches. Ordinary and nonmatching queries omitted
the evidence.

At 125 s all six drivers were operational with zero acquisition errors. SNTP was valid and
MQTT publications advanced without disconnects or failures. Minimum free/configured stack
bytes were 2,100/6,144 for weather, 2,024/6,144 for Web, 3,740/8,192 for station,
3,852/6,144 for MQTT and 2,500/7,680 for GUI. Internal heap had 118,543 B free and a
38,912 B largest block. The SDK regional low sum was 55,584 B. This is a short check only.

### LCD startup ramp

The previous first-frame path applied its target immediately. The LCD now starts PWM
at zero before settings load. Its allocation now precedes the display initialization
heap delta. The first GUI tick starts the existing 800 ms LVGL fade (UI-024, DEC-237).
A temporary host test exercised the adapter methods with the simulator's LVGL and
simulated PWM writes. High previously jumped to 4,096 counts. With a simulated
1.1 s delay before the first GUI tick, the new ramp still started at zero.
All four levels and the automatic midpoint rose monotonically from zero to 41, 369,
1,475, 4,096 and 829 counts respectively. A mid-ramp change to Night continued from
207 to 41. The display host suite, focused Clang-Tidy and ordinary build passed
(1,874,224 bytes, −80). The test cannot establish the electrical state
before firmware takes over GPIO18 or confirm the cause of the reported flash.

The Scheduled fallback now selects the configured night level for both outputs.
Host tests reproduced the previous day fallback and passed after the change, including
non-default levels, clock acquisition, loss and recovery. The Web hint was checked in
all three modes. The ordinary image size stayed unchanged.

### Inventory continuity and audit bench checks

The six owner decisions from [external verification](#external-audit-verification) are
in SRS 0.180 and [DEC-242/243](DECISIONS.md#inventory-rescan-dec-242). Changes cover
SCD4x reference limits (007), SPS30 status and immediate PM withdrawal (009), rescan
continuity (056) and validation before SNTP clock updates (105). PM gap tests cover
3,000 and 3,001 ms, repeated and backward timestamps (042). Weather still validates
activation atomically (114). These last two retain their runtime behavior.

All 15 full checks passed on ESP-IDF 6.1.1, including 39/39 host tests in both modes.
Ordinary, protected-storage and no-sensor images measured 1,874,160 (+1,200),
1,883,472 and 1,785,456 bytes respectively. Chromium at 390 and 1280 px exercised
unchanged, keep, stale decision and expiry with retry using simulated HTTP responses.
The linked SNTP hook and successful live synchronization were verified.

The authorized ESP32-S3 trial used app-only USB writes. Temporary image `d0ae3ce4cd6b`
ran an unchanged scan, then substituted an empty proposal after discovery while keeping
the six devices attached and blocking persistence. The second scan finished at 35,981 ms.
The proposal was pending at 334,927 ms and gone by 336,642 ms (deadline 335,981).
All six drivers recovered through normal warm-up while the proposal was pending.
In 60 LAN samples during that wait, snapshot generations advanced from 1,661 to
12,530 and last published generations from 1,383 to 11,255. Panel updates continued. A third scan followed by
explicit rejection at 367,002 ms also returned to idle at generation 1 without a reboot.
The largest observed scan gap was 1,342 ms. One LAN poll failed during startup and
one around the third scan. This did not test a physical swap or a live inventory commit.

- 025. The production I2C adapter with simulated SDK calls unwound a failed second add.
  Also forcing removal to fail left one device and bus after repeated shutdown. No
  active transaction at removal was established on the sequential startup path.
- 067. Required PSRAM was present. The configured SDK aborts on persistent chip init
  failure in `cpu_start.c` before application entry. Returning from `app_main` deletes
  its task. A hardware failure and repeated boot were not induced.
- 090. Two same-profile Wi-Fi trials delivered disconnect and stop with the old tag
  before start, association and IP with the new tag. Both confirmed. Rare delayed
  events remain possible.
- 095. Holding the inventory receipt lock in the HTTP task for 4,193 ms and cancelling
  gave 115 missed attempts and zero deliveries. Generation advanced from 2,228 to
  2,338 with at most 100 ms between loop steps in those windows. No socket fault.
- 116. Delaying MQTT close by eight seconds allowed two retries. Acquisition continued
  and publication resumed by 102 seconds uptime. A permanent stall remains untested.
- 146. With display consumption paused for 35 seconds, 63 projections with history
  took 63,078 µs total (0.18% elapsed), 1,969 µs maximum. Consumption resumed.
  This covers a present snapshot and an absent consumer, without crashing LVGL.

After restoration the running ELF SHA-256 matched the ordinary build (`b55b52c284dd…`).
At 137 seconds all six drivers were operational with successful readings at most
1,169 ms old and zero acquisition errors. Inventory generation 1 matched six devices,
settings revision remained 49, weather was ready, SNTP valid and MQTT connected
with publication advancing from generation 324 to 5,074. Minimum station task stack
remaining was 3,740 bytes. One local hostname lookup failed and the retry succeeded.
This was a short check. No real calibration, password recovery or settings reset ran.

### Inventory write uncertainty

For 062, host probes compiled the pinned NVS storage, page and index sources with
8 × 4 KiB RAM pages, one-way programming and injected write errors. A sweep varied
page placement and failed one write before or after programming the third 996-byte
record. In 202 of 10,350 injected cases the visible generation changed from 2 to 3
on storage reinitialization. This count describes the artificial matrix only. The
targeted old-index removal failure did not produce that transition.

A separate probe used Enenra's InventoryRepository, SystemControl and six distinct
driver families per record with a thin adapter over SDK Storage. Write slot 0, slot 1,
then 50 updates of an unrelated uint32 key, then slot 0 again. On the eleventh write
of the last operation (four bytes at partition offset 4,136), return ESP_ERR_TIMEOUT.
A timeout before programming retained generation 2 after reinitialization. A timeout
after programming exposed 2, allowed Reject after storage_error, then selected 3 on
reinitialization. Normal success selected 3 both times. The generic flash driver waits
for completion after programming. No physical timeout was induced.

The [rescan contract](ARCHITECTURE.md#controlled-rescan-and-physical-reset-flow) now
distinguishes rejection from uncertain writes. Repeated the probe with the production
NVS adapter, a host shim for the C API and the pinned SDK storage implementation.
Both timeouts closed the proposal, blocked another decision and requested restart.
Reload selected 2 before programming and 3 after. Injected space and length errors
kept generation 2 reviewable. A matching record verified after success and after an
injected commit error. The slot format, write count and initial enrollment policy
are unchanged. Physical fault checks remain deferred.

The 15-stage full gate passed. The final inventory suite passed 22 cases and 286
assertions both normally and with sanitizers, including fallback to a different
generation and preservation of the proposal deadline on rejection. Image sizes were
1,874,304 bytes ordinary (+144 from the bench image), 1,883,600 protected and
1,785,584 without sensors.

An app-only USB deployment verified the written image and the running ordinary ELF
digest `3d7106a14f2a…`. Settings remained at revision 49 and generation 1 matched all six
devices. At 130 seconds all six drivers were operational with successful readings at
most 1,921 ms old and zero acquisition errors. SNTP synchronized and MQTT publication
advanced from generation 1,428 to 13,990 without a disconnect or publication failure.
No physical inventory change or interruption of the NVS write was attempted.

## 2026-12-17

### Dependency updates beyond declared ranges

The [initial review](#december-dependency-refresh) covered only versions within the declared
ranges. At the owner's request, the DEC-180 follow-up checked newer stable releases and lockfiles.
No global tooling, device settings or SDK-managed source files were edited by hand.

- All seven Registry component hashes match their latest release and installed copies.
  Component Manager 3.1.2 resolves [cmake_utilities](https://components.espressif.com/components/espressif/cmake_utilities/versions/1.4.1)
  1.4.1 through a main manifest override. Both original LCD requests remain 0.x in the lock.
  The three CMake entry files used by ST7796 and FT6336U match 0.5.3 byte for byte.
  Relinker remains off. The pinned FT6336U component tree matches upstream.
- Vite uses the project's existing Preact JSX configuration. Forcing the preset's entire
  dependency tree to latest failed at the CommonJS import of ESM-only estree-walker.
  Removing the preset takes the Web lock from 165 to 98 packages and removes the
  [css-what chain](#web-build-advisories). The preset's automatic Prefresh and DevTools
  injection no longer run in a manual Vite dev server. The project ships the production bundle.
- PostCSS uses [Nano ID](https://github.com/ai/nanoid/releases/tag/6.0.2) 6.0.2 through
  the non-secure ID helper. The Node range reflects Nano ID and Rolldown requirements.
  All 92 independently resolved Web entries and the icon renderer match npm latest.
  Six other entries are inside the optional Tailwind 4.3.5 WASM archive. Verified the tarball
  integrity and package versions. npm overrides cannot replace its bundled wasi-threads 1.2.3,
  wasm-runtime 1.2.2, wasm-util 0.10.3 or tslib 2.8.1. Recheck on the next Tailwind release.
- The Sensirion C source, header and license already match upstream tag 3.2.2 by Git blob ID.
  The header's internal version text still says 3.2.0. ESP-IDF 6.1.1 and IANA 2026f are current.

Clean installs, TypeScript, fixture scripts and bundling passed on Node 22.13.0 and 26.15.0.
The delivered files matched the preceding Chromium-tested build byte for byte. Compressed
arrays matched before and after within each Node version. Their gzip bytes differ between Node
versions, so compare embedded binaries with the same Node toolchain.
All 15 full-gate stages passed, including 39/39 host tests in each mode. Image sizes remained
1,872,960 B ordinary, 1,882,208 B protected and 1,784,288 B without sensors. No deployment.

### External audit follow-up

Implemented the 18 changes selected from the [verification](#external-audit-verification).

- 010, 017. SCD30 and SCD4x start command delays after bus completion. Host fakes added
  three milliseconds of transfer time. ESP-IDF 6.1.1 can report a NACK and a hardware
  timeout identically. Keep the operation and native code, report an ambiguous bus failure
  and require positive identification on the bounded SGP4x and SFA4x fallback paths.
- 030, 032. The iterative JSON reader checks skipped values, separators, keys and escapes
  within the existing depth bound. Text boundaries check UTF-8. JSON escapes embedded NUL
  while inventory identifiers used as C strings reject it.
- 059, 063. CFG-005 safe defaults after an invalid or unreadable record cannot overwrite
  storage or start a network trial. Revision zero cannot yield a 304. A simulated read
  error preserved generation two. An oversized record prevented station startup for a trial and
  caused zero writes. Tests cover failed and uncertain writes without activating
  pending settings. Station code defers MQTT and evaluator changes until selection.
- 093, 123, 124. Normalize stored decimal IPv4 for lwIP. Reject ambiguous numeric hosts,
  including short and hexadecimal forms. A previously accepted malformed host can now cause
  a read-only safe-default startup. No migration or erase is performed. Settings submissions
  wait for a known access mode and text limits count UTF-8 bytes.
- 097, 104, 137. Web, MQTT and display distinguish a missing first success from time zero.
  Repeated synchronization failures update the latest attempt. Future samples show STALE
  without an elapsed count.
- 115. Clear transient configuration and connection copies after use, cancellation or failure.
  Single-slot MQTT and weather commands use task notifications and clear the protected copy
  on consumption. Active settings and SDK-owned copies still support reconnects.
- 156, 158, 162, 172, 190. Profile cache hits still invoke incremental builds. Empty and
  populated activation paths passed. Ninja includes all three generators, time-zone input
  and Web npm configuration in the image stamp. Both host translation units passed the extra
  initializer warnings. Notices distinguish LVGL, its port, the touch interface and build utilities.

The full local gate passed before dependency updates. Ordinary image 1,868,560 B
(previously 1,865,888 B). Target timing, NVS fault behavior, physical captive access and
live worker cancellation remain unverified. No deployment or change to station settings.

### December dependency refresh

The owner requested current compatible versions during the [follow-up](#external-audit-follow-up).
The DEC-180 review used the Registry manifests, resolved sources and npm metadata.

- Update [mDNS](https://github.com/espressif/esp-protocols/blob/mdns-v1.16.1/components/mdns/CHANGELOG.md)
  1.15.1 → 1.16.1 for interface and multicast lifecycle handling. Browsing stays off.
  Update [ESP-MQTT](https://github.com/espressif/esp-mqtt/blob/v1.2.0/CHANGELOG.md)
  1.1.0 → 1.2.0 for reconnect shutdown and outbox accounting. The adapter retains MQTT 3.1.1,
  handles the existing events and uses the SDK's synchronous copies of connection parameters.
- Update [LVGL](https://github.com/lvgl/lvgl/releases/tag/v9.6.1) 9.6.0~1 → 9.6.1 within
  the port's supported range. Retain the current port, ST7796 and touch components.
  The FT6336U tree matches upstream. Both LCD components require cmake_utilities 0.x,
  so this pass initially retained 0.5.3. The [subsequent update](#dependency-updates-beyond-declared-ranges) supersedes this choice.
- Update [Vite](https://github.com/vitejs/vite/releases/tag/v8.4.4) 8.4.2 → 8.4.4
  with Rolldown 1.5.1. A separate compatible refresh of 18 development packages
  (Babel 7, browser data, resolution and plugin utilities) produced byte-identical assets
  and embedded C++ against that Vite build. Preact and uPlot remain current. The
  [css-what constraint](#web-build-advisories) remained until the preset was removed.
- Retain [ESP-IDF](https://github.com/espressif/esp-idf/releases/tag/v6.1.1) 6.1.1,
  IANA 2026f, doctest, Bosch, icon tooling and the reviewed Sensirion import.
  Sensirion 3.2.2 still has the [previously assessed](audits/DEPENDENCY_REVIEW_2026-12-08.md)
  C++ header difference. No global tool installation or fresh review of every bundled SDK
  submodule, advisory, font or artwork source. Keep the routine review date.

Full check passed with the refreshed components and again with the final npm lock.
Both normal and ASan/UBSan runs passed 39/39 including the separate network trial regression.
Chromium fixtures at 390 and 1280 px covered UTF-8 limits, numeric hosts and delayed access mode.
Requests were intercepted locally. SDL smoke passed with 42,520 B carousel usage.

The ordinary image is 1,872,960 B (+4,400 B after dependencies, +7,072 B overall).
Protected storage is 1,882,208 B and no sensors is 1,784,288 B. The last lock change rebuilt
both profile binaries with their existing configuration stamps, preserving all three sizes.
All three Ninja rules include the generator inputs. Registry hashes match the component lock.
Repeat mDNS, MQTT disconnect/reconnect, display and touch checks on an authorized target.

### External audit verification

Reviewed all 64 items marked for verification on the working tree after the
[19 corrections](#external-audit-corrections). The review identified [18 changes](#external-audit-follow-up), 33 items to
retain, [six product decisions and seven platform checks](#inventory-continuity-and-audit-bench-checks).
The latter led to the [inventory write correction](#inventory-write-uncertainty).

Both existing host builds passed 39/39 tests each. TypeScript, three Web fixture scripts,
isolated Chromium forms and extended SDL scenarios ran locally. Temporary host probes
reproduced revision reuse after failed reads (059), inconsistent IPv4 parsing with pinned
lwIP (093), device ages before first success (097) and stale attempt timestamps (104).
The inventory divergence (062) required a simulated missing slot after a late write error.
The later SDK probe is recorded [above](#inventory-write-uncertainty). Package checks found an incorrect MIT attribution
for Apache-2.0 esp_lvgl_port 2.9.3 (190). No firmware, release files or station settings changed.

### External audit corrections

The owner selected 19 consolidated review items for local implementation, including
the [Web dependency review](#web-build-advisories).

- 001, 029, 171 and 174. Bosch temperature compensation widens products before scaling and
  validates temperature before pressure. Corrupt pressure coefficients can also overflow
  64-bit products, so these are checked at the existing sampling cadence. The datasheet
  vector and the synthetic 20-bit maximum (1.35 °C) passed with UBSan. JSON rejects non-finite
  numbers before writing a token. The DNS test includes its algorithm dependency and the
  ordinary build excludes diagnostic-only helpers.
- 071. System → Services → Device password implements SEC-009. The existing ESP-IDF 6.1.1
  `httpd_queue_work` hands the erase to the sole live credential owner. One slot admits a
  confirmed request for up to 35 seconds, allowing six five-second request budgets and dispatch.
  Expiry cancels queued work before it can erase. A running erase owns its result. Only the
  `enenra_auth` owner key is removed. An uncertain erase closes mutation authority pending
  local retry. Host fixtures covered configured and malformed records, failed and uncertain
  erasure, retry, open authority and throttle reset. SDL covered early release, lost press,
  Back, separate confirmation, duplicate taps and both outcomes across 16 scenarios.
  A temporary host fixture ran the adapter with a simulated queue and clock. It verified
  rejection, 30-second admission, expiry on either task, late callback cancellation,
  error publication and the server-off path.
- 102, 157. The [pinned winter exception](audits/TZDATA_DEPENDENCY_PATCH_2026-11-10.md#havana-projection-limit)
  now feeds the clock, date and brightness schedule. The official archive regeneration compared
  all 597 names with full TZif over 366 noon samples and six transition instants per name.
  The CSV was byte-identical. Host tests exercised both names, UTC and the 2027 rollback.
- 120, 122 and 135. Chromium fixtures at 390 and 1280 px exercised location selection,
  malformed replies, cancellation, manual coordinates, blank numeric drafts and explicit zeros.
  The phone fixture also exercised timeout, a 401 response and an open Settings tab across
  HTTP 304 and local recovery. The persistent warning returned and a pending password was
  omitted from the next request. Responses were intercepted without station access.
- 150, 152, 157 and 176. Shell checks require working PCRE2 ripgrep. Negative fixtures cover
  absence and an unsupported binary. The gate checks both sides of the Git index. Shell root
  discovery preserves command failure before declaring the result read-only.
- 066, 084, 098, 183 and 189. Corrected bootloader reset ownership, HTTP capacity and startup
  states, promoted sensor functionality and the distinction between CTest and doctest counts.

All 15 full-gate stages passed, including 39 CTest registrations in each host profile,
Clang-Tidy and the protected and driver profiles. After the final browser draft change,
the repeated Web build was byte-identical (103,345 bytes embedded) and the ordinary
and all-tag diagnostic builds passed. The ordinary image is 1,865,888 bytes, up 2,448
from the [previous panel image](#independent-panel-status-icons). The diagnostic image
is 1,946,848 bytes. Physical input, recovery under six-session load and the target
civil-time library still need bench verification. No station was accessed.

### Web build advisories

The triggered DEC-180 review on 2026-12-17 (151) covered four advisories in the Web build graph.
The lock advances ISC-licensed [semver](https://github.com/advisories/GHSA-rfgr-cjwv-66j6)
from 6.3.1 to 6.3.2 within both Babel ranges. No runtime package or distributed notice changed.

Three advisories affect css-what 6.2.2 and list 8.1.0 as the first patched version
([2xp8](https://github.com/advisories/GHSA-2xp8-p559-r942),
[4x64](https://github.com/advisories/GHSA-4x64-245j-54h4),
[9j36](https://github.com/advisories/GHSA-9j36-46c5-8qff)).
The installed Preact preset 2.10.6 brings vite-prerender-plugin 0.5.15, node-html-parser
6.1.13 and css-select 5.2.2. The last requires `^6.1.0`. No compatible patch was available.
Retain the locked version until the parent chain supports a fix. The preset's prerender
plugin is disabled in this build. No device input feeds that tool. After the patch,
`npm audit` reported five moderate dependency entries rooted in those three advisories.
`npm audit --omit=dev` reported zero. The scheduled full dependency review remains due.

### Independent panel status icons

After comparing the [larger text bar](#panel-assessment-hierarchy) with an icon-only
variant, the owner chose separate network and device indications (UI-016/040, DEC-241).
Status no longer ranks faults or formats a device message. Both pages use the same
fault predicate. The Devices summary identifies the first affected device and opens
it directly, including from later list pages. Network retains setup instructions.

Host tests verified fresh and stale weather, offline and setup states, a fault during
fallback, recovery and a hardware fault with operational readings. All 16 SDL scenarios
passed. A temporary LVGL sweep checked 31,687 layouts including all minutes, integer
temperatures from −150 to 100 °C with each weather state, network and fault combinations,
levels and causes. The smallest horizontal gap between bar objects was 4 px. The widest
heading used 293 of 302 px and the widest cause used 301. No string needed abbreviation.
The copied view shrank from 1,598 to 1,568 bytes. Root carousel use in the valid scenario
was 42,520 of 65,536 bytes including the additional warning icon.

All 14 check stages passed. Removing notice formatting saved 240 bytes relative to the
larger text bar. The ordinary app is 1,863,440 bytes, up 3,744 bytes since the indoor
brightness build. USB wrote only the application. LAN matched ELF `268b058b201a…`,
revision 49, all six inventory entries and the four unchanged Web assets.
All six drivers were operational at 124 s. At 432 s time was valid, MQTT was connected
and all six drivers had successful readings within 1.1 s. Icon combinations were tested
in LVGL without forcing hardware failures.

### Panel assessment hierarchy

Removed the redundant Room condition caption under UI-038. Its 149 px cutoff had
reduced longer assessments to the same size as the cause. Compared three LVGL variants
at 320 × 480. The owner selected the colored Montserrat Bold 48 assessment and light
32 px cause. Reading rows retain their positions. No font was added.

All 16 SDL smoke scenarios and focused Clang-Tidy passed. In the valid scenario
root carousel use fell from 42,680 to 42,288 bytes. The ordinary image shrank by
256 bytes to 1,859,440 bytes. USB and LAN verified this interim build before the
owner requested a larger status bar.

Increased clock and temperature from 18 to 24 px, weather icons from 24 to 28 px
and network and fault icons from 20 to 24 px. Notices use 24 or 18 px. A temporary
LVGL check exercised 6,664 layouts, including all 1,440 times, unset time, 251 integer
temperatures with all 20 weather states, Wi-Fi and device messages, levels and causes.
The longest heading and cause used 293 and 301 of 302 px. No abbreviation was needed.
The simulator retains overlap checks for a wide time with a long fault or temperature.

The 16 scenarios passed again. Regenerating stale icon headers for the analysis build
cleared the missing-symbol errors in focused Clang-Tidy. The Web double build passed.
The larger icon masks added 4,240 bytes, bringing the ordinary app to 1,863,680 bytes.
After the app-only USB flash, LAN matched ELF `43cb2018248e…`, all four Web assets,
settings revision 49 and the six accepted devices. At 126 s all six had successful
reads within two seconds. Local time was valid, weather fresh and MQTT connected.

### Indoor automatic brightness

At 58.6 lx before the update VEML7700 reported no errors. The owner found the panel
dim and noticed brief shadows. Changed [DEC-237](DECISIONS.md#brightness-modes-dec-237)
under UI-024 without changing lux conversion, preferences or mode defaults.
At 50 lx with Night–High bounds the calculated LCD PWM duty rises from 26% to 47%.
This is a control value. Panel luminance was not measured.

Host tests exercised passing shadows, sustained changes in both directions, sample reuse,
deadband, endpoints, loss and recovery. RGB tests checked monotonic fades, repeated
targets and room transitions with identical physical codes.

All 14 check stages passed. The ordinary app grew by 368 bytes to 1,859,696 bytes.
USB wrote only the app. LAN matched ELF `f344eda21de2…`, Automatic Night–High at
revision 49, all six inventory entries and all four unchanged Web assets.
Across 24 LAN observations VEML7700 returned 55.9–57.3 lx without errors.
The owner liked the result. Individual shadow durations were not reported.
At 124 s all six drivers were operational with successful readings within 1.2 s.
Time was valid, MQTT connected and weather fresh. The API does not measure optical output.

### Panel Status line

Compared left and right weather placement in the 320 × 480 LVGL simulator. A centered
clock separated the device model from the reason. [DEC-241](DECISIONS.md#panel-status-line-dec-241)
keeps time on the left, weather centered and Wi-Fi on the right. A notice has a single label
and an MDI icon. The selected weather source remains in System → Services. Web retains advice.
Row pitch increased from 57 to 66 px and the column gap from 9 to 24 px.

Host cases cover invalid time, missing fields, stale data and fault priority. All 16 simulator
scenarios passed after correcting a one-pixel overflow. Setup, weather return, clock changes,
screen rebuild, recovery and Back were exercised. Root carousel use reached 42,680 of 65,536
bytes in SDL. The copied main view shrank from 1,712 to 1,598 bytes.

All 14 check stages passed. The ordinary image grew by 13,456 bytes to 1,859,328 bytes
including the compiled weather and connectivity glyphs. USB wrote the application only.
LAN matched ELF `0233c2ba6cf2…`, settings revision 49, all six accepted devices and the
four built Web assets. Only the shared SVG sprite and its generated JavaScript lookup
changed in the Web bundle. At 134 seconds all six drivers were operational with successful
reads within two seconds. Time was valid and MQTT connected.

At 442 seconds the API returned fresh weather data and all six drivers were operational.

The owner saw the left clock and right Wi-Fi icon, read the assessment and cause at 1.5 m
and labels and units at 50 cm, and confirmed comfortable Back access in Devices. This
closes 1.2.2 and 2.2.2, completing all 14 Ponytail and Impeccable findings. The remaining
TEST-026 scenarios are separate. The owner removed Daybreak without a scan.

## 2026-12-16

### Assessment palette

[DEC-240](DECISIONS.md#assessment-colors-dec-240) aligns the four assessment colors. In
Chromium at 390 and 1440 px, test responses exercised every level. Both chart canvases,
the point readout, headings, badges, highlighted reading and Diagnostics used the expected
colors. Connected stayed turquoise. The LCD projector test changed all four levels with
the same cached samples and retained the limited-accuracy dash flag and gap. All 16 LVGL
scenarios passed. The full 14-stage check passed. The ordinary image grew by 112 bytes to
1,845,872 bytes. The browser test bundle matched the embedded assets.

After USB app-only deployment, LAN matched the running ELF digest (`00fe8268c5fb…`), all
four Web assets, settings at revision 49 and six inventory entries. On the station, Chromium
confirmed the Fair heading and highlighted value were both gold and Connected was turquoise.
Returning from Diagnostics and Settings repeated none of the eight compact chart reads.
At 133 seconds all six drivers were operational. The oldest successful read was 2.4 seconds
old, time was valid, MQTT was connected and weather was ready.

### Web and panel audit follow-up

The [December 16 review](audits/UI_REVIEW_2026-12-16.md) records the original 14 findings.
The [panel acceptance plan](../PLAN.md#final-display-ui-01) tracks the remaining physical checks.
Chromium used the bundled client and local responses at 320, 390, 768 and 1440 px. No form
was submitted. On mobile a 750 ms configuration delay left Device password at y=80 after load.
Failure, manual destination change and leaving Settings also passed. Expert retained the
unsaved brightness selection. Impeccable signals fell from 26 to 9 at 390 px and 23 to 6 at
1440 px. The placeholder contrast, 11.2 px sensor text and skipped heading signals cleared.

Under WEB-011/012, switching away and back added zero suffix reads after the initial eight.
The retained snapshot showed Updating until a 304. Simulated background and return triggered
eight conditional reads. After one injected 503, Retry fetched only the failed series.
Eight isolated samples kept eight collecting messages without drawing points. With virtual
time, all eight plots gained lines after the next five-minute refresh without a reload. Disclosure,
keyboard steps and touch controls still worked on the 24-hour chart (HIST-008).

All 16 SDL/LVGL scenarios passed. System lists the three services and leaves their individual
states in the detail view. Details hide root dots. Back retains its 62 px square touch area
and moves from 10 to 18 px off both edges. Units and diagnostic labels now use Montserrat 18
in place of 14. The long network fixture initially overflowed by two pixels. Reducing the field
gap restored fit. [DEC-239](DECISIONS.md#reading-distances-dec-239) keeps both physical reading
tasks and bezel clearance open for TEST-026. Synthetic coverage does not verify physical touch.

The full gate passed all 14 stages. The ordinary image grew by 544 bytes to 1,845,760 bytes.
USB app-only deployment verified the write. LAN matched the running ELF digest, all four Web
assets, settings at revision 49 and the six accepted devices. On the station, Chromium confirmed
eight initial mini-chart reads, zero repeated reads through Diagnostics and Settings, 14 px
sensor details, Automatic mode and no page errors. The owner deferred physical checks 1.2.2
and 2.2.2.

At 128 seconds of uptime all six drivers were operational with successful readings under one
second old and no acquisition errors. Time was valid, MQTT usable and weather ready.

## 2026-12-13

### Fixed and automatic brightness endpoints

On the [shared brightness image](#independent-rgb-timing) the owner covered VEML7700 for a
Fixed Night → Low → Medium → High → Low pass. We switched from Low to Automatic
Low–Medium at 0 lx, then from Automatic to Fixed Medium and back under a flashlight
at 16,349 and 19,235 lx (UI-024/030, CFG-014). During the return to darkness,
Automatic held revision 14 across intermediate samples from 0.54 to 974.4 lx.
All 99 observed light samples were current with zero acquisition errors. The owner
confirmed smooth automatic adjustment.

We repeated the fixed levels at eight-second intervals from Night through Low and
Medium to High and back, then selected Automatic. VEML7700 read 0 lx at every
change. The owner distinguished all four levels on the LCD. The two runs accounted
for revisions 7–15 and 16–23 respectively. Both restored the original settings.

Revision 23 and all six brightness settings survived an [unexpected restart](#unexpected-bench-restart).
The next pass cycled Night → Low → Medium → High → Medium → Low four
times at five-second intervals, finishing on Night. Every observed change had a
current 0 lx sample and Good room status. The owner distinguished all four levels
on green and saw a smaller range than on the LCD. The build uses green codes
3, 6, 8 and 14, versus
LCD backlight duties 41, 369, 1,475 and 4,096 out of 4,096. These are control
values. No optical power or flash write counts were measured.

At revision 49 all six original brightness settings matched, including Automatic
Night–High. All six environmental sensors matched and were operational, MQTT was
connected, time was valid and weather was ready. No firmware or calibration changed.

### Unexpected bench restart

No power intervention was reported and the test issued no reset. About
28 seconds after restoring Automatic at revision 23, macOS logged hardware
connection loss on the native USB interface at 22:35:30.384 local time and
re-enumeration at 22:35:30.691. This was the only such pair observed during
the brightness trials. The board's uptime placed startup at about 22:35:31.
Platform diagnostics reported `power_on` (1). The pinned ESP32-S3 reset mapping
distinguishes this from software, watchdog, panic, USB and brownout reports.
The observations establish neither the electrical cause nor the order of the
reset and USB loss. The next four brightness cycles completed without another
restart. At six minutes the original image, inventory and current readings were healthy.

Even light contact can reportedly disrupt this prototype. BENCH-RESET-01 was closed. A loose connection remains an unconfirmed explanation.

### VEML7700 saturation and recovery

On the [shared brightness build](#independent-rgb-timing) with Automatic Night to High,
the owner swept a flashlight past VEML7700. The first 61 distinct samples covered
60.05 seconds. Three full-scale runs lasted 2, 6 and 1 samples. Each reported
raw 65,535 and saturation, with the conversion indicating a lower bound of about
49,508 lx. In each case the next acquisition one second later was below full scale.
All samples were current, the driver stayed operational and its error count stayed
zero. This covers LIGHT-003/004 saturation and return, not a lost I2C connection.

An independent host sweep of all 65,536 raw codes through the driver and policy kept
Low to Medium monotone and bounded. At raw 3,720 to 3,721 the high-light correction
changes the estimate from 999.94 to 1,075.23 lx. Both select the same upper endpoint.
No firmware or device settings changed during the test.

### Independent RGB timing

The shared policy publishes a single position. LCD and RGB own their mappings under
[DEC-237](DECISIONS.md#brightness-modes-dec-237). A 100 to 110 lx change previously shortened
the green-to-red fade from 870 to 500 ms, the 400 ms connection blackout to 160 ms and the
400 ms gap in the fault pair to 110 ms in separate host replays. The RGB projector now
adjusts unmodulated colors at the current animation phase. The station keeps its existing
light cadence, 10 ms animation deadlines and single-pixel fractional transport. Identical
steady codes and black holds need no additional brightness wake.

Host regressions cover live adjustment, startup zero, retargeting, unchanged endpoints
and complete signal holds. A separate host sweep checked 36,012 directed room fades over
3,001 positions, plus 480,160 frames each for black and the room-color gap. These are
projected frames. Physical legibility with the diffuser remains open under TEST-026.

All 14 full checks passed, including ASan/UBSan, static analysis, reproducible Web
assets and driver exclusion. The ordinary image is 1,845,216 bytes (+256 since
[shared brightness](#shared-brightness)). The ESP32-S3 trial ELF and partition table
matched the expected board. USB app-flash and a full image checksum verified the ELF digest.
After owner authorization, the separate 32 KiB `enenra_data` erase was verified before
restarting for schema 12. System NVS, the partition table and bootloader were untouched.

After Wi-Fi commissioning, LAN matched the running ELF and all four served Web assets.
At 201 seconds the registry was ready with 25 settings, Fixed High, Night to High limits
and the 23:00–07:00 schedule. All six re-enrolled identities matched the pre-reset digest.
All six drivers were operational with successful readings less than two seconds old and
zero acquisition errors. VEML7700 returned current zero lux. System health and time were
valid. The owner password was configured. A request without it was rejected with HTTP 401
and left revision 2 unchanged.
After restoring the location, time zone, MQTT and weather settings, SNTP was valid, MQTT
published multiple generations without errors and weather returned HTTP 200. A light
change from 0 to 9,893 lx at revision 5 occurred in Fixed High, so it only verifies
input acquisition. The subsequent authenticated change to Automatic was applied at
revision 6 with Night and High limits. LAN samples captured 0, intermediate values
and 10,273 lx, then darkness again. The revision remained 6. The owner confirmed smooth
changes on both outputs. At ten minutes all six environmental devices and VEML7700
reported zero acquisition errors. The API does not measure optical output or count flash
writes. Final night testing still needs the intended diffuser.

### Shared brightness

Device Preferences controls LCD and RGB together under [DEC-237](DECISIONS.md#brightness-modes-dec-237).
Schema 12 replaces the independent RGB setting. Six descriptors use 14 value bytes.
Applying a level changes both physical outputs without restarting the current RGB signal.
The brightness policy runs at most twice per second and retains one light fraction in RAM.
It adds no task, sensor polls or periodic storage.

Host tests cover the transitions, light loss, time boundaries and registry validation.
Local browser fixtures covered 320, 375 and 1440 px, including a build without automatic
mode, invalid drafts and the fields sent on apply. The ordinary image is 1,844,960 bytes
(+2,256 against the ordinary LCD build below). Driver exclusion passed. No target change.

### LCD brightness trial

The owner saw no change with the trial build. In pinned ESP-IDF 6.1.1,
`ledc_set_duty_and_update` checks for the hardware fade service. The GUI already owns
transitions, so that service was absent and the error path restored full brightness.
Use the single-writer pair from `ledc_basic` and let LEDC own GPIO18 from startup at zero
duty until the first frame. This also removes the duplicate GPIO reservation warning.

App-only flash and LAN verified the corrected trial build (1,843,648 bytes).
Settings revision, settings digest and six accepted records matched the navigation build.
The trial runs once per boot at 1000, 600, 300 and 100 perceptual units for five seconds each,
then uses automatic control over the whole interval. USB readback confirmed 4096, 1475, 369 and
41 counts at 5 kHz. The ordinary build omits the sweep and readback and stays at fixed maximum
(1,842,704 bytes, +8,144 over navigation, including the LEDC driver).

GPIO18 uses one 5 kHz 12-bit LEDC channel with quadratic duty and an 800 ms LVGL transition.
The provisional curve maps 0–1000 lux logarithmically between night and day. Missing samples
hold the last automatic target or use medium before the first sample. Focused host tests cover
fixed levels, local intervals across midnight, missing time, bounds, saturation and loss of light
data. The owner confirmed visible dimming on the corrected trial. Response to changing ambient
light remains open.

### Backlight input check

On the [navigation build](#panel-navigation-icons), four consecutive VEML7700 snapshots over
4.3 seconds were operational, current, unsaturated and less than one second old. Raw and lux
were zero with no recorded failures. The owner confirmed the sensor was uncovered in a dark
room. Response under changed illumination remains unverified.

The navigation adapter drove GPIO18 high after the first frame. For dimming, use the pinned ESP-IDF
6.1.1 [LEDC driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/ledc.html)
and its `ledc_basic` and `ledc_fade` examples. One PWM channel suffices.
[lightbulb_driver](https://components.espressif.com/components/espressif/lightbulb_driver)
adds lamp and color controls the single backlight does not need. The configuration registry
requires every descriptor to have a stored entry. New settings therefore affect existing
configuration even if the driver itself can be tested independently.

### Panel navigation icons

Following the [owner's panel check](#panel-readability-preflight), the detail header uses an
inset MDI back arrow. Previous and Next use chevrons beside the page number. A footer prototype
crowded Back against Previous and obscured factory-reset guidance on the recovery screen.
The header keeps the existing touch areas and leaves the instructions visible.

All 16 SDL scenarios passed, including simulated pointer presses on the icons, disabled Next,
reverse paging and return to the originating page. The shared Web build reproduced twice and
all 37 referenced symbols resolved. The simulator and target masks matched. Three 32 px A8
masks cost 3,072 bytes before descriptors. The ordinary image is 1,834,560 bytes (+3,312 vs
[diagnostics cleanup](#current-diagnostics-contract)), including 101,131 bytes of Web assets.

USB `app-flash` verified the written application. LAN matched the ELF digest, all four Web assets,
settings at revision 6 and the six accepted records. The LAN browser displayed heap, PSRAM
and task stack cards on opening and reloading detailed diagnostics. Three monitor samples
over one minute succeeded with no skips. At 142 seconds all six sensors were operational
with readings under two seconds old and no acquisition errors. GUI diagnostics were available,
SNTP was synchronized, MQTT usable and weather ready. Physical review of the revised controls
remains open.

### Panel readability preflight

For `FINAL-DISPLAY-UI-01`, the LAN build digest matched the [shared Web reading rows](#shared-web-reading-rows)
deployment. The local simulator passed all 16 scenarios including root wrap, paging,
Back and idle return. The station stayed on its existing build.

On that deployment the owner found Status readable at about 1.5 m and the update rhythm
comfortable. Both directions across Status and Devices, the position dots, paging, Back to the
originating list page and the one-minute idle return passed. The Back control needs more clearance from the bezel.

The [Waveshare panel dimensions](https://www.waveshare.com/wiki/3.5inch_Capacitive_Touch_LCD)
give a nominal 0.153 mm per pixel. The smallest button side (62 px) is about 9.49 mm.
The minimum calculated RGB565 contrast across the selected opaque text tokens and the canvas,
panel, raised and canvas-glow backgrounds was 5.07:1. This excludes disabled opacity, antialiasing
and physical lighting.

The 4 mm and 2.5 mm minima in `UI-027` correspond to at least 27 and 17 pixels.
The normal digit-only subset has 29 px digit boxes, dropping to 22 or 17 px for wide values.
Digit height is a proxy for numerals, not a measured lowercase x-height. Montserrat 32 has a
17 px lowercase x, but the 14, 18 and 24 fonts used for units, labels and details have only
8, 10 and 13 px respectively. Supporting text thus falls short even before physical review.
Keep `Q-UI-003` open for a layout or text-role decision and `TEST-026` for on-panel verification.

### Current diagnostics contract

The resource verdict and obsolete Web fallbacks were removed under `DEC-234`.
The local image measured 1,831,248 bytes (−288), leaving 2,363,056 bytes per OTA slot.
A fixture served host-encoded platform JSON. The browser showed
distinct stack readings and absent PSRAM before and after reload. The monitor recorded all
three synthetic samples. After requiring endpoint timings, all 48 tool tests, portability
and replay of the same log passed. No target interaction.

### Review of hard limits

`LIMITS-01` keeps the history memory budgets (HIST-005) while allowing a smaller layout.
The embedded check distinguished comments and literals from forbidden code in 13 fixtures.
A simulated 14-day monitor run recorded 337 hourly samples. The browser passed 18 password
creation and replacement cases with a mock API (SEC-005). Context warnings
remained visible in both output modes and structural failures still blocked checks (DEC-235).
After separating the display condition update for Clang-Tidy, all 16 SDL Status captures
matched byte for byte and ten navigation scenarios passed. All 14 full checks passed.
The local image is 1,831,696 bytes (+48), including 101,064 bytes of Web assets (+44).
No target interaction.

### Workload-based resource acceptance

`RESOURCE-CRITERIA-01` revised `Q-NFR-005` under `DEC-234`. The ordinary image is
1,831,648 bytes (−128), leaving 2,362,656 bytes in each OTA slot. Web gzip totals 101,020 bytes
(−135). Linked internal data and BSS sizes were unchanged. This build remains local.

Web type and regression checks, 45 Python tool tests, portability, context and skill validation
passed. A 1280 px browser fixture showed neutral cards for a low heap, a healthy Web stack and
absent PSRAM. Synthetic monitor logs verified largest-block observations, stack sizes and
legacy gaps. The slot check covers both maintained partitions and the exact fit boundary.
No new target or sustained evidence was collected.

### Host resource comparisons

Repeated [offline comparisons](../CONTRIBUTING.md#build-and-monitor-comparisons)
with ESP-IDF 6.1.1 matched the [deployed ELF](#shared-web-reading-rows) with zero
size deltas. The local baseline was 1,313,952 bytes below the former NFR-008 limit.

All 44 Python tests passed. Monitor fixtures covered NFR-009 boundaries, SDK and sampled
minima, recovery, gaps, uptime drops, older logs and mixed builds. No target or soak test
was run for NFR-011/016 or TEST-020.

### Shared Web reading rows

`WEB-STATUS-ROWS-01` applies one layout to all Web Status groups (`WEB-012`, `DEC-233`).
Type checking and the history tests passed. Chromium fixtures covered one through four gases,
paired particles and microclimate, a stale reading, a quality tooltip and resizing across
431/432 and 639/640 px of card content. At a 390 px viewport both paired cards grew from
249 to 250 px each with the same sample data.

USB verified the 1,831,776-byte application, down 48 bytes from the unflashed `DEC-232`
build. The four compressed assets total 101,155 bytes, down 42. LAN matched the ELF digest, all four assets,
settings at revision 6 and six accepted devices at inventory generation 1. LAN Chromium
verified eight readings in rows at 390 px, mixed rows and columns at 768 px and columns
at 1440 px. At 126 seconds all six sensors were operational with successful readings less
than two seconds old. Time was valid, MQTT usable and weather ready. This deployment includes
`DEC-232`. Manual testing confirmed station Web access through the forwarded domain and port.
Captive navigation remains unverified on this build.

## 2026-12-11

### Captive redirect on the LAN listener

A read-only check sent a request to the LAN listener with a synthetic DNS Host and translated
external port while captive access was inactive. The root returned `302` with the station's
receiving IPv4 address and HTTP port. The same Host on the station API returned `403`. The
ordinary LAN root returned `200`, while an unknown LAN path also redirected. The route and
error wrappers use the captive fallback without checking AP ingress. This reproduces the
reported redirect without changing the router or station. See `NET-012`, `SEC-008` and `DEC-182`.

Plain port forwarding with a DNS name reportedly worked on an earlier image.
Before the authority check, the station served registered Web and API routes directly and used
a relative `Location: /` for unknown paths. Its mutation guard checked Origin against Host.
A later change added the receiving-address/port authority check to all registered routes and switched
the fallback to an absolute address. Restoring explicit external addressing requires revisiting
`NET-006` and `SEC-008`. The exact earlier image is unknown.

This exception covers manual forwarding experiments. `DEC-232` permits a valid external
Host and port for a non-local IPv4 TCP peer on the STA address. It uses existing ESP-NETIF
state and the actual socket peer, retains local Host checks and ordinary mutation validation,
and limits absolute redirects to the active AP address. A router that also rewrites the peer
to a local address retains the local Host rules.

The normal and sanitized host suites passed (39 tests each), including mapped IPv4 endpoint
and peer capture, external-port Host/Origin checks and rejected local peers. Scoped formatting
and live-link checks passed. The ordinary ESP-IDF image is 1,831,824 bytes (+624). The global
format check also reports pre-existing edits in display sources outside this change.
The image was not flashed. A follow-up used a temporary HTTP listener on a separate LAN host.
Two external requests reached it through the manual port forward
with a public IPv4 TCP peer. This confirms the peer condition for that forwarding path.
The listener was stopped. The firmware and captive behavior still need target verification.

### Stable Status spacing and updates

`PANEL-STATUS-STABILITY-01` follows the owner's physical screen feedback. The display has more
vertical space between condition, cause and advice. Each reading reserves a nine-pixel gap before
its right-aligned quality glyph and uses tabular large digits. The station coalesces sensor arrivals
into a complete display snapshot at most twice per second. The existing latest-only queue and
partial SPI transfers remain in use. Perceived motion on the physical panel remains under `TEST-026`.

All 16 SDL smokes passed. The added check swaps `111` for `888` and changes the reading label and
quality; the value width and both widget positions stay fixed. Render review covered the open layout,
stale age, limited history and two-line advice. USB verified the 1,831,200-byte image, down 8,096
bytes from the typography follow-up after removal of its extra Bold font subset. LAN matched the ELF digest, all four Web assets,
configuration revision 6 and all six accepted devices in inventory generation 1. At 126 seconds
all six sensors supplied fresh readings and SNTP, MQTT and weather were ready.

### Panel Status typography follow-up

Status now uses Montserrat Bold for the main condition and cause. Reading labels prefer 18 px,
with a width-based fallback, and the large values keep their 40 px nominal size. The chart strip
stays clear of the value. The index unit beside `VOC` and `NOx` carries the measurement semantics.
The projector test, render checks and all 16 SDL smokes passed at the target resolution.

USB `app-flash` verified the 1,839,296-byte application. It added 8,816 bytes to the first open-layout
build and 39,776 bytes to the preceding Web-only image. LAN matched the ELF digest, four Web assets, configuration
revision 6 and all six accepted devices in inventory generation 1. At 123 seconds all six sensors
had fresh readings and SNTP, MQTT and weather were ready. Physical readability and night mode
remain under `TEST-026`.

### Open Status layout on the physical display

`PANEL-STATUS-READABILITY-01` implements [DEC-231](DECISIONS.md#keep-the-physical-status-open-and-legible-dec-231).
Status places the condition, dominant reason and conditional advice above unframed metric groups.
The matching current reading has in-place emphasis. Shared quality glyphs replace summary labels
for limited, warming, invalid and unavailable readings. Stale readings retain a dash and age.
The hardware fault stays visible in the footer and trend lines run below the readings.

The display projector test and all 16 SDL smokes passed. At 320 × 480, render review checked complete
formaldehyde and humidity advice, warming and limited glyphs, stale age, unavailable input and the
persistent device fault during fallback. The revised carousel used 41,904 bytes in SDL against the
65,536-byte target LVGL pool. Physical distance, night mode and smaller labels remain under `TEST-026`.

The deployable app is 1,830,480 bytes (+30,960). Montserrat glyph subsets saved 184,272 bytes against
the prototype with complete stock fonts. USB `app-flash` verified the written application. LAN matched
ELF digest and all four bundled Web
assets. Settings revision 6 and all six accepted devices in inventory generation 1 matched their
pre-flash digests. At 126 seconds all six sensors were operational with fresh readings. SNTP, MQTT
and weather were ready.

### Cause-first Web Status deployment

`WEB-STATUS-ATTENTION-01` implements [DEC-230](DECISIONS.md#show-the-room-condition-cause-before-the-action-dec-230).
Web type and history tests, the design detector and the ordinary firmware build passed. Chromium
fixtures switched the cause among PM2.5, CO₂ and humidity while measured tile positions stayed fixed.
They also covered Good, missing and retained data, independent reading-quality indicators and
the alert width at 320 and 390 px.

USB `app-flash` verified the 1,799,520-byte application (+192). LAN matched the ELF digest and four served assets totaling
101,197 compressed bytes. Configuration revision 6 and all six accepted devices in inventory
generation 1 retained their pre-flash digests. LAN Chromium showed the cause above the advice and
highlighted only humidity among eight readings, with a 60 px alert at 390 and 1280 px.
At 128 seconds all six sensors were operational with fresh readings. SNTP was valid, MQTT was
usable and weather was ready.

### Cause-first Status preview on live readings

For `WEB-STATUS-ATTENTION-01`, the bench reported low humidity under Room condition Poor.
Chromium measured the served Status, then replayed the station readings in an isolated prototype
with the same Web assets. The cause appeared before the live advice and all eight readings kept
their order. The advice wrapped onto two lines at 320 px and fit on one at 390 and 1280 px.
The final compact alert measured 80, 60 and 60 px, respectively. All three viewports fit
horizontally. At 1280 px the fixture transition from Good to a warning moved the grid down as a
unit by 77 px, compared with 96 px in the earlier prototype. The order and dimensions of the
eight readings matched. This is prototype evidence for `DEC-230`.

### Adaptive Web Gases layout

`WEB-GASES-LAYOUT-01` implements [DEC-229](DECISIONS.md#stack-web-gas-readings-in-narrow-cards-dec-229).
The card switches from rows with trends at the right to a grid with trends beneath the values as
its available width increases. Web type and history tests passed. Chromium fixtures at 320, 390,
600, 768 and 1440 px covered two through four gases, stale formaldehyde, quality details, neighboring
groups and resizing an open page.

The deployable app is 1,799,328 bytes, up 448. USB `app-flash` verified the written application.
LAN matched the ELF digest
and the four served assets totaling 100,990 compressed bytes. Configuration revision 6 and
accepted inventory generation 1 matched their pre-flash digests. LAN Chromium verified the list at
390 px and four columns at 1440 px on the running station.
At 143 seconds all six sensors were operational with fresh readings. SNTP and MQTT had recovered.
A later read-only check confirmed the same running image and ready weather data.

### Web refresh with an offline sensor

On the [running bench build](#shared-connection-reminder), a 390 px LAN Status tab stayed open
across a five-minute rollover. Live temperature and last-reading age advanced. With SFA40 unplugged,
the Formaldehyde tile showed a dash while both history windows advanced. The history API moved the
range end from 3,000,000 to 3,300,000 monotonic milliseconds and retained the last recorded interval.
The compact plot redrew and the center of the open 24-hour chart reported the new window time.
The CO₂ tile briefly showed a dash when the API marked the input unavailable and SCD30 was initializing.

The production bundle also passed a 390 px Chromium fixture for foreground cadence, suspended reads
while hidden, and immediate station and history refresh on simulated visibility return. Web observation
and HTTP read checks passed. The mobile Safari lifecycle was not exercised.

### SFA40 return after reconnection

The [running bench build](#shared-connection-reminder) recorded two SFA40 recovery writes with NACK
300 seconds apart. After the last NACK, the same accepted sensor passed recovery 300.710 seconds
later and published the first current formaldehyde reading another 60.825 seconds later.
The sensor was operational and sampling at the read-only LAN check. The current reading was
accuracy-limited and the 30-minute assessment was provisional, consistent with `SFA4X-003`,
`SFA4X-004`, and `AQI-021`. The physical reconnection and the screen update were not timed.

## 2026-12-10

### DIY indicator counts

For [DEC-228](DECISIONS.md#use-one-centered-status-indicator-dec-228), the quick checks passed.
The ordinary one-pixel image stayed at 1,798,880 bytes. In an isolated ESP-IDF build the RGB
component compiled for three and five pixels. Configuration rejected 0, 2, 4, 6, 7 and 64
with the requested count in the error. Historical encoder checks below cover the former range.
No flash or strip test was performed.

### Shared connection reminder

`RGB-CONNECTION-01` extends the [approved fade](#configured-wi-fi-reminder) under
[DEC-227](DECISIONS.md#share-the-connection-reminder-across-services-dec-227).
Host tests cover independent waits, eligibility, concurrent failures, weather cadence,
expiry, disabled services and the shared repeat limit. No live outage was induced.
An ASan/UBSan replay drove the station policy and RGB projector together for 45 simulated
minutes (270,000 frames). It saw 27 reminders across link loss, broker failure and a failed
15-minute weather schedule. Broker recovery during the weather outage preserved the cadence.
The first full run flagged the two existing optional initializers in `web/status_api.h`.
Explicit `std::nullopt` preserves their empty defaults. The station analysis retry and all
14 full checks passed, including sanitized host tests, Clang-Tidy and target profiles.

Ordinary USB `app-flash` verified 1,798,880 bytes (+400 from the Wi-Fi-only image).
LAN matched the ELF digest.
Settings revision 6 and accepted inventory generation 1 retained their digests.
At 135 seconds all six sensors were operational with fresh readings and no acquisition
errors. MQTT was connected, SNTP valid and weather ready. The assessment retained the
pre-existing degraded input quality. The bench uses a 15-minute effective weather interval.

### Configured Wi-Fi reminder

`RGB-WIFI-01` implements [DEC-226](DECISIONS.md#briefly-darken-the-room-color-for-sustained-wi-fi-loss-dec-226).
The temporary USB app simulated only RGB inputs for 130 seconds at bright.
It shortened initial confirmation to three seconds, exercised adjacent cyan and magenta
signals and ended with two reminders a minute apart. The owner accepted the rhythm.
LAN confirmed the image, unchanged settings and inventory, and six operating sensors.
The trial kept Wi-Fi connected after boot. An actual sustained outage remains untested on hardware.

Host tests cover eligibility, the ordinary two-minute wait, cancellation, priority,
physical zero, repeat timing and return to the live room color. The quick gate and focused
RGB and network Clang-Tidy passed. Station analysis still reports the two pre-existing
redundant optional initializers in `web/status_api.h`. The sanitizer replay matched all
9,600 earlier color samples and checked encoding for one, two and 64 pixels.
A separate sanitizer sweep checked 387,200 frames at 10 ms intervals across all four room
colors and four brightness settings. Three reminders per case reached exact zero and returned
monotonically. Explicit off stayed dark throughout.

Ordinary USB `app-flash` verified 1,798,480 bytes (+928 from the preceding ordinary image).
LAN matched the ELF digest.
Settings revision 6 and accepted inventory generation 1 retained their digests.
At 135 seconds all six sensors were operational with readings under two seconds old and
zero acquisition errors. MQTT was connected, SNTP valid and weather ready. The assessment
still reported degraded input quality, as it did before the trial.

### Separate consecutive RGB signals

`RGB-PAUSE-01` follows the [RGB transition trial](#rgb-transition-trial). The owner could
perceive a single cyan-to-magenta change when the next fade started immediately on return
to the room color. Two temporary USB builds requested alternating signals while the previous
pattern was still running. LAN confirmed both images and the original settings and inventory.

- With 800 ms after each signal, the room color was visible but the signals still
  read as one group. The gap within the magenta pair was 400 ms in both trials.
- With 1,200 ms, the host replay checked 19 consecutive cycles at 10 ms resolution,
  including the exact deadlines to resume without a new publication. Host tests also cover
  changing room color and cancellation during the pause. The owner selected this interval.
  The quick gate and RGB Clang-Tidy passed.
- A third temporary image exercised a short recovery, escalation to a sustained
  fault and eventual recovery over the live room color. It injected only LED states. A host
  replay checked the full 150 seconds in 10 ms steps, including two magenta pairs one minute
  apart and the final two cyan pulses 30 seconds apart.

Ordinary USB `app-flash` verified 1,797,552 bytes (+32 from the preceding ordinary image).
LAN matched the ELF digest.
Settings revision 6 and accepted inventory generation 1 retained their digests.
At 129 seconds all six sensors had fresh readings and zero acquisition errors. MQTT, SNTP and weather worked.

### RGB transition trial

`RGB-FADE-01` implements [DEC-225](DECISIONS.md#pace-rgb-fades-by-color-change-dec-225).
The owner compared two temporary app-only builds on the single GPIO48 pixel at bright.

- In the first comparison, blue marked whole steps and violet marked
  quarter steps. Both included a green brightness sweep. The owner saw fewer steps with violet
  but found the 210 ms orange-to-red change abrupt in both. Marker changes drew attention.
- The owner accepted the second sweep. It omitted markers and brightness exercises,
  kept quarter steps and allowed 620 ms for orange to red, 860 ms for green to amber and
  1,180 ms for green to red. Both USB writes verified and matched LAN diagnostics.
- The ordinary projector reproduced all 9,600 requested samples of the 24-second sweep in a
  temporary host comparison. The same ASan/UBSan harness checked encoder bits and latch placement
  for 1, 2 and 64 pixels. Only one pixel was physically tested. The quick gate and both RGB
  Clang-Tidy checks passed. An additional station translation-unit check reported two existing
  redundant optional initializers in `web/status_api.h`. Host tests cover all 36 directed room
  changes across lit levels, interruptions, pulse timing and startup. A separate host sweep checked
  two repeat periods per pattern and cancellation at every 10 ms point in the first 2.6 seconds.
- For the owner's two-minute pulse review, temporary image injected irregular healthy,
  recovery and fault transitions into the LED projection at uptime 20–140 seconds. It included
  complete patterns, early cancellations and changes between pulse types over the live room color.
  The owner found the fades smooth but saw an interrupted second magenta pulse. The owner
  chose to finish the entire pattern and then apply only the latest state.
- The next image replayed the same timed inputs with that rule. A separate host replay
  produced 12 complete cyan signals and 12 complete magenta pairs. The counts describe
  projected frames. No sensor fault was induced. Both USB writes and LAN identities matched.

Use the existing ESP-IDF 6.1.1 simple RMT encoder and finite hardware loop. Its LED example
supplies the byte encoding pattern. The [led_strip 3.1.1](https://components.espressif.com/components/espressif/led_strip/versions/3.1.1)
refresh interface lacks the required four-latch burst with a fixed repeat count. No new dependency
or task was added. See [RGB output](ARCHITECTURE.md#rgb-current-state-output) for resource bounds.

The first ordinary build (1,797,328 bytes) ran between the color and pulse trials.
Ordinary USB `app-flash` verified 1,797,520 bytes (+736 from the previous Web history build).
LAN matched the ELF digest.
That image has no test schedule. Settings revision 6 and accepted inventory generation 1
retained their digests throughout. At 134 seconds all six sensors were operational with fresh
readings and zero acquisition errors. MQTT, SNTP and weather worked. The room assessment still
reported limited input quality during warm-up.

### Hold to repeat Web history steps

`WEB-HISTORY-HOLD-01` extends [DEC-224](DECISIONS.md#step-through-recorded-web-history-intervals-dec-224).
A 500 ms hold starts repeating recorded-interval steps every 120 ms. Release, scroll cancellation
or the end of recorded history stops the repeat.

Web type and history tests passed. Chromium fixtures at 320 and 390 px exercised a short tap,
repeat, release, cancellation, scroll and both bounds. Existing Web checks passed for pointer,
keyboard, touch, gaps and relative time. Ordinary USB `app-flash` verified the 1,796,784-byte
image, up 320. LAN matched the ELF digest
and the four assets totaling 100,551 compressed bytes. Configuration revision 6 and accepted
inventory generation 1 matched their pre-flash digests.
LAN Chromium at 390 px with emulated touch verified the hold gesture in both directions across
two real temperature intervals. At 188 seconds all six sensors were operational with fresh readings
and no acquisition errors. SNTP, MQTT and weather worked.

### Inspect recorded intervals in Web history

`WEB-HISTORY-INSPECT-01` added 44 px interval controls to the existing history view
under [DEC-224](DECISIONS.md#step-through-recorded-web-history-intervals-dec-224).
Web type and history tests passed.

- Chromium fixtures covered dense samples, gaps, missing wall time, provenance, quality and stable
  layout at 320, 390 and 1100 px. On LAN, emulated touch at 390 px selected the initial temperature
  interval and stepped both ways across two real intervals. Keyboard inspection passed at 1100 px.
- USB `app-flash` verified 1,796,464 bytes (+704). LAN matched all four assets (100,222 compressed
  bytes) and the ELF digest.
  Settings revision 6 and inventory generation 1 retained their digests. Six sensors reported fresh
  data with zero acquisition errors. SNTP, MQTT and weather recovered.

### Current-profile bands in Web trends

`WEB-HISTORY-BANDS-01` implements `DEC-223`. The selected history response includes three
boundaries per enabled side and the configuration revision. The history buffer and poll schedule
keep their existing bounds. The adapter decodes one fixed profile under the configuration lock,
then releases it before streaming. Its ETag distinguishes selected configuration revisions.

All 38 normal host tests passed. The double Web build matched at 99,519 compressed bytes. Chromium
at 320, 390 and 736 px verified four colors in both charts, quality dashes, gaps, point inspection
and recoloring under a revised profile.

The ordinary image is 1,795,760 bytes, up 1,600. USB app-only flash verified the image and LAN
matched the running ELF digest.
The four served assets matched. Configuration revision 6 and inventory generation 1 matched their
pre-flash digests. The LAN CO₂ response matched the active profile and pressure returned null
bands. Live Chromium at 390 px confirmed the temperature band tooltip and neutral pressure.
At 147 seconds all six accepted sensors had fresh readings, SNTP was valid, MQTT was usable,
and weather was ready.

### Coordinate-only weather location

`WEATHER-LOCATION-LABEL-01` removes the location name from persisted settings, Weather snapshots,
and Web Settings and Status under `DEC-222`. The two coordinates default to unset. A geocoding
selection fills the pair and offers an explicit time-zone choice. Schema 11 rejects older settings
records, so deployment requires settings reinitialization.

`./tools/check.sh full --metrics` passed all 14 stages. Normal and sanitized host checks passed
again at the new 20-descriptor, 2,309-byte capacity. The ordinary image rebuilt with the new
Kconfig defaults at 1,794,160 bytes, down 1,184 from the previous image. Chromium against the
production bundle with fixture API responses covered 390 and 1440 px, partial coordinates,
an explicit zero pair, place search, enabling weather and the weather panel.

With owner authorization, USB readback matched the maintained partition table, erased the
32 KiB project data partition, and installed the ordinary application. A separate flash digest
verification passed before reset.

After owner commissioning, read-only LAN checks matched the running ELF and observed a healthy
system, valid settings, six matched and operational sensors with zero acquisition errors, valid
SNTP time, and MQTT publishing with zero failures. WeatherAPI reported fresh current and hourly
data, with six forecast points and zero consecutive failures. The read-only configuration and
weather API snapshots agreed on the coordinate pair and exposed no location label. Captive
access was not independently exercised in this check. Uptime advanced throughout the checks.

### Bounded panel input

`TOUCH-BOUND-01` uses the pinned ESP-IDF 6.1.1 LCD I2C timeout field with the existing
100 ms bench transfer bound. FT6336U uses at most two transfers per read. An invalid read resets
LVGL input before it sees the release, which prevents a false click on the previous target.
The ordinary build and SDL navigation smoke passed. The owner confirmed live readings and swipes
out and back on the audit build. See the [subsequent bus fault test](#touch-fault-and-connected-reserve-follow-up).

### Web chart refresh

Inline-size containment stops uPlot's canvas width from setting the layout's minimum width.
The detailed chart retains inspection by bucket start while that point survives the update.
TypeScript, history fixtures and the bundled Chromium check passed. It covered a populated
844→390 px rotation, a cold 320 px load, updated tooltip values and clearing a removed point.

### Settings drafts across revisions

An incoming revision refreshes changed accepted fields, preserves unrelated non-secret edits and
clears secret drafts. TypeScript, the operation suite and the bundled Chromium fixture passed.
At 320, 390 and 1280 px the fixture covered four form saves, an unrelated preferences draft across
an MQTT save, a conflict changing the broker host, and rejected authorization. The fixture made
no changes to the station.

### Public configuration read path

`WEB-CONFIG-READ-01` captures validated public values and configured markers under the
configuration mutex, then serializes off-lock. Network candidate assembly uses the authoritative
snapshot under that mutex. It uses the existing scoped candidate scratch and never copies a full
credential-bearing snapshot into the HTTP reader. Configuration and time-zone responses now share
the 1 KiB buffer used by history. All 38 host tests passed, including absence of credential bytes
in the captured object and unchanged configured flags.

### LVGL widget footprint

`LVGL-WIDGETS-01` keeps the used widget types, layout engines and default theme. The pinned
component's examples depend on unused widgets, so examples and demos are disabled in the target
profile as well. The combined ordinary image is 1,798,080 bytes, down 62,160 (3.3%) from the prior
verified image. The ELF contains button, chart, image and label, with calendar, keyboard, menu and
table absent. The bundled carousel, device detail navigation and idle return passed SDL smoke.

### Station, history and HTTP

The station refreshes the model immediately on accepted measurements, source state transitions and
driver input deadlines. Repeated idle model work is coalesced within the existing 100 ms scheduler
cadence. Display trend geometry is reused when history revision and metric identity match. Its live
tone can still change with the current reading. Status returns compact fault entries, and device
detail remains in diagnostics. The bundled Chromium fixture checked the fault message and navigation.

History readers copy one metric in batches of eight buckets. The lock is released before JSON
writes. The suffix path gathers occupancy from stored counts, and the full path reuses capture
occupancy. Host cases cover both paths and expiration between batches. The final ELF places
24,872 bytes in Web snapshot storage, 27,230 bytes in the internal Web adapter including its
11,838-byte scoped mutation body, and 5,104 bytes in display projection storage.

The 14-stage gate passed. Protected-storage and no-sensor images measured
1,807,488 and 1,710,256 bytes respectively.

The station served the selected history series and the compact Status response after app-only
flashing. A read-only LAN Chromium check at 390 px exercised Status, history, Settings, Expert
fields and Diagnostics. The configuration and time-zone response bodies were byte-identical to
the previous image. Their HTTP data chunk counts fell from 28 to 7 and from 41 to 11 respectively.
The warmed station's Status response fell from 8,956 to about 5,600 bytes with no active faults.
Conditional GETs returned 304 for unchanged configuration and history. After warm-up, all six
accepted sensors were operational with recent samples and zero acquisition errors. SCD30 pressure
input was active, history gained samples, SNTP was valid and MQTT advanced without publish errors.
Mean serialized station-pass wall time fell from 2.87 ms to 1.61–1.64 ms in the sampled 30-second
windows. Scheduled lateness peaked at 10 ms in each of these windows.

### Runtime stack and heap

The first on-device observation reported a lifetime GUI stack minimum of 1,160 of 6,144 bytes
(18.9%) under display, Web and MQTT load, below the former 25% margin
([revised criteria](DECISIONS.md#size-resources-for-the-supported-workload-dec-234)).
Increasing the stack by 1,536 bytes to 7,680 left image sizes unchanged. The running
ELF matched and configuration revision 6 and inventory generation 1 survived.

The final bench reported 2,696 of 7,680 GUI stack bytes free (35.1%). Local Chromium read Status
history and Diagnostics concurrently. During the 25-second window, the HTTP sampler observed
85,955–101,031 of 256,715 internal heap bytes free (33.5–39.4%), and the largest free block was
31,744 bytes. The earlier lifetime low-water sum of 42,344 bytes (16.5%) held throughout that
window. ESP-IDF accumulates minima per region, which can occur at different times. Separate
startup and workload-timed measurements are needed to attribute the low-water value. Weather
was disabled, so concurrent weather TLS and sustained acceptance remain pending.

### Touch fault and connected reserve follow-up

The audit covered 13 items. The MQTT receipt fix was already present.

A temporary target build drove the already open-drain system I2C clock low once. An independent
timer bounded the hold. The normal FT6336U/LVGL read returned `ESP_ERR_INVALID_RESPONSE` in
108 ms. One controlled press produced zero clicks on the failed read. After SCL was released,
the next hardware read succeeded and a clean press/release produced one click.
The ordinary touch code and the 100 ms transaction setting were unchanged for this test.

Instrumentation distinguished startup from connected runtime. Before display setup the internal
heap had 193,099 free bytes. It had 169,035 after display setup, 99,159 after Wi-Fi/Web bring-up
and 101,059 after inventory. A later WeatherAPI TLS request while MQTT was connected dipped to
57,319 sampled free bytes before returning HTTP 200. This is below the 25% reserve.

The public configuration capture (2,600 bytes) and the station's inventory and driver-input
diagnostic projections (4,576 bytes combined) moved to fixed external BSS. The Wi-Fi static RX
pool and AMPDU window were reduced together to four frames. Free internal heap after inventory
rose from 101,059 to 118,323 bytes. On the four-buffer build the 10 ms sampler saw a minimum of
65,999 of 263,851 free bytes while WeatherAPI used TLS, two Chromium clients read Web pages,
and MQTT stayed connected. That sample cleared the 25% floor by 36 bytes. The SDK's regional
low-water aggregate was lower. Both Web clients completed their reads. A separate request
with MQTT connected delivered 36,065 response bytes in about two seconds with a sampled minimum of
77,287 free bytes. The run leaves a narrow sampled reserve and does not establish sustained or
worst-case connected acceptance.

The ordinary build is 1,795,344 bytes, 2,736 bytes smaller than the preceding ordinary build.
The full 14-stage gate passed, including protected-storage and no-sensor profiles. The ordinary
application was then flashed back and its running ELF identity matched the build. Public
configuration matched byte for byte with WeatherAPI enabled at revision 8. Inventory generation 1
retained all six matched devices. After warm-up they reported fresh readings and zero acquisition
errors. SCD30 pressure input, SNTP, mDNS, repeated MQTT publication, fresh WeatherAPI data and the
LAN Chromium smoke passed. The ordinary post-warm-up sample showed 107,855 free heap bytes and a 31,744-byte largest
block, and the weather and GUI tasks retained 2,124 and 2,696 stack bytes respectively.

## 2026-12-09

### Shared firmware code

Seven families shared unsupported responses and four providers shared probe updates.
Temperature and humidity shared range evaluation with independent trackers. Bounded byte
cursors removed duplication without moving protocol state out of drivers (`DEC-221`).
Both host suites passed (38 each), including version 1 network bytes and unsupported operations.
Production C++ shrank by 413 lines, including additions. The ordinary image went from
1,861,776 to 1,860,240 bytes. All three profiles passed and the deployed ELF matched.
Public settings (revision 6) and inventory identities (generation 1) were unchanged.
All six devices, MQTT and SNTP were operational after startup. Minimum free station task stack
was 3,788 bytes (previous boot 3,980), Web 2,104 bytes on both boots. These are boot observations
with different uptimes, not worst-case bounds.

On the repeat USB check, esptool found no changed sectors, verified the image and rebooted without
writing flash. The running hash and stored revisions matched. All six sensors reported zero
acquisition errors after warm-up. Temperature and humidity assessments were valid, history had
started, MQTT published and SNTP synchronized. A read-only Chromium check opened Settings,
Expert fields and Diagnostics. Physical panel acceptance remains open.

### Second simplification pass

`SIMPLIFY-02` / `DEC-221` keeps a written resume point for multi-step work. Seven drivers now
share diagnostic event construction. SCD30 and SCD4x share pressure validation and tracking
while retaining their command timing. All 16 SDL smoke scenarios passed in one simulator mode.

Chromium on synthetic data caught a late password reset after toggling Expert. Repeating the
same sequence after the fix preserved location and expert drafts, cleared the old password,
accepted immediate re-entry, sent only visible changes and reloaded the new revision. Switching
between revisions still replaces drafts. No live settings were submitted.

All 14 stages passed with ordinary build reuse. The post-fix bundle matched the browser
fixture. The ordinary image fell from 1,864,720 to 1,861,776 bytes and the running ELF matched.
Public settings (revision 6) and inventory identities (generation 1) matched the previous boot.
All six devices reached operational state. MQTT connected and SNTP supplied valid time.

### Checks by scope

The [scope table](../CONTRIBUTING.md#required-checks) replaced automatic full runs
(`DEC-220`). A full run took 271 s, including 192 s rebuilding profiles after graph changes.
On a warm macOS tree, five quick stages passed in 4.43 s. Dispatch retained all 14 full
commands and release cleanup. Focused Clang-Tidy reused the display database and rejected
an unknown source. The full builds were not repeated after this tooling change.

Combined working-tree change for both tasks, counting each file once.

| Area | Added | Removed | Net |
|---|---:|---:|---:|
| Firmware | 127 | 1471 | −1344 |
| Web | 82 | 173 | −91 |
| Tests | 19 | 385 | −366 |
| Tools and build | 108 | 584 | −476 |
| Documentation and project instructions | 237 | 261 | −24 |
| Generated dependency lock | 1 | 10 | −9 |
| Retired third-party license copy | 0 | 25 | −25 |
| Total | 574 | 2909 | −2335 |

### DEC-219 simplification

The [owner review](audits/SIMPLIFICATION_2026-12-09.md) led to these changes.
Sensor coverage, evaluator options, stored formats and the recovery paths stay intact.

- `MQTT-SETTINGS-RECEIPT-01` fixes the [lost confirmation](#mqtt-commissioning). Four forms share
  submission, receipt matching and feedback by revision. Chromium against the bundled UI and
  synthetic responses at 320, 390 and 1280 px covered all four saves, edits, a different revision,
  conflict reload, rejected authorization and clearing password and weather key fields. Wait for
  the new values before editing again. Loading a new revision still replaces form drafts.
- `OLED-RETIRE-01` removes the temporary adapter, its projections, flag, U8g2 pin and dedicated
  tests. Waveshare remains the panel. All ten SDL prototype smoke scenarios passed, including setup
  and recovery. Physical checks remain in the [queue](../PLAN.md#current-work-queue).
- `SD-STARTUP-01` keeps the SDK card initialization ahead of LCD traffic on shared SPI. A missing
  card is optional. Failure to attach or release the shared device stops panel setup. Only display
  debugging reads sector zero. See the [hardware procedure](HARDWARE_POC.md) and `HW-029`.
- `DIAGNOSTICS-READS-01` removes three standalone handlers. The [overview](WEB_API.md#diagnostics-overview)
  keeps the same serializers, independent missing sections and secret exclusion. The September
  security probe is historical. External scripts that still use these paths need the overview.
- `CANONICAL-LOG-01` shares current and snapshot formatting. Both event templates matched the
  previous fields for present and missing values after event substitution. The diagnostic build
  (`./tools/idf-debug.sh aggregator,display build`) contains both names and the card read event.
- `SENSIRION-STATUS-01` shares the decode mapping across SCD4x, SGP30, SGP4x and SFA4x. Host tests
  cover success, length and checksum errors. Device-specific handling remains local.
- `COMPONENT-FLAGS-01` shares the project compiler policy. The final explicit C++20 option matters
  because SDK options can override the standard selected by CMake alone.

The ordinary image went from 1,866,976 to 1,864,720 bytes (−2,256). Embedded Web assets went
from 99,195 to 99,046 bytes. The ordinary linker map shows internal BSS falling from 120,152 to
119,624 bytes (−528). Internal initialized data, IRAM text and external BSS sizes were unchanged.
This comparison does not measure runtime heap, stack peaks, startup latency or loop time. Removing
the OLED mainly affects source maintenance and the no-sensors image because ordinary builds already
excluded it.

All 14 stages of `./tools/check.sh full --metrics` passed, including sanitized host tests,
Clang-Tidy, reproducible assets and all three profiles. Protected storage went from 1,876,240
to 1,873,968 bytes. No-sensors went from 1,788,464 to 1,773,232 bytes. No profile map includes
U8g2. Comparing retained project sources in the three compilation databases found matching
warning and optimization flag sets. VEML7700 now ends in GNU C++20 instead of the SDK's GNU C++26.
The two diagnostic event names and sector-read event were absent from the ordinary ELF.

USB `app-flash` verified the ordinary application at `0x40000`. The running ELF SHA-256 matched the local build.
Read-only Web checks matched the pre-flash settings (revision 6), configured authority and six
device identities (inventory generation 1). On the preceding image, the three individual response
shapes matched their overview sections. The new image returned all overview sections and omitted
the retired platform feature flag. SNTP and MQTT connected after the update.

The owner cold-started with the slot empty and confirmed readings and swipe navigation. The
platform reported power-on and the same running ELF. The three retired paths returned HTTP 403
on the tested LAN requests. A healthy-card cold start, the diagnostic read on this build and
physical commissioning remain unverified. After cold start all six devices reached operational
state, SNTP was valid and MQTT connected without publication failures. A read-only Chromium check
at 390 px opened settings, expert inputs and live diagnostics. No live settings were submitted.

### Simplification review

The [review](audits/SIMPLIFICATION_2026-12-09.md) (items 3.1.2 and 3.1.3) retained nine editable threshold
groups and PM warm-up tied to the selected window (`Q-AQI-009`, `DEC-219`, SRS 0.153–0.154).
The profile format stayed unchanged. `CFG-005` already covered development schema changes.

### Reliability requirements

The review found an SDK-default touch timeout and no explicit station progress watchdog
subscription. Neither fault was injected that day. Subsequent trials covered
[blocked I2C](#adapter-blocking-trial) and [station stalls](#station-watchdog-recovery).
`Q-NFR-011` tracks sustained acceptance.

## 2026-12-08

### Documentation and context review

[Review findings](archive/DOC_CONTEXT_REVIEW_2026-12-08.md) cover the archived notes,
smaller startup context and revised Markdown scope (`DEC-132`).

### Project build cleanup

Disposable-directory tests verified preview and path safeguards. The Component Manager
removed an untouched dependency and refused a modified one. The working checkout preview
listed 20 targets totaling 3.34 GiB, including about 1.21 GiB of migration backups.
No deletion was run there.

### ESP-IDF 6.1.1 migration

- `HW-002`/`DEC-217`: the firmware manifest owns the exact SDK pin. The native wrapper and quality
  tools select its matching EIM bundle. The [dependency follow-up](audits/DEPENDENCY_REVIEW_2026-12-08.md#sdk-and-remaining-pins-follow-up)
  records official fixes, compatible Web transitive updates and Sensirion 3.2.2.
- All 14 full-gate stages and ten SDL scenarios passed. The ordinary app is 1,866,976 bytes,
  24,304 bytes more than its predecessor. The partition table and embedded Web assets matched
  the preceding release byte for byte.
- USB `app-flash` deployed the ordinary application at `0x40000`. The running build matched the local ELF.
  Settings revision 6, accepted inventory generation 1 and owner authority matched the pre-flash state.
- The broker received QoS 1 `offline` during the flash interruption. The first boot timed out waiting
  for SNTP. MQTT correctly waited for valid UTC. An additional USB reset performed no flash writes.
  On that boot SNTP succeeded at approximately 78 seconds with the same configuration. LAN mDNS, six
  operational sensors, the three active driver inputs, nine populated trend series and broker-retained
  `online` plus fresh state with UTC all passed. MQTT reported zero publication failures.
- The newer SDK logged GPIO reservation warnings when the existing panel and SD initialization
  handed preconfigured pins to their drivers. Physical display and touch acceptance remains open.

### History under read contention

- `HIST-001`/004/007: forcing the Web reader's lock previously dropped the earlier of two samples.
  The station extracts trend readings once, acquires the pinned FreeRTOS mutex without waiting,
  and retains two compact publications for ordered replay. Overflow remains separately observable.
- The regression covers a busy reader, overflow, replay across a bucket boundary, and duplicate
  suppression. The history and Web projection tests and all 14 full-gate stages passed.
  The ordinary target image is 1,822,432 bytes, 96 bytes above the preceding deployed image.

### December dependency maintenance

- [Dependency review](audits/DEPENDENCY_REVIEW_2026-12-08.md) records the Web and display updates,
  retained pins, official sources, and SDK migration boundary. Both Web batches and the display batch
  passed the full gate. Chromium covered fixtures at 320, 390 and 1,440 px. The ten SDL scenarios passed.
- The display batch produces an ordinary image of 1,842,624 bytes, a protected-storage image
  of 1,851,552 bytes and a no-sensors image of 1,764,016 bytes.

### Web status publication cadence

- `ARCH-021`: coalesce ordinary Web snapshot copies at 100 ms while preserving immediate first
  publication, withdrawal and clock rewind. All 14 stages passed. USB app-flash installed the
  1,842,672-byte image, and LAN verified the running ELF plus the existing settings and inventory.
- The minimum observed gap between distinct published generations rose from 37 ms to 100 ms under
  the same 45-request probe. The latest response age stayed within 153 ms, four history trends
  already had samples, and internal heap headroom was healthy. LAN multicast A resolution and HTTP
  over the discovered name worked with the saved Wi-Fi profile before the clean-start test.

### Clean commissioning

- The on-chip partition table matched the maintained app and project-data layout. The authorized
  bench cable erase succeeded for the 32 KiB `enenra_data` partition at `0x12000`. The app and
  bootloader were outside the erase range. USB observed a normal flash boot afterward.
- The owner joined the fresh AP from a phone, received the automatic portal, and configured owner
  authority and Wi-Fi. LAN diagnostics confirmed stored configuration revision 2, configured authority,
  DHCP connectivity, a closed AP with no captive clients, and valid SNTP time. A direct multicast A query
  matched the STA address and HTTP through the system resolver returned 200. This verifies LAN mDNS
  after handover. The [direct captive multicast retest](#captive-ap-mdns) was completed separately.
- Initial enrollment stored six devices in inventory generation 1. All six were operational and nine
  history series had samples. Before enabling MQTT the internal-heap low-water mark was 50,352 bytes
  (19.53% of total), with about 104 kB currently free and a 31,744-byte largest free block.
  MQTT reported the expected reset default of disabled and zero connections or publication failures.

### MQTT commissioning

- The owner applied MQTT settings in Web. The operation succeeded at configuration revision 4,
  shared UTC was valid, and the station opened one usable session without send failures.
- An independent subscriber received the retained `online` availability and schema-1 state.
  The next state arrived live 60 seconds later with a newer complete generation, a valid UTC
  publication timestamp, 17 metrics, and six devices. The internal-heap low-water mark with MQTT
  connected was 40,432 bytes and the largest free block was 31,744 bytes.
- The owner disabled and re-enabled MQTT through Web. The broker reported QoS 1 `offline` followed
  by QoS 1 `online`. A new subscription received the newer retained QoS 0 state and retained QoS 1
  `online`. The station kept Wi-Fi and history available and reported two established sessions and
  zero publication failures. This verifies graceful transitions. Unexpected-loss recovery and the
  broker-managed Will remain open.
- The MQTT form briefly displayed success, then cleared it when its own accepted configuration
  revision loaded. See the [subsequent fix](#dec-219-simplification).

### MQTT broker power interruption

- The owner powered down the separate broker host. A direct TCP check timed out and the station
  reported one MQTT disconnection, `fault`, and an unusable session. Automatic retries reported
  connection failure. The station stayed ready on LAN, retained history, and advanced acquisition
  timestamps for all 17 reported metrics while the broker was unavailable.
- After power restoration the station reconnected automatically without reboot or configuration changes.
  An independent broker subscription received retained QoS 1 `online` and a retained QoS 0 state
  with all 17 metrics and a valid UTC timestamp. Its generation advanced from 24,461 to 34,095,
  beyond the station generation observed while the broker was offline. The session reported
  two connections, one disconnection and zero publication failures.

### Captive AP mDNS

- The owner activated local Wi-Fi recovery and queried the station's name from a client on the
  captive AP. The query targeted multicast UDP `224.0.0.251:5353`. The responder at `192.168.4.1:5353`
  returned an authoritative IPv4 record of `192.168.4.1` in 86 ms.
- After local shutdown of the AP, LAN diagnostics confirmed connected STA, closed captive access
  and a usable MQTT session on the maintained ESP-IDF 6.1.1 application.

## 2026-12-06

### Station loop efficiency

- **Baseline (`ARCH-017`).** A temporary ESP timer probe measured stages in two 30-second
  windows after sensor warm-up. Across 2,167 passes, 293 accepted a new reading. Mean pass wall
  time was 2,920 µs, including 723 µs for evaluation, 634 µs for due drivers, 247 µs for canonical
  selection, and 185 µs for history. The samples describe one station task.
- **Rejected evaluator index.** Replacing linear metric lookup with a position table increased
  mean evaluation from 723 to 754 µs on this target. The experiment was reverted.
- **Source selection and profile metadata (`AGG-003`/006).** The aggregator finds the configured
  preference and the best eligible source in one scan. Evaluation reuses the factory-profile marker
  that is already set on reset. A host comparison matched 90,000 canonical results against the
  pre-change implementation. The focused pipeline, station model, and history suites passed.
  The repeated target run covered 2,176 passes, of which 297 accepted a new reading. Mean canonical
  selection fell from 247 to 197 µs, evaluation from 723 to 672 µs, and full pass wall time from
  2,920 to 2,831 µs. The implementation is 37 lines shorter and adds no runtime storage.
- **Ordinary image.** All 14 full-gate stages passed after removal of the measurement code.
  USB `app-flash` verified the 1,822,336-byte app at `0x40000`, down 80 bytes from the preceding
  panel build. LAN confirmed the ELF digest,
  identical settings and inventory, fresh readings from six sensors, SCD30 pressure compensation,
  history, SNTP, fresh MQTT sends, and WeatherAPI HTTP 200.

### Panel efficiency

- **Wi-Fi code font (`NET-007`).** The 40 px font now contains the ten decimal digits. The offline
  LVGL converter and the pinned LVGL source preserve all 3,148 bitmap bytes, glyph metrics, 100
  digit-pair kerning values, baseline and line height. The SDL captive setup screenshot matched the
  original byte for byte.
- **Selective Status updates (`UI-023`, `ARCH-017`).** The GUI reuses its existing label buffers and
  applies text, color and visibility changes only when needed. SDL verified zero invalidations on
  an identical view, an updated reading and the latest label after page reconstruction.
- **Physical panel comparison.** The paired USB measurements used the same eight-reading Status fixture on
  the Waveshare 29318, alternating one reading over 24 updates at the same SPI clock and buffer size.
  Submitted pixels fell from 126,776 to 5,928 per update and flush calls from 23 to 1. Median UI update
  time fell from 22.276 to 1.016 ms. Median update plus `lv_refr_now` fell from 198.849 to 11.680 ms.
  The timings end at flush submission and apply to this one-reading workload.
- **Ordinary image.** Flash attribution for the large font fell from 70,177 to 3,421 bytes. The
  application is 1,822,416 bytes, down 66,240 bytes from the previous 1,888,656. All ten SDL scenarios
  and all 14 full-gate stages passed. USB `app-flash` restored the ordinary image at `0x40000` after
  removing the measurement code. LAN verified the ELF digest, identical settings and inventory,
  fresh readings from all six sensors, BMP58x pressure compensation, SNTP, MQTT sends, and WeatherAPI HTTP 200.

### Follow-up audit of untouched subsystems

- **Weather cadence (`WTHR-008`).** A host fixture ran the current `WeatherService` with a successful
  three-hour profile. Changing only the display label cleared current data and moved the next request
  from 10,802,000 ms to 902,000 ms. Keep cached data and pacing for presentation-only edits. A refresh
  preference edit should recompute the deadline from the last successful acquisition and the provider
  restrictions. Provider, coordinates and selected key own the request identity.
- **Local inactivity (`UI-023`).** The SDL fixture advanced the clock by 60,001 ms with a pending
  Wi-Fi setup command. The primary panel returned to Status before receiving the result. The target
  touch path also uses event-driven reads, so a held pointer can outlast the same timer without
  another activity sample. Gate the timeout on touch state and open confirmations or pending actions.
  Retain the normal idle return for read-only pages. Held touch on the panel remains unverified.
- **MQTT latest-only handoff (`ARCH-028`, `MQTT-006`/`008`).** The pinned SDK stores QoS-0 messages when
  `store` is set. A harness using the production `publish_pending()` body and a stalled mock SDK queued
  two generations and emitted two `state_published` events before sending either. The current diagnostic
  timestamp reflects SDK acceptance. Assess direct QoS-0 publication on the existing CPU0 owner worker
  to remove the second state queue. Preserve separate availability and Last Will handling. Broker-side
  delivery under backpressure remains unverified.
- **Small removals.** SCD30 and SCD4x duplicate pressure-input validation, freshness and encoded-value
  comparison. Share the common checks and retain each device's bounds and command schedule. The primary
  Status GUI writes 36 points per visible chart on each changed view, even when only a numeric reading
  changed. Diff trend content at the existing update boundary and measure panel invalidation before any
  layout change. The optional SSD1306 remains in `ARCH-003` and `UI-036` and has its own build coverage.
- **Documentation.** Updated the implemented architecture, read-only panel configuration boundary,
  supported weather flows, split network and SNTP diagnostics, MQTT queue semantics, source map, and
  reference evidence. Nine focused CTest tests and the active documentation link and budget checks passed.

### Follow-up audit remediation

- **Weather (`WTHR-008`).** Label and zone edits preserve cached and in-flight data. Interval edits
  recompute the successful deadline from the last acquisition, with the existing provider floor.
  Host fixtures covered relabeling, reconnect, interval changes during a request, and retry backoff.
- **Panel (`UI-023`, `ARCH-017`).** LVGL pointer state and open confirmations or pending actions
  postpone the idle return. The GUI reuses the previous projection to skip unchanged chart series.
  Ten SDL smokes passed, including held touch, confirmation, pending Wi-Fi, untouched chart points
  during numeric updates, changed points, reappearance and page rebuild.
- **MQTT (`MQTT-006`).** The existing CPU0 owner worker sends state directly with pinned ESP-MQTT
  1.1.0, retained at QoS 0. The SDK outbox retains the QoS 1 availability path. The native telemetry
  suite and a transport stub exercised local handoff, send order, failure and stale-generation handling.
- **Pressure (`DRV-037`).** SCD30 and SCD4x share descriptor-based eligibility and unchanged-value
  handling. The pinned manufacturer command and completion delay remain driver-owned. Both driver
  suites and the common Sensirion suite passed. SCD30 accepted 1300 hPa and SCD4x rejected it.
- **Gate and deployment.** `./tools/check.sh full --metrics` passed 14 stages, including 39 CTest
  tests in both host modes, Clang-Tidy, reproducible Web assets and the target profile gate. USB
  `app-flash` wrote and verified the 1,888,656-byte application at `0x40000`. LAN reads verified identical
  settings revision 26 and six accepted identities at inventory generation 2. All six sensors became
  operational with current readings after warm-up. SCD30 applied canonical BMP58x pressure, SNTP set UTC,
  and MQTT sent new generations. The CPU0 priority-4 MQTT worker retained at least 2996 of 6144 stack bytes.
  The installed Status HTML, JavaScript and CSS returned HTTP 200.
  Touch and chart behavior were exercised in SDL. On-device MQTT evidence covers successful QoS 0 sends.

### Architecture and simplification batch

- **Architecture audit and snapshot delivery.** The controlled-rescan contract and maintenance diagnostics could
  lose a publication when the station lock was busy. The station now retries the latest inventory and maintenance
  snapshots and withdraws paused acquisition as a group. The browser shares publication ordering across bulk and
  operation reads. With forced lock contention in a host harness, production publication bodies retained their
  pending state and delivered it after release. Chromium at 1280×900 and 390×844 kept the proposal visible after
  a delayed older bulk response and submitted one intercepted POST. All 14 repository stages passed. Compressed
  Web assets are 100,238 bytes. Forced contention and changed topology were fixture checks.
- **Profile evidence inputs.** The previous driver/OLED fingerprint ignored changes to `dependencies.lock` in
  a fixture with the exact script logic. Both target profile gates now hash shared component inputs through
  one tool. A host test verifies invalidation on either lockfile or component manifest changes. Both gates
  rebuilt their profiles and a subsequent full run reused the verified exclusion evidence.
- **Configured sensor composition.** A compile-time provider table now owns registration, available families,
  and full discovery. A host probe compiled the production table and confirmed the previous registration and
  discovery orders with all families, the shared-address subset, and an empty profile. The integration guide
  now reflects the implemented Web rescan controls and the station's responsibility for topology changes.
- **Mutation handoff.** Five command types share reservation, request IDs, receipt release, cancellation and
  consumption. Six HTTP handler families share request validation and the plaintext receive scope. Existing
  host checks passed for typed admission, execution and observer results.
- **Core binary and evaluator reuse.** Configuration and inventory share bounded little-endian cursors. A host
  comparison against the previous source produced identical fixture bytes, including cleared storage tails.
  CO₂, particulate and formaldehyde reuse the same increasing-band classification. Averaging spans and recovery
  thresholds retain their per-factor policy.
- **Web transport and contributor guidance.** Six browser mutation methods share one HTTP-error type with
  endpoint wording and retry metadata. The regression distinguishes a refusal from a lost connection. The
  bounded HTTP intake passed method, header length, body length, partial receive and cleanup fixtures. The
  Web QA skill now requires releasing an older response after the newer state becomes visible.
- **Inventory verification recovery.** An unreadable post-write verification previously left acquisition
  paused with a proposal whose authoritative generation was unavailable. The control now restarts without
  replay and the browser observes the resulting authority. A host test injected the read failure after a
  successful write and recovered the new generation. Chromium verified an unchanged generation after a
  known write failure, a newly confirmed generation after restart, and storage unavailable after restart.
  Each flow issued one intercepted acceptance request.
- **Combined verification and deployment.** The final 14-stage gate passed, including 39 CTest tests,
  sanitizers, Clang-Tidy, reproducible Web assets and the target profiles. Implementation and tooling are
  401 lines shorter, excluding tests and documentation. Ordinary USB `app-flash` installed the 1,888,080-byte
  image. LAN verified the ELF digest, identical
  settings and accepted identities (revision 26, inventory generation 2), and the tested Web bundle. All six
  sensors were operational after warm-up, the station model advanced, maintenance diagnostics were ready,
  SNTP acquired UTC, MQTT published, and WeatherAPI returned HTTP 200. Live mutation guard responses were
  403, 400, 413 and 400 for an invalid request marker, malformed time body, oversized time body and malformed
  settings body. No live rescan, NVS fault injection or configuration write was needed for that smoke.

- **Web observation.** A deterministic clock covered repeated active results, correlation,
  teardown and visibility.
  Chromium verified bounded manual time and maintenance, cancelled configuration observation on
  navigation, Wi-Fi and inventory receipt recovery, and startup HTTP 304 polling. All 14 repository
  stages passed. Compressed Web assets are 100,237 bytes and the ordinary app is 1,891,056 bytes.
  USB deployment verified the ELF digest.
  The served JavaScript matched the tested build. All 21 JSON reads matched the baseline response
  field sets and cache headers, including configuration HTTP 304. All four compressed assets loaded.
  Settings revision 26 and inventory generation 2 survived startup. All six sensors were operational,
  maintenance capabilities matched, SNTP acquired UTC, MQTT published fresh data, and WeatherAPI
  returned HTTP 200 during the smoke. Browser mutation scenarios used intercepted API responses.

- **Operation ownership refactor.** Browser network and inventory operations share receipt handling,
  monotonic deadlines, and single submission. The ESP-IDF Web adapter shares receipt delivery and
  mailbox settlement across five mutation routes. Station maintenance owns admission, progress,
  its capability snapshot, and events. Chromium fixtures covered Wi-Fi acceptance, failed and lost
  responses, bounded observation, captive setup, inventory rescan proposal retention, and recovery
  via the authoritative generation. All 14 repository stages passed. Compressed Web assets are
  100,103 bytes (119 bytes above the deployed baseline), and the ordinary app is 1,890,624 bytes
  (272 bytes above the baseline).
- **Refactor deployment.** USB `app-flash` verified the running ELF digest on LAN and mDNS. The served
  JavaScript matched the browser-tested build. The station kept settings revision 26 and inventory
  generation 2. All six sensors became operational, history populated, SNTP acquired UTC, and MQTT
  published fresh data. The live maintenance capability list matched the baseline. The live test
  read maintenance diagnostics. Mutation coverage came from the host tests and Chromium fixtures.

- **Implementation and regression checks.** Late NVS writes now expose uncertain persistence and
  deny credential authority until reload. Manual time and maintenance keep their result until
  published. The browser bounds network and inventory observation with monotonic time and keeps
  the health startup cadence across HTTP 304. Trend history tracks per-metric occupancy through
  rollover and refreshes the catalogue when a reading appears or disappears. Weather preserves
  refresh pacing across dependency loss and keeps its cache through zone edits. Initial SNTP
  diagnostics time out after 60 seconds with usable station IP, while the SDK continues retrying.
  Diagnostics reads acquisition rows through its overview. All 14 repository stages passed.
  Chromium fixtures passed for HTTP 503 and active-operation deadlines, backward wall-clock changes,
  startup HTTP 304 and retained pressure. Host tests modeled the documented late NVS write outcome.
- **USB deployment.** `app-flash` verified the application at offset `0x40000`. The running ELF matched the local build over LAN and mDNS.
  Settings revision 26 and inventory generation 2 were preserved. All six accepted sensors became
  operational after startup. The station returned fresh readings and populated history, acquired UTC
  from SNTP and published an MQTT generation. In a 13-second dual-page Chromium run, Diagnostics made
  zero station reads and one 9,757-byte overview read. Status made 11 station reads.
  The weather scheduling regression passed with a host provider fixture. Flash fault injection
  and a forced SNTP outage were outside this target smoke.

## 2026-12-05

- **Mobile Status.** Outside-tap dismissal fixed accumulating reading hints.
  [Live Chromium](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#reading-tooltip-touch-dismissal)
  verified touch and keyboard behavior.

## 2026-12-04

- The owner confirmed Devices navigation and [phone Wi-Fi setup](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery).
- [Three- and 24-hour trends](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#shared-24-hour-trend-styling)
  used a synthetic full-day series. Six sensors passed a short check after deployment.
  Configuration and inventory survived. Review of the extra pressure tile led to
  [keeping pressure in history](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#compact-microclimate-and-plain-history-rows)
  and limiting compact Microclimate to temperature and humidity.
- LAN checks verified [alignment and anchored tooltips](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#summary-alignment-and-anchored-tooltips)
  and [group artwork](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#icon-placement-in-the-web-status-summary).
