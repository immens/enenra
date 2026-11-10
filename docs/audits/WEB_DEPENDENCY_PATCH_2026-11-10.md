# Web build dependency patch (2026-11-10)

`DEPENDENCY-WEB-PATCH-02` completes the Web follow-up from the
[November dependency review](DEPENDENCY_REVIEW_2026-11-10.md) under `WEB-004`, `DEC-164`, and `DEC-180`.

## Resolved graph and exposure

- Vite moves from 8.2.2 to 8.2.6. npm resolves Rolldown and its native bindings to 1.2.18.
  The upstream November fix for network-exposed development servers starts at Vite 8.2.5 with Rolldown
  1.2.17. The maintained build runs `vite build` and embeds only static output.
  [Vite release](https://github.com/vitejs/vite/releases/tag/v8.2.6),
  [Vite advisory](https://github.com/vitejs/vite/security/advisories/GHSA-p4f5-76q4-ffq7).
- The lock-only source-map-js patch moves 1.2.1 to 1.2.2 within the existing PostCSS consumer ranges.
  The advisory concerns hostile indexed source maps processed by build tooling.
  [Upstream fix and release](https://github.com/7rulnik/source-map-js/pull/79),
  [advisory](https://github.com/advisories/GHSA-68fv-2mgg-jv7q).
- Lock changes are confined to development dependencies in these closures. Both graphs have 174 package
  entries, including platform-specific entries. The Preact/uPlot runtime pins and peer ranges are unchanged.
  Upstream package licenses and the project notices were checked.

## Evidence

- Compared the exact before/after lock locally with the November 10 public npm OSV snapshot
  (231,599 records). The baseline matched six Vite advisories and one source-map-js advisory.
  The updated graph matched zero records. The November Vite advisory was absent from the snapshot
  and was checked directly against the upstream version and Rolldown requirements. No graph was uploaded.
  [OSV ecosystem dumps](https://google.github.io/osv.dev/data/#per-ecosystem-downloads).
- TypeScript, Web API deadline and history-selection regressions, and the reproducible double build passed.
  With the same input sources, embedded compressed assets grew from 74,158 to 74,160 bytes.
  HTML and CSS were byte-identical to the old build. The target-generated C++ asset file matched the
  independently built candidate.
- `./tools/check.sh full` passed normal and sanitized host tests, static checks, Web reproducibility,
  ordinary and protected-storage target builds, and driver/OLED exclusion checks. Image sizes were
  1,819,232 bytes ordinary (unchanged from the pre-patch build), 1,828,176 protected-storage, and
  1,744,560 no-sensors.
- Headless Chromium with synthetic data rendered the live CO2 tile and a populated uPlot canvas at
  1280 × 800 and 390 × 844 without horizontal overflow or console warnings/errors. The narrow startup
  fixture displayed the first-model and sensor-data waiting states. This was a local browser smoke test.
  Physical LAN and captive-browser checks remain separate acceptance evidence.

Next packet: `WEATHER-CONTRACT-01`.
