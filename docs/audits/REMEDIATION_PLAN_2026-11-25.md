# Audit remediation plan

On November 25 the owner deferred item 2 to GUI development. Items 1 and 3–17 are implemented. Physical radio and display checks are listed below.

The audit's host probes reproduced the stale Wi-Fi event, missing startup retry and both history errors. A sanitizer probe exposed the BME280 arithmetic overflow. Browser fixtures exposed the weather display and coordinate-validation problems. The shell finding was reproduced with a deliberately invalid second script. Target checks verified Wi-Fi rollback, handover, static addressing, continued display updates after a touch fault, and the MQTT clock prerequisite.

## First packet — Wi-Fi trial before saving a profile

**1. A previous connection can authorize a new profile.** A usable-IP event already in the queue can advance a new trial. A usable-IP event processed after the 30-second deadline can also advance it. Either path can persist credentials that the station has yet to verify. This affects both ordinary LAN changes and captive setup (`NET-008`, `NET-010`, `CFG-010`).

- Reproduce both failures through `NetworkConfigurationTransaction` with an accepted profile, a candidate and a fake monotonic clock. Check the persisted generation and selected profile as well as the reported operation result.
- Trace association, disconnect and usable-IP delivery from the pinned ESP-IDF adapter through `NetworkRuntime`. Require evidence from the candidate's own association, including when only the passphrase or IP settings change for the same SSID. Cover events already in the application queue and delayed SDK callbacks.
- Exercise the last millisecond before expiry, the deadline itself and a late event. Distinguish when the platform observed the result from when the station task drained the queue. An inconclusive trial at expiry restores the accepted profile. Its generation stays unchanged.
- Verify that a timely, matching result commits exactly once. A failed captive trial keeps the AP accessible. A successful captive trial starts the 120-second handover. A LAN trial leaves the AP off.
- Run the focused host tests and the full repository gate. At a separately authorized target session, verify DHCP and static IP, a rejected candidate, and recovery over both access paths.

**Implementation assessment (2026-11-25).** Use ESP-IDF v6.0.3 default Wi-Fi/netif handlers and the existing eight-event queue.
In `components/esp_wifi/src/wifi_default.c` and `components/esp_netif/esp_netif_handlers.c` the station stop handler tears down the netif before later registered handlers run.
The connected handler starts DHCP or posts the static address. The bundled station example consumes untagged IP events for one configuration.
Adapt the Enenra adapter to fence profile changes on station stop, keep captive AP running, and attach profile identity and observation time to station results.
Reject a second provisioning protocol: it receives credentials over protocomm and does not own Enenra's existing configuration transaction. [Espressif registry, version 1.4.0](https://components.espressif.com/components/espressif/network_provisioning/versions/1.4.0/readme).
Budget: two scalar fields per event, bounded adapter/runtime state, one service step while a stop is pending.
Reuse the station task, monotonic clock and configured SDK dependencies.

