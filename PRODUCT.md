# Enenra

<!-- impeccable:product-schema 1 -->

## Platform

web

The 320 × 480 portrait touchscreen runs LVGL. The station serves the same web app over
LAN and its captive Wi-Fi network. The [SRS](docs/SRS.md) covers both interfaces.

## Users

- **Room viewer.** Someone at home or in an office glances at the station to see the current room
  condition, what is driving it, and whether there is a suggested action. They can do this
  without knowing which sensors are installed.
- **Owner or maintainer.** A DIY builder checks the source, age and quality of a reading,
  configures the station, manages sensors and runs maintenance from the web app.
  The owner may also be the room viewer.

## Product Purpose

Enenra is an experimental, non-certified DIY monitor. Indoor measurements continue without
Wi-Fi or external services. Readings and advice are for information only. See the
[product notice](README.md) and SRS `PROD-010`.

The station calls its overall result **Room condition**. Its level comes from the worst current
participating assessment. The station identifies the dominant reason, such as particulate levels
or excess humidity, and selects the corresponding action. Both interfaces present that result
(`AQI-001` through `AQI-009`).

## Operating Context

- **On the panel**, the viewer reads Status from across the room. Open Devices → Readings at arm’s
  length for measurement age, quality, and source. Swipe horizontally between four fixed pages,
  Status, System, Network and Devices. Move text that won't fit to the relevant detail page.
  See `UI-023`, `UI-032`, and `UI-041`.
- **In a local browser**, the viewer can read current status without signing in. The owner can
  inspect up to 24 hours of volatile trends, change settings, or maintain the station. When an owner
  password is configured, the owner supplies it for the change being submitted. See `WEB-001`
  through `WEB-005` and [the Web API](docs/WEB_API.md).

## Product Principles

- Lead with Room condition, the dominant reason, and the evaluator’s suggested action. Put
  measurement age, quality, and source within reach of the person investigating a reading.
- Keep room conditions and equipment health independently visible. A fallback sensor can supply a
  current value while the accepted sensor’s fault remains visible. For a stale reading, show a dash
  with an age cue on the summary and the last value with its age if shown in details.
- Preserve the same meanings on both interfaces. Label estimated equivalent CO₂ distinctly from
  measured CO₂. Use the [shared tokens](firmware/presentation/design_tokens/tokens.json) and
  [icon catalogue](firmware/presentation/icons/catalog.json) when representing states.

## Accessibility & Inclusion

Pair color with a label, icon, or pattern that distinguishes environmental attention from device
or data faults. Check the summary at about 1.5 m. For details and touch interaction, use an
eye-to-screen distance of up to 50 cm. Minimum
glyph x-heights are 4 mm for primary values and 2.5 mm for secondary text. Touch targets are at
least 9 × 9 mm. Text contrast minima are 4.5:1 for ordinary text and 3:1 for large text. Verify
physical readability on the selected panel (`UI-026` and `UI-027`).

At night the LCD can glow faintly. The RGB indicator carries the room state across the room.
Check recognition and comfort at 3–5 m with the intended diffuser (`UI-031`).

Exact screen layout, final artwork, and physical verification of night visibility remain open in
[the UI questions](docs/OPEN_QUESTIONS.md) (`Q-UI-001`, `Q-UI-003`, and `Q-UI-006`).
