# September audit reconciliation

Date: 2026-09-05.

This is an engineering disposition, not a new product specification. The diff between those commits contains
only the imported audit files: no finding became obsolete through a later production fix. This task changes
planning/policy only; it does not upgrade dependencies, change firmware/settings, or repeat live security probes.

The original project and security reports, raw captures and reproduction scripts are archived privately.

## Disposition against the current project

Priorities describe project impact, not a claim of successful exploitation. P1 interrupts reliable local
monitoring; P2 is a confirmed correctness/availability defect or a proportionate security correction. No new
P0 incident is demonstrated. The existing release-provisioning question remains a separate release blocker.

| Finding | Disposition / priority | Current evidence and planned owner |
|---|---|---|
| A-01 | Confirmed, P1 | Station calls MQTT enqueue/stop/destroy; pinned esp-mqtt locks can wait on network work. Core affinity does not break this dependency. `MQTT-FAULT-ISOLATION-01`. |
| A-02 | Confirmed, P2 | Weather checks its deadline/cancellation between `perform()` calls; one call can keep consuming progressing input, and late success bypasses the deadline. Reopen implementation in `CONNECTED-FAULT-ISOLATION-01`. |
| A-03 | Confirmed race, P2 | Retained offline is enqueued immediately before stop/destroy, without PUBACK confirmation. Fold into the MQTT ownership fix, not a second worker/process. |
| A-04 / SEC-A04 | One confirmed defect, P2 | Per-receive timeout does not bound the entire mutation body; a slow client occupies the sole HTTP dispatcher. `WEB-REQUEST-BOUNDS-01`. |
| A-05 | Reproduced, P2 | A never-settling status fetch leaves `inFlight` set and no future poll; visibility changes cannot restart it. `WEB-POLL-RECOVERY-01`. Review sibling read flows in the same slice. |
| A-06 | Reproduced, P2 | Two manual synchronizations to the same UTC ten seconds apart yield platform time T but service snapshot T+10. `TIME-SYNC-OBSERVATION-01`. |
| R-01 / SEC-A05 | Confirmed missing Host binding, P2; exploit conditional | Matching foreign Host/Origin passes the mutation guard. Neither password bypass nor an end-to-end browser rebinding attack is proved. `WEB-HOST-BOUNDARY-01`. |
| SEC-A01 | Applicable/conditional upstream defects, P2 | ECC parsing is reachable through outgoing Weather TLS; EMS failure handling has an enabled hash-driver error path. `DEPENDENCY-PATCH-01`; do not claim a demonstrated credential leak. |
| SEC-A02 | Confirmed SDK defect, P2 | Pinned HTTP adapter narrows a 64-bit length without a bound; supplied ASan/UBSan local probe observes 4294967297 becoming 1. Fix through `DEPENDENCY-PATCH-01`, retain application limits. |
| SEC-A03 | Accepted limitation, not new implementation work | Trusted-LAN HTTP and no local PKI are deliberate. A hostile LAN can observe submitted passwords; same-origin checks cannot provide transport confidentiality. Revisit only if the accepted threat boundary changes. |
| SEC-A06 | Existing release gate, not a development regression | Plaintext development storage is allowed by `DEC-127`; protected release provisioning remains `Q-SEC-003`. The 3,200-iteration KDF was target-costed in `DEC-118`, not accidentally inherited. |
| R-02 | Apply within defect fixes | Add narrow integration/browser tests where these gaps occurred. File length alone does not justify a separate framework, mass split, or duplicated runtime model. |

The normal 25-hour soak remains valid evidence for its observed conditions, not proof of adversarial or slow-peer
bounds. Likewise, the Weather worker's successful target result confirms station isolation on the happy path,
not a working end-to-end transport deadline. Prior host/full-gate passes did not exercise these SDK paths.

## Prioritized implementation slices

### DEPENDENCY-PATCH-01 — small prerequisite update

