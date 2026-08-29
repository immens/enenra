# REQ-SENSOR-MAINTENANCE-01

Archived 2026-08-29.

Requirements: DRV-005; DRV-006; DRV-008; DRV-015; DRV-019; DRV-025; SPS30-002; SPS30-006;
SPS30-008; MAINT-001; MAINT-002; MAINT-005 through MAINT-007; MAINT-009; MAINT-011; DIAG-002;
DIAG-010; WEB-002; WEB-006; WEB-008; WEB-009; SEC-006; SEC-008.

## Delivered outcome

- SPS30 advertises only typed `fan_cleaning`. It issues manufacturer command `0x5607` once while operational in
  Measurement-Mode, excludes ordinary acquisition for ten seconds, and reports success only after a fresh complete
  validated frame. Existing metrics age naturally and the 30-second measurement warm-up is not restarted.
- A 15-second total monotonic deadline fails into ordinary SPS30 recovery. Command transport failure retains exact
  common status/detail, is not blindly retried, and resumes ordinary acquisition; another request remains unavailable
  until a fresh frame restores the ordinary path.
- Generic fixed-capacity maintenance contracts advertise operations and route one concrete live instance without a
  sensor-family branch. Station orchestration serializes one active operation against rescan, mirrors driver-owned
  progress, and appends typed events to the existing volatile significant-event ring.
- `GET /api/diagnostics/maintenance` streams secret-free per-device capability/state plus the latest correlated
  control result. `POST /api/maintenance/execute` reuses mutation guards and system-password authorization through a
  depth-one mailbox. Diagnostics requires an explicit browser confirmation and provides correlated terminal feedback.
- Maintenance creates no task, recurring scheduler, dynamic allocation, NVS data, MQTT command, or RGB/SSD1306 state.
  The automatic cleaning interval and every other SPS30/family operation remain unchanged or unavailable.

## Existing-component assessment

- No official Espressif component owns the SPS30 command or Enenra maintenance semantics; existing ESP-IDF
  I2C/HTTP/password facilities remain behind their current adapters.
- Sensirion's SPS30 datasheet v2.0 and official `embedded-i2c-sps30` revision
  `2cae148fddea66b15e1725329a522ebc32860cb1` were used as protocol/timing references. The generated vendor library
  was not linked because the maintained project driver already owns framing, CRC, lifecycle, diagnostics, storage,
  and status mapping.

## Resource impact

- Capability diagnostics are stored separately from existing `StationSnapshot` identity/health so the Web adapter
  does not duplicate a complete device snapshot. `TargetState` remains inside its 40 KiB static-RAM guard.
- The complete ordinary image is 1,324,640 B; protected-storage is 1,333,536 B; no-sensors is 1,249,024 B.
  Disabled SPS30 still disappears through the existing profile/source graph.

## Validation

- SPS30 host tests cover advertisement, success after fresh data, natural timing, unsupported/busy/unavailable state,
  command transport failure without retry, fresh-frame re-enable, and timeout into ordinary recovery.
- Core/Web tests cover concrete-instance routing, duplicate/invalid descriptors, strict parsing, depth-one mailbox
  correlation, bounded secret-free JSON, and typed maintenance significant events. TypeScript checking passes.
- `./tools/check.sh quick` and `./tools/check.sh full` pass. The full gate includes normal/sanitized host tests,
  formatting/policy checks, Clang-Tidy over 87 files, protected target, reproducible Web assets, and driver/OLED plus
  default/no-sensors profile evidence.
- No firmware was flashed and no physical cleaning operation was invoked in this task. Live target timing and fan
  behavior remain optional follow-up evidence when the owner explicitly requests flashing/testing.

## Remaining boundary

`Q-MAINT-001` remains open for every other SPS30 command and every other maintained sensor family. The operation does
not authorize calibration, self-test, reset, cleaning-interval changes, or persistent sensor settings.
