# SYSTEM-LOCATION-01

Archived 2026-08-28.

Requirements: CFG-001, CFG-002, CFG-004, CFG-005, CFG-009; TIME-001, TIME-003; WEB-003, WEB-007;
WTHR-002, WTHR-005 through WTHR-007.

## Objective and scope

Move WGS84 coordinates and the editable location label from Weather into one mandatory, presentation-independent
system-location owner. Weather keeps only enablement and refresh cadence and consumes the shared location. The Web
client provisionally groups location search and manual editing under Device preferences while keeping the system
IANA time zone explicit and independently editable.

The task also records that future local sunrise/sunset uses shared coordinates plus UTC date independently of
Weather, and that a future ambient-light sensor is a local-system I2C1 peripheral rather than an environmental
sensor-pipeline participant. It does not select that sensor or implement solar/night-mode behavior.

## Existing-component assessment

No ESP-IDF or official Registry facility applies to this project-specific descriptor ownership and Preact form
composition change. The accepted Open-Meteo browser Geocoding flow and existing ESP-IDF configuration/NVS and HTTP
adapters remain in use. One small fixed-capacity, allocation-free project component is therefore the proportionate
boundary; no new dependency, task, queue, timer, or functional build switch was added.

## Active-development storage policy

Configuration advances directly to schema 5 with clean `system_location_*` identities and
`system.location.{latitude,longitude,label}` keys. Schema 4 is incompatible. No compatibility aliases, migration
branch, fallback read, or automatic rewrite remains. When the new image is put on the current development target,
the project configuration is explicitly erased or factory-reset and re-entered.

## Outcome and evidence

- The mandatory registry contains three shared location descriptors and two Weather descriptors while preserving
  the existing fixed total capacity of 11 descriptors and 1,051 value bytes.
- Weather composes its effective runtime configuration from shared location, shared system time zone, and its own
  two settings; enabling still requires a non-empty valid location label.
- The bundled Web client edits location and an explicitly accepted Geocoding time-zone suggestion in one Device
  preferences transaction. Weather now edits only enabled state and expert refresh cadence.
- Obsolete-schema tests verify incompatibility and absence of an implicit write. Location, Weather, configuration,
  Web API, and generated-client paths have focused coverage.
- `./tools/check.sh quick` and `./tools/check.sh full` pass. The full gate covers 26 normal/sanitized host
  executables, formatting/policy/portability gates, parallel Clang-Tidy, protected-storage, reproducible Web, and
  driver/OLED target profiles.
- Images are 1,265,600 bytes ordinary, 1,274,304 bytes protected-storage, and 1,192,816 bytes no-sensors.

No firmware was flashed or project data erased.
