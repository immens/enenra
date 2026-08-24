# Recent delivery completions archived on 2026-08-24

## `SEC-PROTECTED-NVS-01`

One target-side `ProjectNvsPartition` now owns initialization, deinitialization, and erase of
`enenra_data`; configuration and inventory namespaces cannot open before it is ready. The ordinary profile
reports explicit plaintext development mode. The protected profile verifies a pre-existing read-protected
`HMAC_UP` key, derives and zeroizes transient XTS configuration through ESP-IDF, secure-initializes only the
project partition, and exposes typed fail-closed status. Production source policy rejects implicit HMAC-key
generation and eFuse-write calls; factory reset never alters eFuse state.

The all-optional GCC image compiled/linked the protected path at 326,864 bytes. The ordinary 297,232-byte
image contained only plaintext project-partition references; the no-sensors image remained 134,368 bytes.
All 19 normal/sanitized host executables, Clang-Tidy, quick/full repository gates, clean default/no-sensors
target builds, and the focused all-optional target gate passed. No firmware was flashed, no real credential
was stored, and no eFuse was changed. Concrete key-block selection, owner-run provisioning, re-enrollment,
and passive-flash readout evidence remain `Q-SEC-003`.

## `DATA-HISTORY-01`

An optional allocation-free `TrendHistoryService` now consumes each complete published `StationModel`
generation. Its fixed 288-bucket, seven-capability columnar ring retains 24 hours at five-minute cadence,
uses 112 bytes per bucket/32,256 bytes total, and keeps the complete service below the 36 KiB static-RAM
guard. Valid and degraded canonical samples contribute mean/minimum/maximum/count and worst quality/reason;
missing or unusable values remain explicit gaps. Duplicate observations are suppressed, source transitions
are retained across bucket boundaries, and monotonic discontinuity starts a fresh volatile epoch.

Revision-bound range reads copy only one requested bucket and require brief external serialization, so a
future HTTP serializer needs neither a per-client history copy nor an unbounded backlog. Default and
no-sensors profiles compile/link no history implementation. The all-optional image is 329,104 bytes, a
2,240-byte flash increase over the previous profile, with 92% of the app slot free. All 20 normal and
sanitized host executables, Clang-Tidy, clean default/no-sensors builds, the focused all-optional gate, and
`./tools/check.sh full` passed. HTTP/JSON and chart presentation remain a separate Web task.

## `WEB-STATUS-01`

The optional Web status component now exposes bounded secret-free current-station and volatile-history
JSON contracts. The current response covers startup/no-model state, complete canonical metrics,
environmental assessment/action, and independent accepted-device health with generation-based entity
validation. History is streamed through one 256-byte caller-owned chunk and one revision-checked bucket
copy at a time; the history mutex is never held during HTTP socket I/O. The ESP-IDF adapter serves the
two read-only routes and three embedded assets with five handlers, six sockets, a 6,144-byte server stack,
bounded timeouts, and explicit temporary-unavailable behavior.

One responsive Preact/TypeScript status page renders data tiles and a single uPlot history chart without
CDN or runtime external assets. Human-readable sources, exact package pins, and the lock file are
authoritative; deterministic gzip/embedding output is regenerated and ignored. Preact and uPlot MIT
license texts are retained beside the Web source and registered in `THIRD_PARTY_NOTICES.md`. Double builds
produce byte-identical output totaling 31,547 bytes.

All 21 normal and sanitized host executables, Clang-Tidy, reproducible Web-asset checks, clean default and
no-sensors builds, graph-exclusion checks, the full repository gate, and the all-optional target profile
passed. The complete all-optional image is 472,512 bytes with 89% of either 4 MiB OTA slot free; fixed
project-owned Web-adapter state is 8,032 bytes. No image was flashed and no eFuse was changed. Runtime HTTP
heap/concurrency evidence, configuration/authentication/mutations, and real protected-secret provisioning
remain separate work.

