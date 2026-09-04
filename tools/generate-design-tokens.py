#!/usr/bin/env python3
"""Emit WEB-004 CSS/Daisy and display RGB888 constants from a flat project palette."""

import argparse
import json
import math
import re
from pathlib import Path

DEFAULT_SOURCE = Path(__file__).resolve().parents[1] / "firmware/presentation/design_tokens/tokens.json"
NAME = re.compile(r"[a-z][a-z0-9]*(?:-[a-z0-9]+)*\Z")
HEX = re.compile(r"#[0-9a-f]{6}\Z")
DAISY_COLORS = {"base-100", "base-200", "base-300", "base-content"} | {
    name + suffix for name in ("primary", "secondary", "accent", "neutral", "info", "success", "warning", "error")
    for suffix in ("", "-content")
}


def unique_object(pairs):
    """Do not let JSON's last-key-wins behavior hide a conflicting definition."""
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate key: {key}")
        result[key] = value
    return result


def keys(value, expected=None):
    if not isinstance(value, dict) or not value or any(not NAME.fullmatch(key) for key in value):
        raise ValueError("expected a nonempty object with lowercase kebab-case names")
    if expected is not None and set(value) != set(expected):
        raise ValueError(f"expected keys: {sorted(expected)}")


def number(value, minimum, maximum):
    if type(value) not in (int, float) or not math.isfinite(value) or not minimum <= value <= maximum:
        raise ValueError(f"expected a finite number in [{minimum}, {maximum}]")


def validate(data):
    # The source has no aliases between tokens, expression evaluation, or recursive reference graph.
    if not isinstance(data, dict) or set(data) != {"colors", "overlays", "web_radii_px", "daisyui"}:
        raise ValueError("expected colors, overlays, web_radii_px and daisyui")
    colors = data["colors"]
    keys(colors)
    if any(not isinstance(value, str) or not HEX.fullmatch(value) for value in colors.values()):
        raise ValueError("colors must be lowercase six-digit sRGB hex values")
    identifiers = {"".join(part.capitalize() for part in name.split("-")) for name in colors}
    if len(identifiers) != len(colors):
        raise ValueError("color names collide as C++ identifiers")
    keys(data["overlays"])
    for overlay in data["overlays"].values():
        keys(overlay, {"color", "opacity"})
        if not isinstance(overlay["color"], str) or overlay["color"] not in colors:
            raise ValueError("overlay references an unknown color")
        number(overlay["opacity"], 0, 1)
    keys(data["web_radii_px"])
    for radius in data["web_radii_px"].values():
        number(radius, 0, 1024)
    theme = data["daisyui"]
    # Underscores here are fixed schema fields, not exported token identifiers.
    if not isinstance(theme, dict) or set(theme) != {"colors", "radii", "size_px", "effects"}:
        raise ValueError("expected Daisy colors, radii, size_px and effects")
    keys(theme["colors"], DAISY_COLORS)
    keys(theme["radii"], {"selector", "field", "box"})
    for bindings, source in ((theme["colors"], colors), (theme["radii"], data["web_radii_px"])):
        if any(not isinstance(value, str) or value not in source for value in bindings.values()):
            raise ValueError("Daisy binding references an unknown token")
    keys(theme["size_px"], {"selector", "field", "border"})
    for size in theme["size_px"].values():
        number(size, 0.1, 32)
    keys(theme["effects"], {"depth", "noise"})
    if any(type(value) is not int or value not in (0, 1) for value in theme["effects"].values()):
        raise ValueError("Daisy effects must be integer 0 or 1")


def render(data):
    """Return complete deterministic files; validate before writing any output."""
    validate(data)
    colors = data["colors"]
    css = ["/* Generated from design_tokens/tokens.json; do not edit. */", ":root {"]
    for name, value in sorted(colors.items()):
        css.append(f"  --en-color-{name}: {value};")
    for name, overlay in sorted(data["overlays"].items()):
        rgb = colors[overlay["color"]]
        channels = " ".join(str(int(rgb[index:index + 2], 16)) for index in (1, 3, 5))
        css.append(f"  --en-overlay-{name}: rgb({channels} / {overlay['opacity']:g});")
    for name, radius in sorted(data["web_radii_px"].items()):
        css.append(f"  --en-radius-{name}: {radius:g}px;")
    css.append("}\n")

    theme = data["daisyui"]
    daisy = [css[0], '@plugin "daisyui/theme" {', '  name: "enenra";', "  default: true;",
             "  prefersdark: true;", "  color-scheme: dark;"]
    for name, color in sorted(theme["colors"].items()):
        daisy.append(f"  --color-{name}: {colors[color]};")
    for name, radius in sorted(theme["radii"].items()):
        daisy.append(f"  --radius-{name}: {data['web_radii_px'][radius]:g}px;")
    for name, size in sorted(theme["size_px"].items()):
        variable = "border" if name == "border" else f"size-{name}"
        daisy.append(f"  --{variable}: {size:g}px;")
    for name, value in sorted(theme["effects"].items()):
        daisy.append(f"  --{name}: {value};")
    daisy.append("}\n")

    header = ["/**", " * @file", " * @brief Generated sRGB RGB888 colors (0xRRGGBB); not physical LED drive values.",
              " * Regenerate from design_tokens/tokens.json. Display layout and alpha blending remain adapter-owned.",
              " */", "#pragma once", "", "#include <cstdint>", "", "namespace enenra::ui::tokens {", ""]
    for name, color in sorted(colors.items()):
        identifier = "k" + "".join(part.capitalize() for part in name.split("-"))
        header.append(f"inline constexpr std::uint32_t {identifier} = 0x{color[1:].upper()}U;")
    header.append("\n}  // namespace enenra::ui::tokens\n")
    return {"tokens.css": "\n".join(css), "daisy-theme.css": "\n".join(daisy),
            "include/enenra/ui/design_tokens.h": "\n".join(header)}


def generate(source, output):
    data = json.loads(source.read_text(encoding="utf-8"), object_pairs_hook=unique_object)
    for name, content in render(data).items():
        target = output / name
        target.parent.mkdir(parents=True, exist_ok=True)
        # Stable mtimes avoid needlessly recompiling future display consumers.
        if not target.exists() or target.read_text(encoding="utf-8") != content:
            with target.open("w", encoding="utf-8", newline="\n") as stream:
                stream.write(content)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--output", type=Path, required=True)
    arguments = parser.parse_args()
    try:
        generate(arguments.source, arguments.output)
    except (ValueError, OSError) as error:
        parser.exit(1, f"Design token generation failed: {error}\n")
