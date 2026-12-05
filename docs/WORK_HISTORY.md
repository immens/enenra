# Work history

[Open tasks](../PLAN.md) · [Station status](../STATUS.md) · [Recording rules](README.md#recording-rules)

## 2026-12-05

- **Mobile Status.** On phones, reading tooltips accumulated after taps. `WEB-STATUS-HINT-DISMISS-01` added outside-tap dismissal to the application handler.
  The full gate passed before USB deployment, and live Chromium confirmed touch and keyboard behavior.
  [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#reading-tooltip-touch-dismissal).

## 2026-12-04

- **Display.** The owner confirmed the Devices affordances and completed the phone Wi-Fi setup check.
  Physical display acceptance stays deferred while Web work proceeds.
  [Display evidence](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#local-wi-fi-recovery).
- **Web deployed.** The request covered temperature and pressure trends. The implementation also added
  the current pressure value to Microclimate and recorded it in `DEC-210`. The expanded scope was
  identified during owner review. `WEB-TREND-QUALITY-01` verified shared 3- and 24-hour styles and a
  synthetic full-day dataset. The USB flash preserved configuration and inventory, and six sensors
  passed a short target check. [Deployment](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#shared-24-hour-trend-styling).
- **Web review.** Pressure was under review. Readings were misaligned and tooltips blended into the card.
- **Web deployed.** `WEB-STATUS-ALIGN-01` aligned readings and anchored tooltips to icons and chart points.
  The full gate passed, and the station served matching assets. Live browser checks confirmed both
  changes. [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#summary-alignment-and-anchored-tooltips).
- **Context routing.** `CONTEXT-ROUTING-01` documented request lookup and record ownership, replacing stale
  memory snapshots with topic links. Walked the pressure, tooltip, and build routes. The context audit
  and quick gate passed. [Request routing](../AGENTS.md#request-and-context-routing).
- **Web scope correction.** The review identified uneven card heights and extra accordion icons. `WEB-STATUS-SCOPE-01` restored temperature and humidity in compact Microclimate, kept
  pressure in 24-hour history, and removed metric artwork from the row headers. The full gate passed
  before USB deployment and LAN checks passed on the new image.
  [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#compact-microclimate-and-plain-history-rows).
- **Web deployed.** Group headings can include artwork. `WEB-GROUP-ICONS-01` moved the
  existing icons to Gases, Particles and Microclimate and kept reading quality hints. The full gate
  and LAN checks passed. [Verification](audits/UI_REVIEW_FOLLOWUP_2026-12-04.md#icon-placement-in-the-web-status-summary).