Requirements: `SEC-001`, `SEC-007`, `NFR-015`, `NFR-016`, `TEST-007`; policy `DEC-180`.

- Assess/adopt ESP-IDF **6.0.3** as the narrow patch candidate before adapting network APIs. Verify its exact
  submodule fixes, synchronize the frontend/bootstrap/manifests/locks, update the active version decision and
  notices, and review new Kconfig defaults. Do not patch generated managed components or jump to a newer branch
  solely because its version number is larger. No installed SDK or repository pin changes in this triage.
- The [official release](https://github.com/espressif/esp-idf/releases/tag/v6.0.3), published September 2,
  advertises both the HTTP length fix and a configurable body limit. **Implementation correction (`DEC-181`):**
  the installed exact tag contains the length fix but no `HTTPD_MAX_REQ_BODY_LEN_KB` symbol. Keep existing
  route-specific bounds; do not add an ignored Kconfig assignment based on release-note text alone.
- Imported upgrade evidence (private archive) identifies bundled Mbed TLS 4.1.1 /
  TF-PSA-Crypto 1.1.1 and the two fixes. Vendor advisories recommend fixed releases for
  [CVE-2026-50583](https://mbed-tls.readthedocs.io/en/latest/security-advisories/mbedtls-security-advisory-2026-07-zero-length-ecc-public-key-oob-read/)
  and [CVE-2026-50581](https://mbed-tls.readthedocs.io/en/latest/security-advisories/mbedtls-security-advisory-2026-07-extended-master-secret-calculation-failure-ignored/).
  Recheck exact source/configuration at implementation; this is not a claim that every upstream CVE is fixed.
- Acceptance: fresh target configuration/build and full gate; generated Web and optional/protected graphs;
  versions/ELF attribution; normal HTTPS and isolated invalid-certificate/oversized-length rejection; resource
  comparison. Record host-tool and generated-data review gaps rather than silently treating them as current.

This P2 dependency task is a short execution prerequisite to the P1 MQTT fix, not a broad upgrade campaign that
may postpone it. If SDK adoption becomes a migration project, isolate that blocker and proceed with the MQTT
fix on the supported pinned API; keep the applicable security patches explicitly outstanding.

### MQTT-FAULT-ISOLATION-01 — P1, also owns A-03

Requirements: `ARCH-028`, `MQTT-001`, `MQTT-006` through `MQTT-008`, `NFR-015`, `NFR-016`, `DIAG-020`, `TEST-007`.

- Reassess official SDK ownership/locking facilities before selecting an adapter. Keep station-facing operations
  bounded; move every potentially blocking lifecycle/publication call off the station task. One latest-snapshot
  handoff, bounded events, no history queue, no second service authority, and no disabling SDK locks as a workaround.
- Graceful offline must observe the matching QoS-1 publication acknowledgement before orderly teardown, with a
  finite budget and explicit fallback consistent with the broker's LWT semantics. Enqueue success is not delivery.
- Acceptance: delayed CONNACK/PUBACK, slow reads, full outbox, unreachable broker, disable/reconfigure/reconnect;
  subscriber-visible retained availability and uninterrupted sensor/model progress. Estimate task/stack/storage
  first, then confirm target reserves. Never wait for acknowledgement in the station task.

### CONNECTED-FAULT-ISOLATION-01 — P2, implementation reopened

Requirements: `WTHR-013`, `ARCH-028`, `DIAG-020`, `NFR-015`, `TEST-007`.

- Retain the existing static worker and service ownership. Its 6,144-byte stack and one-command/result queues
  need no replacement merely because the transport loop is incomplete. Inspect the updated official streaming/
  cancellation API before choosing bounded steps; check generation/deadline after each step and before success.
- Stop receiving on payload overflow; do not drain indefinitely. Make DNS/platform cancellation limitations
  explicit instead of promising an interruptible resolver. Keep the accepted overall request-bound semantics.
- Acceptance: slow progressing/chunked/oversized/truncated replies, success after deadline, cancellation followed
  by a new generation, DNS/unreachable failure and recovery; station continuity and worker availability/reserves.
  Preserve the earlier successful-target evidence, but do not close this task with failure injection alone.

### WEB-REQUEST-BOUNDS-01 and WEB-HOST-BOUNDARY-01 — P2, separate contracts

Requirements: `SEC-001`, `SEC-008`, `WEB-006`, `NFR-015`, `TEST-005`, `TEST-007`.

- Request bounds: one monotonic total receive budget, remaining-time socket waits, bounded close/discard behavior;
  inspect header/body/send paths in the updated SDK. Keep existing per-route size limits and secret redaction.
  Test slow progress and oversized/framing cases on an isolated endpoint, with recovery of an ordinary Web client.
- Host binding: define supported normalized station/AP addresses and hostnames, including explicit/default ports
  and address changes. Preserve captive detection by redirecting unknown probe navigation to the known device
  authority; reject foreign API authority without treating a matching Origin as proof of ownership.
- Test ordinary/captive and mutation/public-read paths; retain password checks and no permissive CORS. If supported
  aliases/proxy use materially changes the accepted LAN contract, ask the owner before adding it. No TLS/PKI scope.

### WEB-POLL-RECOVERY-01 and TIME-SYNC-OBSERVATION-01 — P2, focused corrections

Requirements: `WEB-006`, `TIME-002`, `TIME-004`, `TEST-007`.

- Web: bound the complete fetch/body lifetime, recover after failure, clean up on unmount, and keep visible/hidden
  pacing with at most one in-flight poll. Review status, weather and diagnostics read flows without introducing
  a new widget framework. Avoid aborting healthy requests every timer tick or on every brief tab change; that
  would regress the earlier socket-reset fix. Test hanging fetch/body, visibility return and eventual recovery.
- Time: distinguish a repeated observation from a new synchronization to the same UTC at a later monotonic time.
  Test public behavior for manual/SNTP observations, exact duplicates, elapsed time and failure diagnostics.
  No persistent time history or calibration process is needed.

## Deliberately not promoted

- No automatic HTTPS, secure boot, eFuse provisioning, server-class KDF cost, or forced encrypted development
  profile. Existing `SEC-003` release protections and `Q-SEC-003` acceptance still apply; this does not waive them.
- No tasks for disabled/unlinked CVE paths without exposure evidence. Reassess when features, configuration or
  pins change. The offline npm advisory snapshot found no matches; that is dated evidence, not a security guarantee.
- No firmware/device exploit rerun just to reconfirm the supplied audit. Fault tests belong to their bounded
  implementation packets and must not change the host's active network or calibrate/erase sensors.
- Before public publication, sanitize imported deployment identifiers and absolute local paths
  (`AUDIT-EVIDENCE-HYGIENE-01`). Original evidence is archived privately.

## Checks performed for this reconciliation

- The review started with a clean tree. Only the audit reports had changed.
- Read the current MQTT/Weather/HTTP/polling/time/Host implementations and pinned MQTT lock/HTTP-length paths.
- The archived reproduction script confirmed that A-05, A-06 and R-01 reproduce. Exit zero here means the defects
  reproduced, **not** that regression acceptance passed. Production sources were not modified by the probes.
- Official ESP-IDF 6.0.3 release and both Mbed TLS advisories checked on September 5. Other detailed CVE/config/
  symbol and device findings are carried from the supplied audit, not represented as newly repeated experiments.
- Routine maintenance is now routed through `DEC-180` and the [review checkpoint](README.md). Raw reports and
  large JSON files remain opt-in context; only this disposition and the selected task need normal review.
- Context/link and whitespace checks pass; the authority/routing review is recorded in
  [context review](../archive/CONTEXT_REVIEW_2026-09-05.md).
