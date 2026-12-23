# Product roadmap

Last updated: 2026-12-23

[New features are on hold](DECISIONS.md#station-scope-dec-251). Before adopting a proposal,
agree on its outcome and release, then add measurable acceptance criteria to the [SRS](SRS.md).

## Sensor support

Consider a new driver when a specific assembly needs it and the hardware is obtainable.
Check the [support matrix](SRS.md#61-driver-support-matrix) first. For a missing model,
follow the [driver integration guide](DRIVER_INTEGRATION.md) and verify identification,
bus and power requirements, measurement quality and recovery on the actual module.

## Web settings

A future Web UI could save and restore non-secret settings through the existing
[configuration interface](WEB_API.md). Check compatibility and validate changes before
applying them. Omit write-only fields and leave existing credentials untouched on import.
This covers `CFG-007`, `CFG-008` and `Q-CFG-004`.

## Backup power

Consider a battery to keep the station running through mains outages. Decide later
how long it should last and which loads must stay powered. Use those needs to choose
the battery, charger, protection and power path, then define low-charge behavior
and diagnostics (`HW-031..032`, `PWR-001..005`, `Q-PWR-001..005`).

## OTA release proposal

Working proposal for Q-OTA-001..006. Before distributing firmware images, review the source
and notice requirements for the linked libraries under [DEC-238](DECISIONS.md#project-license-and-warranty-dec-238).
The current [partition table](../firmware/partitions.csv) reserves two 4 MiB application slots
and `otadata`. The current firmware has no OTA client. The development version in
[CMake](../firmware/CMakeLists.txt) cannot identify an individual build.
Allow for signing and rollback within each slot before allocating any flash reserve
(`Q-NFR-007`).

- **Identify the build.** Build from a clean release commit. Bind the release version, full commit
  ID, target, board profile, partition layout, compatible settings schemas, image length and SHA-256
  to the signed release manifest. Check the digest of the final downloadable image, including its
  signature. Distinguish it from the ELF digest in diagnostics. Include the channel and signing
  key ID. Define key rotation and downgrade policy before shipping the first verifier.
- **Keep the sources reachable.** Put a permanent source link beside the image in the release,
  manifest and update UI. Use the commit archive when it contains all project inputs. Supply any
  missing inputs alongside it, including configuration changes, scripts, required dependency
  sources, licenses and notices. Preserve access for older versions. Verify a fresh unpacked
  build and document installation over USB. The UTC build stamp changes on a rebuild. Compare
  the download with the signed release digest. Keep signing keys and device data private.
- **Preserve recovery.** Verify compatibility and authenticity before switching slots. Use
  [ESP-IDF rollback](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html#app-rollback)
  and confirm a trial boot only after bounded local checks of settings, acquisition and the
  main loop. An unavailable cloud service or missing optional sensor should not force rollback.
  Keep the previous settings readable until confirmation. Reject incompatible upgrades without
  a tested migration path. The manual reset for [schema 12](WORK_HISTORY.md#independent-rgb-timing)
  illustrates why booting the previous application alone can be insufficient.
- **Exercise failure paths.** Test truncated, altered and wrong-board images, interrupted writes,
  power loss during migration, an unconfirmed boot, return to the previous settings, key rotation
  and installation of an owner-built image via USB without a project signing key. Keep the
  recovery path independent of the update service.

## Platform extension questions

- **Q-LIFE-001.** Decide how long to support hardware revisions and deprecated sensors.

- **Hardware profiles.** If a proposed assembly needs two instances of one model,
  check addressing, stable identity and source ranking under `DISC-008`. For a new
  bus or user-selectable priorities, first show where the current I2C and build-time
  profiles fall short.
- **Core reuse.** When a second application needs the measurement pipeline, try one
  independently supplied driver and one consumer against the existing core. Identify
  station-specific dependencies before deciding whether a public library is useful.
