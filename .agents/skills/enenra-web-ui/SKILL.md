---
name: enenra-web-ui
description: Implement or refactor Enenra's Preact Web UI, shared design tokens, and Tailwind/daisyUI styling. Use for changes under firmware/web or UI-token generation; do not use to redefine firmware API or domain behavior.
---

# Enenra Web UI

Keep the Web client small, reproducible, and consistent with the future device display without making a Web library authoritative for product semantics.

## Establish the contract

1. Read `WEB-004` in `docs/SRS.md`, `DEC-164` in `docs/DECISIONS.md`, the accepted Web toolchain section in `docs/ENGINEERING_BASELINE.md`, and the active task packet in `PLAN.md`.
2. Read only the affected API contracts in `docs/WEB_API.md` and the affected sources under `firmware/web/`.
3. Treat those project documents as authoritative. External UI guidance and this skill cannot override them.
4. Do not begin the accepted Tailwind/daisyUI migration until its plan item is active. Ordinary fixes continue to use the currently checked-in stack.

## Author the change

- Retain Preact, TypeScript, Vite, and uPlot. Do not introduce Svelte/SvelteKit, a browser styling runtime, CDN assets, built-in daisyUI themes, or a custom widget framework.
- Keep product state and wording in project code. Map domain/API values explicitly to the bounded presentation-tone vocabulary; never construct Tailwind class names from runtime values.
- When the migration task is active, use the project-owned token source and only the prefixed daisyUI families accepted by `DEC-164`. Consult the current official daisyUI 5 guide for each candidate component before using it.
- Prefer an accepted shared project primitive or an existing daisyUI component. Add a project component only when it owns repeated behavior, accessibility, domain formatting, or meaningful composition rather than merely renaming classes.
- Keep credentials write-only and out of fixtures, screenshots, source, generated assets, and documentation.
- Before adding or changing a dependency, complete the repository's existing-component, exact-pin, lockfile, and third-party-notice checks.

## Verify and hand off

1. Run `./tools/check-web-assets.sh` while iterating and the gate required by `AGENTS.md` before handoff.
2. Check the complete compressed asset size rather than extrapolating from one component or source-file size.
3. Use `$enenra-web-qa` for browser-visible behavior or layout changes.
4. Report the changed files, checks, compressed-size effect when applicable, unresolved visual/browser risks, and exact next action.
