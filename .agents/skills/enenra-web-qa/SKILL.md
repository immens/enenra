---
name: enenra-web-qa
description: Validate Enenra's ordinary and captive Web UI with a real browser. Use for browser-visible regressions, responsive layout, settings flows, or target Web debugging; do not use as a substitute for host or firmware tests.
---

# Enenra Web QA

Verify what a person can see and do, independently of the available browser-automation product.

## Define coverage

1. Read the relevant `WEB-*`, `NET-*`, and `SEC-*` requirements, affected routes in `docs/WEB_API.md`, and the implementation claim being tested.
2. Build a compact QA inventory from the request, changed controls, reachable states, and claims intended for handoff. Include the happy path and proportionate rejected, unavailable, stale, or reconnecting states.
3. For a changed implementation, run the focused deterministic Web checks. Report browser fixtures,
   ordinary LAN and a physical captive client as distinct evidence when the task covers them.

## Exercise the UI

- Use any available real-browser automation that supports normal pointer, keyboard, touch, navigation, viewport, and screenshot operations. Prefer stable semantic locators and ordinary user input over page-script mutation.
- Check an ordinary desktop viewport, a realistic narrow phone viewport, and the captive-browser surface when the change can affect it. Recheck after every navigation or material state change.
- Inspect the initial viewport, the densest realistic state, loading/success/failure feedback, responsive reflow, clipping, overflow, contrast, focus, labels, and disabled or pending controls.
- Confirm visible results, not only HTTP status or DOM presence. A control that technically exists but gives no perceptible feedback fails the check.
- When a bulk diagnostics read and an operation observer update the same panel, hold the older response until the newer state is visible. Release the old response and verify the current state and its controls stay visible. Exercise the normal controls with intercepted API responses so the test does not change station state.
- Use only a target URL and credentials explicitly supplied or already authorized for the task. Never discover, change, store, print, or document private network configuration; never manage the host's network connection.
- Keep screenshots and traces in a temporary or ignored artifact directory. Redact secrets and private deployment identity before retaining or sharing evidence.

## Report

Summarize the viewports and flows exercised, observable results, defect classes checked, artifact locations when retained, and any state that could not be reached. Keep routine automation output bounded and preserve verbose traces only for a failing case.
