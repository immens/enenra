# DRIVER-INPUT-DIAGNOSTICS-01

Completed: 2026-08-26

Requirements: `DIAG-002`, `DIAG-007`, `DIAG-008`, `DIAG-012`, `WEB-001`, `WEB-009`, `NFR-010`

## Outcome

- Added one profile-sized, presentation-neutral snapshot of every declared driver input. Each record carries the
  target identity, input contract, current application state, bounded symbolic/numeric last result, monotonic
  observation/application times, and the last successfully applied provenance.
- Updated SCD4x, SCD30, and SGP30 to retain driver-input outcomes with `runtime_input` context and native transport
  detail where their adapters provide it. A transient later failure does not erase the last successful provenance.
- Added `GET /api/diagnostics/driver-inputs` and a generated-Web Diagnostics panel grouped by target device. The
  station remains the only owner of live driver access; the Web task consumes a fixed self-contained copy and does
  not reinterpret eligibility, source selection, or sensor policy.
- Kept the projection volatile and read-only. It adds no raw competing values, history, persistence, maintenance
  command, task, timer, driver-to-driver call, or sensor-bus operation.

## Cost

- On ESP32-S3, each record is 208 bytes and the current three-record snapshot is exactly 640 bytes. The station
  snapshot, Web publication copy, and HTTP scratch copy reserve 1,920 bytes in total and avoid holding the shared
  mutex over socket output.
- Clean ordinary image: 1,042,624 bytes, 4,768 bytes above the preceding 1,037,856-byte baseline. Clean
  protected-storage image: 1,051,296 bytes. Clean no-sensors image: 970,048 bytes.
- Snapshot construction is one bounded pass after the existing input-dispatch phase; HTTP publication takes one
  bounded mutex-protected copy. No recurring work is added outside the existing station cycle and Web request.

## Evidence

- `./tools/check-host.sh normal`: passed with 23 host executables.
- `./tools/check-web-assets.sh`: passed; the regenerated bundle was byte-identical and occupies 43,804 bytes.
- `./tools/check.sh quick` and `./tools/check.sh full`: passed, including normal/sanitized tests, formatting,
  policy checks, parallel Clang-Tidy, generated Web, and default/protected/no-sensors target evidence.
- The ordinary WARN image was flashed to the reference target. Its route returned HTTP 200 with exactly three
  active inputs: pressure for SCD41 and SCD30 from the canonical BME280 source, and derived absolute humidity for
  SGP30 with BME280 physical provenance. All carried populated observation/application times and successful
  `runtime_input` results.
- The generated Diagnostics page was checked against that live target and rendered all three inputs with their
  target, contract, state, result, relative application time, producer, and physical source.

## Remaining boundary

The snapshot reports current input application only; it is not a control or maintenance surface and intentionally
does not publish raw input values. The next diagnostics change is a read-only accepted-versus-found inventory
projection, including the current reconciliation/proposal state, before any Web rescan/accept/reject command UI.
