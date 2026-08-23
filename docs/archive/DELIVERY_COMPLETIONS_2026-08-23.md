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