## `WEB-CONFIG-READ-01`

The read-only Web service now exposes the complete currently enabled five-setting registry through
`GET /api/config` with exact revision entity tags. One allocation-free encoder projects generic enum,
boolean, and UTF-8 descriptors/values and explicitly owner-decodes the structured network IP/SNTP profile.
Every secret has `active` and `default` set to JSON `null`; clients receive only configured/unconfigured
state. The target copies one fixed snapshot under a bounded third mutex and releases it before socket I/O.

The bundled Preact client adds a read-only Settings view. Ordinary disclosure is the default and an
explicit local toggle reveals expert descriptors without creating an authorization role. The view has no
edit, draft, password, or mutation affordance. Human-readable sources remain authoritative and generated
assets are still byte-identical across independent builds.

All 21 normal/sanitized host executables, Clang-Tidy, focused Web checks, fresh default/no-sensors builds,
source-graph/capacity checks, the all-optional target profile, and `./tools/check.sh full` passed. The
all-optional image is 478,448 bytes, embedded assets total 32,724 bytes, and fixed project-owned Web-adapter
state is 10,000 bytes; 89% of either 4 MiB OTA slot remains free. No firmware was flashed and no eFuse was
changed. Configuration mutation, owner-password state, new setting families, and real secret provisioning
remain separate work.

## `ENG-COMPONENT-ASSESSMENT-01`

The engineering baseline now requires a bounded existing-component assessment before substantively
implementing reusable infrastructure or a protocol likely to have an established implementation. The
search order covers the pinned language/ESP-IDF graph, official Espressif or manufacturer sources, then
mature maintained third-party alternatives. Selection considers correctness and edge cases, bounded
resources/blocking, error and streaming semantics, testability, dependency/exclusion cost, maintenance,
security, licensing, and reproducible pinning rather than provenance alone.

`CONTRIBUTING.md`, `AGENTS.md`, and the local-model packet template expose the same gate. A task records
exact candidates and a use/adapt/reject result before implementation; narrow project-owned code remains
valid only when it fills a concrete recorded mismatch and tests that behavior. Tiny transformations and
trivial adapters are exempt, so the rule does not turn every helper into process ceremony. `DEC-124`
captures the accepted rationale, including the reviewed `json_generator` mismatch. No dependency or
production code changed. `git diff --check`, `./tools/check.sh quick`, and the complete repository gate
passed; the first sandboxed full-gate attempt failed only because `psutil` could not read the macOS process
list, and the unrestricted rerun passed.

## `SYSTEM-DIAGNOSTICS-DETAIL-01`

One fixed-capacity presentation-neutral diagnostics contract now carries build/platform/reset identity,
uptime, enabled-feature facts, request-time internal-heap/PSRAM/Web-task stack evidence, and the latest
completed 30-second station-loop timing/stack window. Target capture wraps official ESP-IDF 6.0.2 APIs;
the station loop adds no sampler task, timer, allocation, periodic heap scan, or CPU-utilization claim.
The former focused serial-only system sampler and its special DEBUG profile are removed.

The optional Web service adds non-cacheable `GET /api/diagnostics/platform` and a dedicated read-only
Diagnostics view while leaving the event-driven `/api/diagnostics/system` and Status fault alert intact.
The completed temporary SSD1306 projection is unchanged. Host tests cover accumulation, rollover,
bounded JSON failure, and secret-free platform output. The generated client was checked in wide and
390-pixel viewports, with working manual refresh, no horizontal overflow, and no console errors.

All 22 normal and sanitized host executables, Clang-Tidy, reproducible Web assets, fresh default and
no-sensors builds, optional-source exclusion, capacity derivation, the all-optional profile, and
`./tools/check.sh full` passed. The all-optional image is 490,000 bytes, generated Web assets total
35,661 bytes, and 88% of either 4 MiB application slot remains free. No firmware was flashed.
