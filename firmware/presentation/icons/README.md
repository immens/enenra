# Shared icon sources

`UI-039` / `DEC-196` select MDI 7.4.47 for indoor metrics, data/device states and controls,
and Erik Flowers Weather Icons 2.0.12 for weather. Prefer an upstream outline variant when available.
The SVGs under `sources/` are the original selected artwork. `catalog.json` owns semantic IDs,
archive/file hashes, library provenance and each icon's actual display sizes. Aliases share one
Web symbol and one mask at each required size. Use `display_sizes: []` for a Web-only icon: its source,
Web symbol and alias remain, while no LVGL mask is generated. Label the exact metric/condition beside
an ambiguous icon.

## Adding or adapting an icon

1. Add the original SVG under its library directory, then add a catalogue entry with its SHA256
   and required display size. Keep names semantic, for example `metric.temperature` or `quality.stale`.
2. Put custom artwork in `sources/custom/` and preserve the original's notices plus a modification
   notice when adapting third-party art. Custom entries may omit the upstream hash.
3. Keep all required licence text under `licenses/` and update `THIRD_PARTY_NOTICES.md` when adding
   or updating incorporated material. Preserve the original licences of third-party artwork.
4. Run the ordinary checks and inspect both Web and simulator output. Check physical-panel readability
   before accepting a new size or visually dense symbol.

The accepted SVG subset is monochrome path/group/basic-shape geometry in a square viewBox, with
no text, linked resources, executable content, paint servers or CSS dependency. Generation normalizes
paint to `currentColor` while preserving transparent shapes. Design tokens and state mappings set
the primary icon colour. Daytime-specific weather artwork is illustrative unless a
trusted day/night context is supplied; condition text remains authoritative.

## Build and maintenance

The Web Vite plugin generates an SVG sprite and typed semantic names. The sprite is included in the
ordinary deterministic gzip embedding. SVG and catalogue changes are target build dependencies.

The display and simulator share `icons.cmake`. Each build directory installs its own exact-lockfile
`@resvg/resvg-wasm` 2.6.2 host renderer. It has no npm runtime dependencies and is never embedded in
the device or Web client. Its alpha plane becomes an uncompressed LVGL 9.5 A8 descriptor in a generated
header. Inline const resources permit unused masks to be omitted by the compiler/linker. There is no
runtime SVG parser or writable copy of the complete icon set. A 24-pixel mask uses 576 bytes, a 32-pixel
mask 1,024 bytes, before descriptor/alignment overhead. Add sizes only where a consumer needs them.

For an independent preview, install the pinned host renderer with `npm ci --ignore-scripts --no-audit
--no-fund` in this directory, then run from the repository root

```sh
python3 tools/generate-icons.py --output build-icons --display
```

Normal generation is local. To restore selected upstream SVGs using the current reviewed archive/file pins

```sh
python3 tools/fetch-icon-sources.py
```

Changing a library version requires reviewing the catalogue hashes and retained licences together. The fetch
command never selects a newer release or replaces custom artwork. `check-web-assets.sh` compares complete
Web assets and display mask output from two independent generations. No-op generation preserves timestamps.
