# `WEB-TIME-ZONE-SELECTOR-01`

## Outcome

- `system.time_zone` is a native HTML selector rather than an unrestricted text field. Its options are the
  exact sorted IANA names accepted by the build-pinned configuration validator.
- `GET /api/time-zones` streams the existing const catalogue through the allocation-free JSON writer. It
  neither duplicates names in Web assets nor builds a response-sized MCU buffer.
- The bundled client fetches and retains the catalogue only while Settings needs it. If the route is
  unavailable, the current accepted value remains visible and editing is disabled rather than becoming
  free-form.

## Verification

- Focused Web checks passed TypeScript validation and byte-identical double bundling; embedded Web assets
  were 48,163 B.
- All 24 normal host executables passed. Tests cover catalogue index bounds, complete ordered streaming,
  representative names, bounded chunks, and sink failure.
- `./tools/check.sh quick` and `./tools/check.sh full` passed formatting, policy, normal/sanitized host tests,
  parallel Clang-Tidy over 73 production files, protected target, reproducible Web assets, and driver/OLED
  profile evidence.
- Full-gate images were ordinary 1,083,632 B, protected-storage 1,092,368 B, and no-sensors 1,010,976 B.
  The ordinary image increased 656 B over the preceding `SYSTEM-TIME-01` image.
- `./tools/idf.sh build` reproduced the 1,083,632 B ordinary image, which was flashed to the connected target.
  Read-only target checks returned IANA catalogue `2026c`, 597 ordered names from `Africa/Abidjan` through
  `Zulu`, and confirmed the flashed Web bundle references the new route and loading state. No host network
  configuration was changed.
