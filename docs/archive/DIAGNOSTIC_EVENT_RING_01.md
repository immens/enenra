# DIAGNOSTIC-EVENT-RING-01

Completed: 2026-08-26

Requirements: `DIAG-002`, `DIAG-006`, `DIAG-008`, `DIAG-010`, `DIAG-011`, `STORE-003`, `WEB-001`,
`WEB-009`, `NFR-010`

## Outcome

- Added one station-owned fixed 32-record volatile ring for typed lifecycle, recovery, accepted-inventory,
  source-selection, and future maintenance outcomes. Overwrite replaces the oldest record and increments a
  saturating observable counter; reset loses the complete ring.
- Extended canonical aggregation with explicit current, preferred, fallback, restored, and unavailable source
  meaning. A source fallback remains distinct from the underlying device fault.
- Added `GET /api/diagnostics/events` as a bounded oldest-to-newest chunked projection and a compact newest-first
  generated-Web view. Serialization uses a captured revision, does not retain per-client copies, and aborts a
  stale snapshot after concurrent append.
- Kept event semantics in typed core data. Stable JSON strings and UI wording are projections; ordinary raw
  samples, periodic success, and sub-threshold acquisition errors do not enter the ring.

## Cost

- Each event is exactly 64 bytes and the payload array is exactly 2,048 bytes; ring metadata and one target
  mutex are also fixed. Append and indexed chronological read are O(1) and use existing station transitions.
- Clean ordinary image: 1,037,856 bytes, 5,424 bytes above the preceding 1,032,432-byte baseline.
- Clean protected-storage image: 1,046,512 bytes. Clean no-sensors image: 968,576 bytes.

## Evidence

- `./tools/check.sh quick`: passed.
- `./tools/check.sh full`: passed, including 23 normal/sanitized host executables, formatting, policy checks,
  parallel Clang-Tidy, generated Web, and default/protected/no-sensors target evidence.
- The ordinary WARN image was flashed to the reference target and reached normal sensor operation.
- The target route returned HTTP 200 with 26 chronological records, capacity 32, overwrite count zero, and
  target-observed inventory reconciliation, sensor state transitions, ordinary source selection, and a separate
  source fallback. A natural recovery did not occur during the bounded target observation; recovery insertion,
  ordering, overflow, invalidation, and serialization are covered by host tests.

## Remaining boundary

Maintenance event kinds reserve a stable diagnostic vocabulary, but no maintenance command path was introduced.
The next diagnostics change is the read-only per-driver applied-input state required by `DIAG-012`.
