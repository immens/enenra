# `SYSTEM-TIME-01`

## Outcome

- The `system_time` component owns an allocation-free domain contract for UTC validity/source, synchronization
  result/age, and one live `system.time_zone` setting. Existing ESP-IDF SNTP state feeds that contract without
  changing monotonic scheduling authority.
- The exact IANA identifier is validated against a generated const catalogue built from the pinned official
  IANA 2026c release. The repository retains a reviewable CSV plus upstream notice; normal builds are offline.
  The explicit updater pins release URLs and SHA-256 values. `tzcode` and the upstream development repository
  are not target dependencies or Git submodules.
- ESP-IDF/newlib `TZ`/`tzset()` remains behind a target adapter. The selected POSIX rule and provider-owned
  offsets are not persisted.
- Configuration schema 3 adds the 64-byte `system.time_zone` value. The sole accepted schema-2 migration
  preserves every validated known value, inserts `Etc/UTC`, advances the generation, and immediately stores
  the complete current record; incompatible old shapes fail closed to the existing safe-default path.
- The private Web client edits the setting through the common descriptor transaction and exposes a bounded
  `/api/diagnostics/time` view. Volatile history includes an optional UTC/zone anchor so the browser can label
  monotonic buckets without rebucketing or inventing time validity.

## Verification

- `./tools/check.sh full` passed 24 normal/sanitized host executables, formatting and repository policies,
  parallel Clang-Tidy over 73 production files, protected target, reproducible Web assets, and clean
  default/no-sensors profile builds.
- Clean images were default 1,082,976 B, protected-storage 1,091,696 B, and no-sensors 1,010,320 B. The
  default image increased 24,336 B over the prior 1,058,640 B baseline.
- `./tools/idf.sh build` produced the same 1,082,976 B ordinary image, which was flashed to the connected
  ESP32-S3 target.
- Live read-only checks confirmed schema migration without erasing the existing configuration, the added
  `system.time_zone=Etc/UTC` descriptor, valid SNTP-owned UTC with catalogue `2026c`, and the same trusted
  UTC/zone anchor in the history response. No host network configuration was changed.

## Remaining boundary

RTC acquisition/writeback remains blocked on physical `Q-HW-014` acceptance. Manual wall-clock setting
remains an unresolved separately authorized operation under `Q-CFG-002`. Weather implementation remains
separate and cannot start until its exact display-label bound is accepted.
