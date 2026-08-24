# Recent delivery completions archived on 2026-08-23

## `OUTPUT-SSD1306-WIDTH-01`

The pinned 5x7 font now uses all 25 fixed-width cells (125 of 128 pixels). Header/device health and metric
quality remain right-aligned, while row 2 expands to 25 characters. Focused host tests, the quick gate,
target build, flash, and physical render observation passed.

## `SPS30-RANGE-QUALITY-01`

The common contract now separates a hard semantic domain from producer accuracy qualification. SPS30
preserves finite non-negative output; mass at or above 1000 ug/m3 and number at or above 3000 #/cm3 become
`degraded/accuracy_not_guaranteed` without recovery. Host tests, sanitizers, Clang-Tidy, quick/full gates,
target builds, and physical out-of-guaranteed-range observation passed.

## `HW-SCD4X-VERIFY-01`

The 277,280-byte image was flashed through native USB. After erasing only `aqi_data`, generation 1 enrolled
SCD41, SCD30, BME280, SGP30, and SPS30. Reboot loaded five matches with no missing, replaced, or additional
devices; all five drivers published without a persistent acquisition, storage, watchdog, or reboot fault.

## `ENG-REFERENCE-AUDIT-01`

All maintained sensor drivers were compared with pinned official Sensirion/Bosch implementations. Driver
READMEs record upstream evidence; `bme280_bmp280` is explicit, and one allocation-free `scd4x` provider
identifies SCD40/SCD41/SCD42/SCD43. Host tests, sanitizers, Clang-Tidy, context/integration checks, and both
target profiles passed.

## `REQ-CONNECTED-01`

The obsolete PoC-only boundary was replaced by one connected standalone product baseline while preserving
complete offline operation. Wi-Fi, local Web, MQTT telemetry, and Open-Meteo became active requirements.
Display and Web are clients of shared presentation-independent models/services: the display keeps bounded
local controls and diagnostics, while one LAN/captive Web application exposes the complete configuration
surface through ordinary/expert progressive disclosure. DHCP/static IPv4, captive access, NTP precedence,
transactional evaluator overrides, unauthenticated read-only status, authenticated state changes, and
application-level secret non-disclosure are specified. Exact HTTP/authentication/bootstrap schemas and the
irreversible release eFuse/flash/NVS protection profile remain explicit open decisions; no networking code,
real credential persistence, or security eFuse change was made by this requirements task.

## `CFG-REGISTRY-01`

One fixed-capacity registry, validated service, versioned CRC codec, and project-NVS repository carry the
optional RGB setting `indicator.brightness_level`. Exact values are `off`, `dim`, `normal`, and `bright`;
each non-zero level selects a separately calibrated physical palette before interpolation, so percentage
post-scaling and extra hot-loop quantization are absent. Defaults persist on first boot, stored values win
on later boots, writes roll back on persistence failure, and corrupt or incompatible storage yields
explicit safe defaults without overwriting evidence. Host gates, paired build profiles, and a two-boot
target test passed; disabling RGB removed the setting and its dependency closure.

## `NET-BOOTSTRAP-PRESENTATION-01` (scaffold)

The network runtime exposes one local-only, non-owning captive-bootstrap snapshot and erases its
runtime-owned activation credential when captive access closes. A separate allocation-free SSD1306
projector temporarily replaces the retained environmental summary with the exact active SSID/eight-digit
passphrase plus bounded available, trial, usable-IP, handover, or typed-failure guidance; withdrawal is
immediate and secrets do not enter `StationModel`, logs, diagnostics, or configuration reads. Focused host
tests, sanitizers, Clang-Tidy, quick/full gates, default/no-sensors exclusion checks, and the all-optional
GCC/Clang target graph pass. This is a presentation scaffold, not an end-to-end feature: ordinary firmware
has no caller that supplies the snapshot. The 326,080-byte ordinary image was flashed and observed through
all five sensor warm-up transitions without radio composition, recovery, watchdog, or reboot faults.