**Implementation evidence.** The transaction regression failed before the fix and wrote the replacement
passphrase despite stale evidence. The corrected runtime also cancels a previous reconnect deadline and
rejects queued station errors from superseded attempts while continuing to service captive clients.
The network host suite covers same-SSID replacement, a timely IP drained after expiry, both expiry
boundaries, a delayed station stop, timeout during stop and failure to start the candidate after stop.
The persisted generation, write count, active profile and AP handover are regression assertions.
Both new regression cases passed under ASan/UBSan (77 assertions). The ordinary ESP32-S3 ELF reports
24 bytes per platform event, or 192 bytes for the existing eight slots. The image is 1,797,888 bytes
(32 bytes smaller than the preceding ordinary build).
The full gate passed all 14 stages in 245.486 s, including normal and sanitized host suites,
Clang-Tidy, the ordinary and protected-storage firmware builds, and the driver/OLED profile checks.
The [target session](#target-session-on-november-25) verifies captive-origin same-SSID rejection,
successful DHCP credentials, automatic AP handover, LAN-origin static IPv4 and DHCP restoration.

## Remaining packets

The rows preserve the original finding and acceptance criteria. Item 2 belongs to GUI development.
The other packets reuse the pinned runtime, existing station task, monotonic scheduler and depth-one mailboxes.

| Audit item | Change to make | Acceptance check |
|---|---|---|
| 2. Captive setup on the primary display | Route the volatile AP name and passphrase to the primary display's local bootstrap view. The existing presentation path depends on the optional SSD1306. | Cold boot the ordinary profile with no accepted Wi-Fi settings. Join the AP using only the primary display. The code disappears when captive access closes and stays out of ordinary diagnostics (`NET-007`). |
| 3. Wi-Fi startup and MQTT isolation | Retry a transient initial station-start failure. Keep Wi-Fi and Web startup available when the optional MQTT worker fails to initialize. | Inject each failure separately. After one failed start the accepted network reconnects without reboot. With MQTT unavailable, station networking and Web still start. |
| 4. Weather scheduler after network failure | Prevent an overdue weather deadline from keeping the station task runnable when network initialization has failed. | With weather enabled, inject the initialization failure. The scheduler reaches a future wake time, acquisition keeps its cadence and weather can resume when dependencies recover. |
| 5. BME280 humidity overflow | Correct the signed intermediate in humidity compensation. The audit triggered overflow with a one-bit change in calibration coefficient `dig_H2`. | Run the captured vector under UBSan and compare with a wide-arithmetic reference. Verify the nominal calibration vector still gives the expected humidity. |
| 6. Lost Web configuration result | Preserve the terminal result when the mailbox mutex is briefly busy. A dropped completion leaves the operation queued and prevents the next request. | Hold the lock across completion, then release it. The first request acquires its terminal receipt, its change is applied once, and a second request is accepted. |
| 7. Inventory rescan during degraded startup | Make rescan admission agree with the work that the diagnostics-only station loop can service after bus initialization fails. | Boot with a valid inventory and a failed bus. Every rescan returning HTTP 202 reaches a terminal result. If the service cannot run it, return the documented failure promptly. |
| 8. Duplicate history samples after source fallback | Recognize the same canonical observation when the selected source switches away and back (`HIST-004`). Keep storage bounded. | Publish A=20, B=26, then the original A=20. Expect count 2 and mean 23. A genuinely new observation from A must still count. |
| 9. Captured history changes during a read | Preserve the snapshot contract when a late observation targets a completed bucket. | Capture a bucket with mean 20, deliver the late observation and reread through the same snapshot. Two successful reads must agree. If invalidated, the reader gets the existing explicit retry result. |
| 10. Frozen weather freshness in the browser | Advance displayed age and enforce effective expiry when refresh requests fail (`WTHR-009`). | Return a valid observation, then HTTP 503. Advance the browser clock through freshness and retention limits. Check age, stale indication and removal of expired values without reloading. |
| 11. Empty coordinates interpreted as zero | Validate empty coordinate fields before numeric conversion. The browser fixture enabled Apply after latitude was cleared. | Clear latitude and longitude separately. No request may send a substituted zero. Explicit numeric zero remains valid and round-trips. |
| 12. Old configuration generation in system health | Update the health projection when a network configuration commit succeeds. | Immediately after the terminal success receipt, read system health and the authoritative configuration. Both report the committed generation. Failed trials leave both at the previous generation. |
| 13. System-health cache across reboot | Prevent an ETag reused on a later boot from validating a previous boot's health response. Reconcile any validator change with the Web API contract. | Keep the browser open across two boots with the same numeric health revision and different startup results. It must show the second boot's fault. Verify conditional reads within one boot too. |
| 14. Touch failure hides a working display | Isolate touch initialization failure from LCD rendering and record the input fault. | Inject touch initialization failure while LCD initialization succeeds. Verify that the primary screen still renders and reports degraded input. |
| 15. Password change can wait indefinitely | Bound the form's wait and handle an unknown outcome without replaying a credential change. | Withhold the response after submission. The form leaves its busy state within the bound, clears sensitive fields and makes only one mutation request. |
| 16. Shell syntax gate checks only the first file | Run the shell parser on each enumerated script and identify the failing path. | Use a valid first script and an invalid second script. The gate must fail on the second path. All valid scripts must pass. |
| 17. Repeated Web submission logic | After the correctness fixes, assess sharing the common submission, timeout and receipt checks through the existing `configurationTransaction.ts` helper. | Compare preferences, MQTT, weather and evaluator forms on success, rejection, timeout and lost receipt. Keep the refactor only if it removes duplication while preserving each form's behavior. |

## Verification of items 3–17

| Items | Result and evidence |
|---|---|
| 3–4 · Network startup and scheduling | The network host regression exercises an initial start failure, full accepted-profile reapplication and recovery. Native fault injection in the station startup function showed that MQTT identity or worker failure still permits Wi-Fi startup. The scheduler selected a future sensor or idle deadline with networking down and the next network tick on recovery. |
| 5 · BME280 | The nominal vector produced 73,636 in units of 1/1,024 percent RH. Changing H2 from 362 to 1,386 reached the 100% cap (102,400) under UBSan. |
| 6, 7, 12 · Web commands and health | Fault injection held configuration, health and receipt publication busy on successive station passes. Each mutation executed once, a second request completed, and network success became visible with the committed generation. A failed trial kept that generation. Inventory admission returned HTTP 503 with a one-second retry when the executor or its mutex was unavailable. |
| 8–9 · Trend history | Permanent regressions cover fallback A=20 → B=26 → the original A. The mean remains 23 with two samples. A new A observation counts. A late write to a completed bucket expires the old snapshot and a new snapshot includes the correction. The bucket array remains 46,080 bytes. |
| 10–11, 15 · Browser behavior | Chromium at 390 and 1,280 CSS pixels aged a retained weather response after HTTP 503, showed stale data and removed expired readings. Each empty coordinate blocked Apply, explicit zero was sent, and a withheld password response cleared both fields after the three-second bound with one POST. |
| 13 · System health | Host tests distinguish two boot IDs at the same revision. One open Chromium page against two simulated boots received HTTP 200, then 304 within the first boot, then 200 at the same revision and displayed the second boot's storage fault. |
| 14 · LCD and touch | Native startup and LVGL adapter functions with fake peripherals performed a first refresh, installed the view timer and enabled the backlight after a failed touch probe or failed pointer allocation. Diagnostics logged the touch failure. A failed LCD still failed startup. |
| 16 · Shell gate | The actual gate function accepted two valid scripts with spaces in their paths, and identified the second file when it contained a syntax error. |
| 17 · Four settings forms | Preferences, MQTT, weather and evaluator now share one submission/receipt path. Each form passed all four Chromium cases (success, HTTP 409, interrupted submission with a matching receipt, and observation timeout). Every click sent one PATCH. |

The isolated station and LCD probes compiled production function bodies with controlled substitutes for
RTOS locks, platform and display calls. Browser tests used the compiled UI and synthetic HTTP responses.
The host regressions, sanitizers, Clang-Tidy and reproducible Web and ESP32-S3 builds run through
`./tools/check.sh full --metrics`.

## MQTT clock prerequisite

Separate owner clarification on November 25 (`DEC-203`, `MQTT-001`, `MQTT-005`, `TIME-002`).
Use the shared clock-validity flag already supplied to the publisher. This admission rule belongs in
the project publisher before its existing ESP-MQTT transport; it needs no new protocol, worker, timer
or component. Check offline measurements and display independence, zero broker starts with invalid
time, distinct diagnostic reasons, and publication of only the newest generation when UTC becomes valid.

The host regression advanced three local generations with IP and invalid UTC. The broker had zero
connection attempts and zero publications. With valid time it connected, sent `online` and published
only generation 4 with a UTC timestamp. Injecting invalid time again stopped the session and kept it
idle. A host run using the production LCD projector, history service and MQTT publisher with a fake
broker showed 21.5, 22.5 and 23.5 °C locally while UTC was invalid. History retained all three with
a mean of 22.5 °C. The broker received zero starts or publications. The system-time suite covers
preserving a usable clock after a later failed sync. Chromium displayed the MQTT waiting-for-time status.

The final full gate passed all 14 stages in 96.075 s. The normal and sanitized configurations each run
38 host test entries. The ordinary ESP32-S3 image was 1,799,888 bytes. Explicit incremental builds
also produced the protected-storage image (1,808,720 bytes) and no-sensors image (1,723,904 bytes).

## Hardware and GUI follow-up

### Target session on November 25

After explicit flash approval, the on-device partition table matched the build and the saved
1,841,744-byte application matched the running 48-row diagnostic ELF. Only the application slot
at `0x40000` was written. The isolated network DEBUG image calls the normal captive-activation
operation at startup when a profile already exists. The release source retains its normal policy.
The running ELF matched the 1,872,272-byte image. Configuration generation 21 and inventory
generation 1 were healthy before and after flashing. LAN diagnostics confirmed a DHCP connection
and an active captive AP. The shared clock was valid via SNTP. MQTT had a usable broker session,
a published generation and zero publication failures. The pre-sync interval was captured on
the restored ordinary firmware below. The saved credentials and generated AP passphrase are omitted from this report.

The owner joined the captive AP from a phone and confirmed that the Status page opened.
The Wi-Fi credentials form is available under Settings. The initial operation was idle.
Opening the USB observer coincided with a USB reset (reset code 11, uptime restarted).
The old AP credential expired. Following a controlled restart, the observer was closed and
three LAN reads confirmed the same Web boot ID and active AP. Configuration and inventory
remained at generations 21 and 1. Use LAN observation for subsequent phone trials.

After a new phone submission with a deliberately incorrect Wi-Fi passphrase, the page reached
its 45-second registration timeout. On the same boot the operation endpoint returned `idle`
with both request IDs zero. STA was connected over DHCP, the captive AP had one client and
the configuration generation was 21. No radio trial or rollback was verified by this attempt.

**Portal availability investigation (`NET-010`, `WEB-001`, `TEST-005`).** With the phone connected,
four consecutive ordinary LAN reads (root, network, system, operation) established TCP and closed
before HTTP headers. The bench configuration allows ten lwIP sockets. ESP-IDF 6.0.3 HTTPD owns a
listener and two control sockets in addition to the six shared Web clients. Captive DNS and MQTT
each use one more, and a weather fetch can need a twelfth. Use the built-in
`CONFIG_LWIP_MAX_SOCKETS` for a one-variable comparison. Check normal page navigation, the read-only
operation route, AP/client state and free memory on the actual board. The symptom alone cannot
distinguish descriptor exhaustion from another transport failure.

On the ten-socket build, 25 consecutive LAN network diagnostic reads over two minutes returned
no HTTP headers. The comparison build changed only the effective socket limit from 10 to 12.
Both application binaries were 1,872,272 bytes. The lwIP socket table grew by 40 bytes.
After an application-only flash, the running ELF matched the comparison build. The page,
JavaScript, CSS and operation endpoint returned HTTP 200 over LAN. The AP was active, MQTT
was connected, and configuration/inventory generations remained 21/1. The owner then
confirmed the page opened on the phone and kept it connected. On that same boot, LAN
reads returned the page (HTTP 200), one associated AP client and zero dropped platform events.
During a 150-second observation the AP kept one client, STA stayed connected and the
operation remained idle with both request IDs zero. Because the flash also
restarted the board, the socket limit's effect on the earlier failure is still unconfirmed.
The change is bench-only.

The owner submitted an incorrect home-network passphrase for the accepted SSID from the phone.
The portal reported Wi-Fi authentication failure. The station recorded request 1 as started and
then failed with `trial_failed`, `authentication_rejected` (202). Expected and resulting
configuration revisions were both 21. On the same boot the accepted DHCP connection served the
page over LAN, MQTT had a usable session, and the AP remained active with one client. There
was no candidate or handover pending. This verifies rollback for the captive-origin attempt.

The owner then repeated the credentials change with the correct passphrase for the same SSID.
LAN polling observed request 2 queued at revision 21, followed by success at revision 22. The
phone displayed the saved-credentials message. The DHCP station was connected and the AP still
had one client in `successful_handover`. The advertised mDNS URL returned HTTP 200 from the LAN.
The first sample with the AP closed and zero clients followed the first success sample by
121.8 seconds (roughly three-second sampling). DHCP, Web over mDNS and MQTT remained available
after closure. The boot ID and inventory generation were unchanged.

**Static IPv4 DNS correction (`NET-003`, `NET-010`, `TEST-005`).** LAN request 3 for
the reserved IPv4 address and one DNS server failed to start, with ESP-NETIF detail `0x5001`.
DHCP, revision 22 and the closed AP were preserved. The adapter passed an unspecified address
to the DNS setter for the unused backup slot. In the pinned 6.0.3 ESP-NETIF source,
`esp_netif_set_ip_info` already clears the main and backup DNS slots for a DHCP-client
interface entering static mode, and `esp_netif_set_dns_info` rejects an unspecified address.
The adapter now calls the setter only for configured entries, as in Espressif's
`protocols/static_ip` example. A native probe of the old and corrected adapter bodies used
ESP-NETIF test doubles for slot clearing and address validation. The old code returned
`0x5001` for zero and one entries. The corrected code applied two, then one, then zero
servers, preserving order and leaving unused slots empty. The full 14-stage gate passed
in 94.873 seconds. The ordinary 1,799,872-byte application was flashed alone. Its running
ELF matched, DHCP and LAN access returned, the captive AP was inactive, and configuration
and inventory remained at 22/1. The owner retried the one-DNS profile. Request 1 succeeded at
22→23. Configuration showed the reserved IPv4 address and /24, the local gateway and exactly
one DNS server. LAN diagnostics showed static IPv4 and an inactive AP. Web over mDNS returned
200 and MQTT was connected. Request 2 restored DHCP on the same boot (23→24). The reserved
address returned, the AP stayed inactive, mDNS Web returned 200 and MQTT recovered with zero
publication failures. Inventory stayed at generation 1.

**Touch fault on the panel (item 14).** A display DEBUG image directed the FT6336U driver to
the unpopulated I2C address `0x39`. The chip-ID read failed with `ESP_ERR_INVALID_RESPONSE`.
The board logged `lcd=ready touch=failed lvgl=ready`. The owner saw the measurements updating
and confirmed that tapping had no effect. After restoring the ordinary DNS-fixed application,
the running ELF matched and the owner opened another page by tapping the screen. DHCP and
configuration/inventory generations 24/1 survived both application-only flashes.

**MQTT before and after clock synchronization (`DEC-203`).** On that ordinary boot, from
5.9 to 29.5 seconds uptime, the station generation advanced from 329 to 1351 while UTC
was unavailable. MQTT reported `waiting_for_time`, zero connections and no published
generation. At 31.9 seconds UTC was valid via SNTP, MQTT had one usable connection
and reported publishing generation 1433.

Item 2 remains deferred to GUI development. [Delivery plan](../../PLAN.md) · [Project status](../../STATUS.md).
