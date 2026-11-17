# Presentation cleanup and deployment

Task: `PRESENTATION-CLEANUP-01` — `ARCH-017`, `UI-039`, `UI-040`, `WEB-012`, `HIST-008`.

## Scope and assessment

The checked catalogue-driven UI was flashed first, without erasing project data. Read-only target
verification matched its ELF digest: the station was ready, all seven accepted devices were operational
with zero acquisition errors, all eight selected readings were present, and weather returned HTTP 200.

A bounded read-only sweep covered 239 project C++ files and stale/unused markers. File length alone
did not establish dead code in the station/HTTP orchestrators; legacy captive-DNS wording and native
callback parameters were valid active paths. The concrete cleanup therefore targets recently changed
presentation selection, history projection, GUI storage and generated artwork. It does not claim a
whole-project call-graph audit or remove speculative future responsibilities from active services.

Use the existing fixed containers, spans, LVGL object ownership and pinned icon renderer. No library,
protocol, platform adapter or recurring task is introduced. Project-only iteration/storage changes and
the small manifest-validation change have no applicable registry replacement. The existing generator
previously rejected an empty display-size list, forcing Web-only artwork to be rasterized; accepting
that explicit list fixes the mismatch without another generator, schema library or fallback reader.

## Changes and estimated cost

- Alternative selection uses one ordered pass rather than separate current/observed/expected passes.
  Current values still outrank observed stale states, which outrank expected-only placeholders; ties
  retain the original preference and proxy identity.
- Remove `SummaryMetricChoice.expected`, which no production consumer read, and the display line's
  duplicate `fallback` flag; the shared semantic proxy flag and visible `PROXY` cue remain.
- One derived group-offset table partitions both the view's flat storage and the GUI's flat handle
  storage. The old GUI reserved five pointer arrays for six entries in each of four groups (24 slots),
  while only ten catalogue-eligible slots were possible. Ten handle records replace that reservation:
  the estimate is 280 fewer target bytes of fixed internal GUI data, without changing LVGL object count.
- Remove the obsolete maximum-group/card capacity aliases and a redundant metric-layout index.
- Trend projection reads/copies each of the latest 36 buckets once and distributes its aggregates to
  all selected supported pollutant series. With six series this bounds bucket reads at 36 instead of
  216. It creates no second history, smoothing, interpolation or allocation. Temporary destination
  pointers are confined to the call; bucket gaps, source quality, normalization and minimum samples
  remain unchanged. The target stack-frame guard passes.
- Only the three masks actually used by the current LVGL screen retain display sizes. Other icons keep
  their original SVGs, Web symbols, aliases and notices with `display_sizes: []`. No unused target mask
  is generated; no source artwork or Web icon is deleted.

The model's host size decreases from 1,832 to 1,824 bytes and the target 2,048-byte copy guard remains.
These are fixed-storage/operation-count estimates, not an attribution of global CPU or peak heap.
The initial target's minimum internal heap reflected a successful full TLS/startup path; no memory leak
was established or claimed fixed by this cleanup.

## Verification

Existing host suites add behavioral regressions for observed-versus-expected alternative priority and
independent trend gaps/limited quality when several series share buckets. The existing icon test suite
accepts a temporary Web-only entry and verifies its Web alias remains.

Six existing portrait fixtures (valid, startup, sparse, fallback, hardware fault and overflow) produce
byte-identical BMP captures before and after cleanup. Native overflow scrolling still reaches 54 pixels.
Warm-up numeric/state behavior remains covered by the existing projector test. The simulator reports
the same approximately 33 KiB LVGL pool usage; handle compaction does not change the widget tree.

`./tools/check.sh full --metrics` passed all 14 stages, including 38 normal/sanitized host suites,
Clang-Tidy, icon/tool tests, reproducible Web/display generation and target/profile gates. The default
target build is incremental and exclusion evidence follows the existing profile fingerprint; no clean
profile-size matrix was added. Ordinary image: 1,787,328 bytes (-144 versus the first flashed UI image).
Web assets remain 92,456 bytes. Gate elapsed: 87.1 seconds; captured output: 1,987 bytes.

The optimized image was flashed without clearing settings. At 135.6 seconds its running ELF digest
matched the checked image, all seven accepted devices were operational with zero acquisition errors,
all eight selected readings were present, and weather was ready with HTTP 200. At 58 seconds SCD30
was still in its ordinary initialization window while the other six devices were operational.

Internal heap total/free/minimum was 262,507/109,403/27,728 bytes, with a 32,768-byte largest free block.
The initial image's total arena was 262,203 bytes, so the final arena gained 304 bytes. This is consistent
with the fixed-storage reduction, but transient minimum/free differences are not a controlled heap
benchmark. The latest 30-second station window had an 11.967 ms maximum pass and 14 ms maximum lateness;
station stack minimum-free was 4,144 of 8,192 bytes. These are bounded startup observations, not a soak,
global CPU estimate or performance comparison under identical load.

Context audit and patch-whitespace checks passed. Physical display readability/touch review remains
owner-led; pixel-identical host rendering does not replace final hardware acceptance.
