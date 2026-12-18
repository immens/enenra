# Enenra

<!-- impeccable:product-schema 1 -->

## Platform

web

The 320 × 480 portrait touchscreen runs LVGL. The station serves the same web app over
LAN and its captive Wi-Fi network. The [SRS](docs/SRS.md) covers both interfaces.

## Users

- **Room viewer.** At home or in an office, a glance should tell you whether the room
  needs attention and why, even if you don't know which sensors are installed.
- **Owner or maintainer.** A DIY builder checks the source, age and quality of a reading,
  configures the station, manages sensors and runs maintenance from the web app.
  The owner may also be the room viewer.

## Product Purpose

Enenra is an experimental, non-certified DIY monitor. Indoor measurements continue without
Wi-Fi or external services. Readings and advice are for information only. See the
[product notice](README.md) and SRS `PROD-010`.

**Room condition** shows the worst current rating among participating checks. Both screens
show the main cause, such as excess humidity or particulate levels. The web app also shows
what the evaluator recommends for that cause (`AQI-001` through `AQI-009`).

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

- Lead with Room condition and the dominant reason. Keep the evaluator’s advice in Web. Put
  measurement age, quality, and source within reach of the person investigating a reading.
- Keep time on the left of the panel. Center outdoor weather and put connectivity on the right.
  When a device needs attention, keep its name and fault in one message.
- Keep room conditions and equipment health independently visible. A fallback sensor can supply a
  current value while the accepted sensor’s fault remains visible. For a stale reading, show a dash
  with an age cue on the summary and the last value with its age if shown in details.
- Preserve the same meanings on both interfaces. Label estimated equivalent CO₂ distinctly from
  measured CO₂. Use the [shared tokens](firmware/presentation/design_tokens/tokens.json) and
  [icon catalogue](firmware/presentation/icons/catalog.json) when representing states.
  Match [assessment colors](docs/DECISIONS.md#assessment-colors-dec-240) across text and charts.
  Reserve turquoise for controls and service status.

## Accessibility & Inclusion

Pair color with a label, icon, or pattern that distinguishes environmental attention from device
or data faults. Check Room condition and the reason at about 1.5 m. Check readings,
units, quality, age, details and touch at up to 50 cm. Use the type sizes in [UI-027](docs/SRS.md)
for each viewing distance. Touch targets are at
least 9 × 9 mm. Text contrast minima are 4.5:1 for ordinary text and 3:1 for large text. Verify
physical readability on the selected panel (`UI-026` and `UI-027`).

At night the LCD can glow faintly. The RGB indicator carries the room state across the room.
Check recognition and comfort at 3–5 m with the intended diffuser (`UI-031`).

See [UI choices](docs/OPEN_QUESTIONS.md) for layout and artwork (`Q-UI-001`, `Q-UI-003`).
The [display trials](PLAN.md#display-settings) track night visibility with the diffuser (`Q-UI-006`).
