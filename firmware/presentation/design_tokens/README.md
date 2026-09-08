# Shared presentation tokens

`tokens.json` is the authoritative semantic palette source for `WEB-004` / `DEC-164`. It does not choose
primary display artwork or close `Q-UI-001` / `Q-UI-003`.

Edit the source, not generated CSS or binary arrays. The flat format has no expression language,
alias chains, theme inheritance, or external token imports.

- `colors`: named, opaque, lowercase six-digit sRGB values. These names describe visual roles.
  Environmental thresholds and driver states are defined separately. Legacy widget-specific shades
  are not retained.
- `overlays`: one named color and opacity in `[0, 1]`; CSS retains fractional opacity without 8-bit
  rounding. Display blending is adapter-owned.
- `web_radii_px`: current Web corner radii in CSS pixels, not display dimensions or physical touch sizes.
- `daisyui`: one-hop bindings to the palette/radii and Web-only component geometry/effects. The generated
  custom theme is consumed by the build-time DaisyUI pipeline; it adds no browser runtime.

Typed presentation mappings assign visual tones to domain and API states.
Do not change those mappings or interpret a hardware error as poor air merely to reuse a color. Required
states retain their text/icon cues; colors are not their only encoding.

## Generation and consumers

```sh
python3 tools/generate-design-tokens.py --output build-design-tokens
```

The output contains `tokens.css`, `daisy-theme.css` and `include/enenra/ui/design_tokens.h`. JSON validation
rejects duplicate keys, unknown bindings, malformed colors, invalid ranges and colliding C++ names.
Generation is deterministic and retains unchanged file timestamps. Generated files remain ignored.

The Vite integration generates these files before bundling and resolves `enenra-design-tokens` and
`enenra-daisy-theme` for `style.css`. Each distribution gets a sibling `build-design-tokens`
directory, so independent builds cannot reuse each other's token output. The target CMake
dependency list includes both JSON and
generator: editing either rebuilds the embedded assets. `HistoryChart` resolves the same CSS colors once
when constructing its canvas chart; no duplicate JavaScript palette is shipped. The application has one
fixed theme; live theme switching and token hot reload are not implemented.

The display component and exact-resolution simulator run the same generator into their build directories
and include the generated header. Its `enenra::ui::tokens` constants are sRGB `0xRRGGBB`, with no
platform/UI-library types, runtime tables,
allocation, or initialization. Include it through an ordinary dependency on the JSON and generator, not
by copying the header or depending on Web services. Pixel format, alpha blending, fonts, dimensions and
physical readability remain display-adapter work. RGB LED drive/gamma palettes and the temporary OLED
are intentionally unchanged: screen colors are not calibrated light-channel intensities.

`check.sh quick` runs generator/consumer/contrast tests and compiles the header independently.
`check-web-assets.sh` compares two complete generated token trees and compressed Web outputs.
Software contrast checks cover ordinary text and theme foreground/background pairs, not final-panel
optics, all possible overlays, or physical touch/readability acceptance.
