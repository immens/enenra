# `WEB-INVENTORY-CONTROL-01`

## Outcome

LAN/captive Diagnostics can submit authorized complete rescan, proposal acceptance, and proposal rejection through
three strict 512-byte request schemas. The HTTP adapter applies the common mutation guard and owner authorization,
returns an identifying `202` before releasing one depth-one fixed mailbox, and exposes a secret-free admission
observer. Only the station task consumes the request and calls `SystemControl`; discovery, reconciliation,
persistence, topology reconstruction, and restart never move into Web.

The generated client enables controls only for the authoritative inventory state, clears every submitted password,
retains only non-secret correlation in session storage, and reconciles observer loss after restart against the
complete authoritative inventory snapshot. Diagnostics now labels ordinary accepted-profile discovery as startup
reconciliation and explains that only explicit rescan exposes all compiled providers.

During target verification Bosch model identity was normalized from an internal lowercase spelling to the official
`BME280`/`BMP280` product spelling. Machine-facing `bme280_bmp280` family/type identifiers remain unchanged.

## Verification

- `./tools/check.sh full` passed 23 normal/sanitized host executables, formatting/policy/portability gates, parallel
  Clang-Tidy, protected-storage target, reproducible Web assets, and driver/OLED target profiles.
- Exact clean images were ordinary 1,058,640 B, protected-storage 1,067,392 B, and no-sensors 985,968 B. The generated
  Web payload was 47,461 B. The inventory mailbox is compile-time bounded to at most 128 B.
- A target rescan with one accepted device disconnected produced a complete five-accepted/four-observed proposal;
  rejection preserved its accepted generation after restart.
- After that device was restored and a four-device inventory had separately become authoritative, ordinary startup
  intentionally checked only its four accepted families. Full rescan then produced five observed devices with one
  replacement and one additional device. Acceptance advanced the generation and rebooted into five matched devices.
- The live station projection reported the official uppercase Bosch model and all five expected device families.
