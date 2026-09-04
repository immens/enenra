# WEB-UI-TAILWIND-DAISY-01 delivery

Date: 2026-09-03<br>
Requirements: `WEB-004`, `UI-026`, `UI-033`; decision `DEC-164`

## Outcome

- Kept the existing Preact/TypeScript/Vite client, uPlot boundary, API contracts, polling, authorization,
  transaction flows and locally embedded asset delivery.
- Added exact build-time Tailwind CSS/`@tailwindcss/vite` 4.3.3 and DaisyUI 5.7.28 pins. Built-in themes are
  disabled, component classes use the visible `d-` prefix, and source detection is limited to checked-in
  `firmware/web/src` files.
- Migrated Status, Diagnostics and Settings to direct stock alerts, badges, buttons, cards, controls, lists,
  stats, status indicators and tabs plus Tailwind layout utilities. No project wrapper was added merely to
  rename a library class. `ui.ts` contains only complete literal mappings from bounded presentation tones.
- The owner-review pass fixed a page-height-dependent background, wide metric/diagnostic card density, responsive
  custom record grids, expert profile controls and omitted Daisy button bases. The redundant Hardware list was
  removed from Status; detailed acquisition/inventory hardware information remains owned by Diagnostics and the
  required summary fault projection remains independent from environmental assessment.
- A second wide-screen review compacted current-weather key/value pairs into a bounded two-column group, aligned
  the startup-inventory explanation with its card, arranged Settings as two independent semantic columns, restored
  the nested Location card radius and mapped known ESP-IDF HTTP details to readable text plus hexadecimal evidence.
- The actual family ceiling is `alert`, `badge`, `button`, `card`, `checkbox`, `fieldset`, `input`, `list`,
  `select`, `stat`, `status`, `tab`, and `textarea`. The two multiline DNS/SNTP controls justify `textarea`;
  unused `label`, `loading`, `table`, and `toggle` families from the earlier candidate ceiling are absent.
- Reduced project CSS from 351 lines / 27,247 bytes to 56 lines / 1,616 bytes. Reduced the shared palette from
  40 to 14 colors, overlays from six to one, and Web radii from five to two by removing legacy-widget-only
  values. Global typography/background, uPlot sizing and diagnostic-hash wrapping remain project-owned.
- Retained upstream MIT texts and updated the third-party register. Added repository tests for exact pins,
  bounded source scanning, family selection, removal of the parallel legacy class system and retained notices.

## Existing-component assessment

- **Use:** Tailwind CSS's official Vite integration and explicit source detection; DaisyUI's official component
  and theme contracts. Exact package versions and their local installed sources were checked before migration.
- **Keep:** pinned ESP-IDF v6.0.2 binary embedding and file-serving facilities. They deliver assets but do not
  provide a browser component system.
- **Reject for this task:** official `esp_lvgl_port` 2.9.0, because it is a target display/input runtime rather
  than a Web authoring replacement. Svelte/SvelteKit, runtime CSS/CDN delivery and a custom widget framework
  remain outside the accepted architecture.

## Resource result

- Complete embedded Web asset: **72,852 bytes**, +7,439 versus the preceding token build.
- Full images: ordinary **1,394,016 bytes**, protected-storage **1,402,720 bytes**, no-sensors
  **1,292,784 bytes**; each is +7,440 bytes versus the preceding baseline.
- Current CSS is 11,448 bytes gzip. There is no additional browser JavaScript and no new MCU state,
  task, request, allocation, or runtime styling work.

## Validation

- `./tools/check-web-assets.sh`: passed; independent bundles and generated token trees are byte-identical.
- `./tools/check.sh quick`: passed.
- `./tools/check.sh full`: passed through cleanup, normal/sanitized host tests, format/policy/tool checks,
  Clang-Tidy, protected target, deterministic Web assets and fresh ordinary/no-sensors profile builds.
- Synthetic headless Chromium covered Status, Diagnostics and ordinary/expert Settings at both 1,280 and 390 px,
  including dense records, feedback, disabled controls and non-color state labels. Document width equalled the
  viewport throughout; the same fixed gradient was computed across every page/mode combination.
- The ordinary image was flashed from the validated `build-profile-default` without erasing NVS. The running build
  reports `Sep 3 2026 22:01:25` and served the station API plus all three LAN pages. Browser checks on the physical
  target repeated the responsive/background assertions and reported no console errors. No maintenance command was
  invoked.
- A browser-only fixture exercised the wide populated weather card and `connection_failed` detail `0x7002`; no
  device state was changed. The first real weather request after the final restart returned HTTP 200. The three
  preceding-boot `ESP_ERR_HTTP_CONNECT` results remain transient transport evidence rather than a reproduced defect.
- `check.sh full` already produced and validated the ordinary image in `build-profile-default`; the additional
  default-directory build made during this delivery was redundant. Future post-gate flashing should use
  `./tools/idf.sh -B build-profile-default -p <serial-port> flash` directly.

## Remaining acceptance

The owner should inspect the flashed ordinary LAN UI and captive presentation in the actual phone/browser.
Automated LAN checks cannot prove captive-browser chrome, device HTTP concurrency or final physical-display
readability. Those remain connected-product evidence, not reasons to retain a second styling system.
