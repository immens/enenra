---
name: enenra-web-ui
description: Implement or refactor Enenra's Preact Web UI, shared design tokens, and Tailwind/daisyUI styling. Use for changes under firmware/web or UI-token generation; do not use to redefine firmware API or domain behavior.
---

# Enenra Web UI

Keep the bundled Web client small and consistent with the physical display. Product semantics come from the shared model and SRS.

## Establish the contract

1. Read `WEB-004` and affected requirements in `docs/SRS.md`, the UI constraints in `docs/ENGINEERING_BASELINE.md`, and the active Plan packet.
2. Open the affected bundled-client API contracts and source. Before changing polling, command feedback, or a route, read the Web ownership section in `docs/CODING_STANDARD.md`.

## Author the change

- Retain Preact, TypeScript, Vite, and uPlot. Do not introduce Svelte/SvelteKit, a browser styling runtime, CDN assets, built-in daisyUI themes, or a custom widget framework.
- Keep product state and wording in project code. Map domain/API values explicitly to the bounded presentation-tone vocabulary; never construct Tailwind class names from runtime values.
- Generate styling from the project token source. Use the existing `d-` prefixed daisyUI families configured by the Web stylesheet and accepted by `DEC-164`/`DEC-214`.
- Prefer an accepted shared project primitive or an existing daisyUI component. Add a project component only when it owns repeated behavior, accessibility, domain formatting, or meaningful composition rather than merely renaming classes.
- Keep credentials write-only and out of fixtures, screenshots, source, generated assets, and documentation.
- Before adding or changing a dependency, complete the repository's existing-component, exact-pin, lockfile, and third-party-notice checks.

## Verify and hand off

1. Run `./tools/check-web-assets.sh` while iterating and the gate required by `AGENTS.md` before handoff.
2. Check the complete compressed asset size rather than extrapolating from one component or source-file size.
3. Use `$enenra-web-qa` for browser-visible behavior or layout changes.
4. Report the changed files, checks, compressed-size effect when applicable, unresolved visual/browser risks, and exact next action.
