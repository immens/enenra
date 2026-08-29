# Task `EVALUATOR-PROFILE-01`: transactional expert Room-condition profile

Status: complete

Requirements: EVAL-006, EVAL-009, EVAL-011 through EVAL-013; AQI-003, AQI-006, AQI-010 through AQI-019;
CFG-009, CFG-010, CFG-012; WEB-014, DIAG-001, STORE-001; TEST-016

Depends on: connected configuration registry and Web mutation transaction; `WEB-PRESENTATION-STATES-01`

Blocked by: none

## Delivered outcome

- Added one immutable `indoor_attention_v1` factory profile and one fixed-size expert/non-secret/live structured
  setting. Its stable binary codec is exactly 143 bytes and configuration schema 7 intentionally retains no
  development migration.
- Whole-object validation rejects non-finite/crossing thresholds, invalid recovery margins, PM windows outside
  60/180/300 seconds, dwell outside 0..3600 seconds, incomplete factor permutations, and actions other than
  `none` or the factor's registered factory action.
- The evaluator consumes the active profile for every threshold, margin, PM window, dwell, factor tie order, and
  action. A changed profile resets only evaluator PM windows and transition candidates; an unrelated configuration
  generation advance does not. Domain enablement remains inventory-derived and canonical metrics remain unchanged.
- Configuration persistence, reload, rollback, exact factory restore, station diagnostics, and the private Web API
  share the existing atomic generation boundary. Profile identity, factory version, configuration generation, and
  modified/default state qualify the complete attention snapshot without misusing physical metric provenance.
- Added one expert Web editor for all profile groups. It sends one authorized whole-profile mutation, supports exact
  factory restore through the same transaction, and keeps all transformation inside the Web presentation module.
- Corrected the general configuration-service apply generation so runtime application and persisted snapshots now
  observe the same next generation.

## Existing-component assessment

Official-component search was exempt: this is project-specific pure domain behavior plus an extension of Enenra's
already accepted fixed-capacity configuration/Web transaction. ESP-IDF and the Component Registry provide no
evaluator-profile semantics, validation, or compatible binary contract. No external AQI/profile library was added.

## Resource impact

- The persisted encoding is 143 bytes. Shorter PM windows reuse the existing two 300-bucket arrays and add no second
  window capacity, task, allocation, or recurring work.
- The fixed Web target state is 42,280 bytes against a 42 KiB compile-time guard, leaving 728 bytes of guard headroom.
- Relative to the preceding recorded baseline, the ordinary image grew by 11,440 bytes to 1,336,064 bytes. The full
  gate measured protected-storage at 1,344,752 bytes and no-sensors at 1,260,240 bytes; all remain comfortably inside
  the maintained 4 MiB application-slot budget.

## Validation

- Host tests cover exact factory codec/values, all configurable groups, invalid cross-field candidates, PM-window
  selection, dwell/reset behavior, unrelated-generation continuity, persistence/reload/restore, diagnostics, and
  complementary Web JSON parsing/writing with atomic rejection.
- `./tools/check.sh quick` passed all maintained quick stages.
- `./tools/check.sh full` passed 27 normal/sanitized host executables, formatting/policy/portability checks,
  Clang-Tidy over 89 production files, protected-storage target, reproducible Web assets, and driver/OLED target
  profiles. The generated compressed Web assets are 58,899 bytes.
- No firmware was flashed. Configuration schema 7 therefore has target behavior only through build/host evidence;
  flashing during active development requires project-data reset/re-enrollment rather than a migration.

## Remaining boundary

The profile remains Enenra's Room-condition policy, not an AQI, WHO result, or regulatory limit set. Named external
projections remain separate under `Q-REF-001`. Final-display controls and manual wall-clock synchronization remain
separate changes under `Q-CFG-002`.
