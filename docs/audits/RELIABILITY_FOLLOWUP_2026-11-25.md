# Reliability audit follow-up

The full gate passed all 14 stages. Temporary host fault injection
reproduced item 1. Local Chromium fixtures reproduced items 2, 3 and 6 at 390 and 1280 pixels.
Items 4, 5, 7 and 8 came from source inspection, with earlier bench observations linked for item 5.
The previously deferred captive credential presentation belongs to the display work.

Execution order: Wi-Fi rollback, Web recovery (2/3/6/8), MQTT and sockets (4/5), history validator (7),
shared mutation transport (9), README (10), API audit. Only one code slice is active at a time.

| Audit item | Scope | Smallest change and acceptance |
|---|---|---|
| 1. Wi-Fi rollback can strand an accepted profile | `NET-004`, `NET-008`, `NET-010` | On a transient start error during rollback, retry the previously accepted profile with existing bounded backoff. Verify failed trial, intact captive access and eventual usable IP. |
| 2. Maintenance waits forever for registration | `MAINT-011`, `WEB-009` | Bound submission and registration waits. Preserve long-running registered operations. Simulate a lost receipt and absent registration in Chromium. Verify one submission and recovery of controls. |
| 3. History catalogue is fetched once | `WEB-005`, `WEB-012`, `HIST-008` | Retry a missing first catalogue with a bounded delay while status is visible. Simulate the first read failing while current values continue to update. |
| 4. MQTT shutdown can block the SDK event loop | `MQTT-006`, `MQTT-007` | Leave room for a native SDK event and bound outstanding stop requests. Preserve explicit offline publication and Last Will behavior. Verify capacity and acknowledgement handling before a broker recovery test. |
| 5. Shared socket capacity | `NET-008`, `WEB-001`, `TEST-005` | Budget six HTTP clients, three HTTP server sockets, captive DNS, MQTT and weather. Verify generated configuration. Verify concurrent flows on the station when target work is authorized. [Previous bench evidence](REMEDIATION_PLAN_2026-11-25.md#target-session-on-november-25). |
| 6. Platform diagnostics gates unrelated cards | `WEB-004`, `MAINT-011` | Render independently fetched cards from their own data. Verify that maintenance stays accessible when platform diagnostics fails. |
| 7. History validator ignores time projection | `HIST-007`, `WEB-012`, `TIME-001` | Invalidate retained history on a meaningful UTC or time-zone change. Verify an unchanged series can deliver the new projection and continue to reuse valid cached responses. |
| 8. Manual time view uses civil time for durations | `TIME-001`, `TIME-004` | Use a browser monotonic clock for projection and timeout. Verify a host clock jump leaves durations stable and the submitted clock sample still uses UTC. |
| 9. Duplicated Web mutation transport | `WEB-002`, `SEC-006` | Consolidate the shared request policy. Preserve types, headers, aborts, status mapping and `Retry-After` on all six paths. |
| 10. README describes an older station | Documentation | Reconcile the introduction with the current sensor, local display and Web capabilities. Link to status for target evidence. |

## Implementation evidence

- `./tools/check.sh full --metrics` passed all 14 stages. Normal and sanitized host suites each
  passed 39 CTest entries. Image sizes were 1,805,424 bytes ordinary (+496 from the audited build),
  1,814,240 protected-storage, and 1,724,384 without sensors.
- Finding 1 uses the existing backoff under `NET-004`/`008`/`010`. Normal and sanitized host
  suites passed, including transient rollback start failure, captive preservation and restored IP.
- Findings 2, 3 and 6 passed Chromium at 390 and 1280 px. History loaded on the second request,
  maintenance was accessible with the platform route failing, and one lost submission left usable controls.
  A registered operation stayed observable beyond 30 seconds and completed with no repeat submission.
- Findings 4 and 5 adapt the pinned [ESP-MQTT 1.1.0](https://components.espressif.com/components/espressif/mqtt/versions/1.1.0/readme)
  event queue and callback and use ESP-IDF 6.0.3 HTTPD/lwIP. Native stop alone may suppress the Will.
  The ordinary target build generated two MQTT event slots and twelve sockets. No new task or dependency.
  Concurrent HTTP service and broker failover still require target evidence.
- Finding 7 uses the stable clock synchronization anchor and boot identity. Normal host checks passed
  for validator changes at synchronization, zone change, reboot and range selection, and stable reuse
  as the displayed clock advances. The response retains the existing JSON fields.
- Finding 8 passed a one-hour simulated browser clock change at both widths. The station display
  advanced normally and the submitted sample used the new browser UTC.
- Finding 9 passed checks of seven request paths (two Wi-Fi paths share one sender), including method,
  request marker, abort propagation, receipt parsing and typed `429` with `Retry-After`.
- Finding 10 updated the README to match the current profile.

## Ordinary target upgrade

The on-device partition table matched the ordinary build. The application-only flash started the
1,805,424-byte image, and LAN diagnostics reported the matching ELF SHA-256. Configuration and
inventory stayed at generations 24 and 2. During startup the established Wi-Fi connection reported
UTC unavailable and MQTT waiting for time. MQTT connected when UTC became valid, then weather
became fresh.

The owner submitted an invalid Wi-Fi passphrase for the accepted SSID from LAN. The page reported
admission, then a Wi-Fi authentication failure. The observer ended in `failed/trial_failed` with
`authentication_rejected` and revision 24 on both sides. LAN and the accepted profile returned.
MQTT recorded one disconnect and a second usable connection, with no publication failures. Weather
was fresh with HTTP 200 after recovery, and all six sensors were operational.

An application-only bench profile activated captive access with the saved profile and the same
12-socket and two-event budgets. The phone opened Diagnostics over the captive AP. With one AP
client associated, ten samples over 27 seconds returned HTTP 200 over LAN on the same boot, with
valid MQTT session, no publication failures, fresh weather with HTTP 200 and zero dropped network
events. Configuration and inventory stayed at generations 24 and 2. A LAN Chromium pass also
completed. This is a concurrent client smoke check. Socket saturation and the exact SDK stop-queue
race were not induced on hardware.

The ordinary build was restored with AP inactive. LAN and the matching build digest were verified,
with configuration and inventory still at generations 24 and 2.

## Separate Web API audit

The [Web API audit](WEB_API_AUDIT_2026-11-25.md) records route ownership, request fan-out, browser
measurements, and migration options. Station measurements with ordinary monitoring, MQTT and weather
active are part of the next acceptance slice.
