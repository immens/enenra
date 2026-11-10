#!/usr/bin/env python3
"""UI-039: validate shared SVG sources and emit deterministic Web/LVGL resources."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET


DEFAULT_SOURCE = Path(__file__).resolve().parents[1] / "firmware/presentation/icons/catalog.json"
NAME = re.compile(r"[a-z][a-z0-9_]*(?:\.[a-z][a-z0-9_]*)+\Z")
SOURCE = re.compile(r"(mdi|weather|custom)/[a-z0-9-]+\.svg\Z")
HASH = re.compile(r"[a-f0-9]{64}\Z")
GEOMETRY = {"g", "path", "circle", "ellipse", "rect", "line", "polyline", "polygon"}
ATTRIBUTES = {
    "d", "transform", "fill-rule", "clip-rule", "opacity", "fill-opacity", "stroke-opacity",
    "stroke-width", "stroke-linecap", "stroke-linejoin", "stroke-miterlimit",
    "x", "y", "width", "height", "cx", "cy", "r", "rx", "ry", "x1", "y1", "x2", "y2", "points",
}


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate catalogue key: {key}")
        result[key] = value
    return result


def write_changed(path, content):
    """A no-op generation preserves compiler-input timestamps."""
    path.parent.mkdir(parents=True, exist_ok=True)
    data = content.encode("utf-8")
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


def identifier(name):
    return "".join(word.capitalize() for word in re.split(r"[._]", name))


def normalized_svg(data):
    """Keep monochrome geometry only, with no references, active content or font dependency."""
    if re.search(br"<!DOCTYPE|<!ENTITY", data, re.IGNORECASE):
        raise ValueError("SVG document types and entities are prohibited")
    root = ET.fromstring(data)
    if root.tag != "{http://www.w3.org/2000/svg}svg":
        raise ValueError("expected an SVG root")
    view = root.get("viewBox", "")
    values = [float(v) for v in view.replace(",", " ").split()]
    if len(values) != 4 or not all(math.isfinite(v) for v in values):
        raise ValueError("expected a finite viewBox")
    if not 0 < values[2] == values[3] <= 4096:
        raise ValueError("icons require a square positive viewBox")
    for element in root.iter():
        tag = element.tag.removeprefix("{http://www.w3.org/2000/svg}")
        if element is not root and tag not in GEOMETRY:
            raise ValueError(f"unsupported SVG element: {tag}")
        element.tag = tag
        if element.text and element.text.strip():
            raise ValueError("SVG text is prohibited")
        element.text = None
        element.tail = None
        for key, value in list(element.attrib.items()):
            if re.search(r"url\s*\(|javascript:", value, re.IGNORECASE):
                raise ValueError("external/paint references are prohibited")
            if key in {"fill", "stroke"}:
                if value != "none":
                    if not re.fullmatch(r"#[a-fA-F0-9]{3}(?:[a-fA-F0-9]{3})?|black|white|currentColor", value):
                        raise ValueError("expected monochrome SVG paint")
                    element.set(key, "currentColor")
            elif key in ATTRIBUTES:
                continue
            elif key in {"id", "version", "viewBox", "{http://www.w3.org/XML/1998/namespace}space"}:
                del element.attrib[key]
            elif element is root and key == "style" and value.startswith("enable-background:"):
                del element.attrib[key]
            else:
                raise ValueError(f"unsupported SVG attribute: {key}")
    root.set("viewBox", " ".join(format(v, "g") for v in values))
    root.attrib.setdefault("fill", "currentColor")
    return root


def load_catalog(source):
    data = json.loads(source.read_text(encoding="utf-8"), object_pairs_hook=unique_object)
    if set(data) != {"libraries", "icons"} or not data["icons"]:
        raise ValueError("expected libraries and a nonempty icon catalogue")
    for library in data["libraries"].values():
        if set(library) != {"version", "archive_url", "archive_sha256", "prefix", "licenses"}:
            raise ValueError("invalid source-library provenance")
        if not HASH.fullmatch(library["archive_sha256"]) or not library["archive_url"].startswith("https://"):
            raise ValueError("source archives require HTTPS and SHA256")
        for name in library["licenses"]:
            if Path(name).name != name or not (source.parent / "licenses" / name).is_file():
                raise ValueError(f"missing retained licence: {name}")
    drawings = {}
    symbols = set()
    for name, entry in sorted(data["icons"].items()):
        if not NAME.fullmatch(name) or identifier(name) in symbols:
            raise ValueError(f"invalid or colliding semantic name: {name}")
        symbols.add(identifier(name))
        if set(entry) not in ({"source", "sha256", "display_sizes"}, {"source", "display_sizes"}):
            raise ValueError(f"invalid icon fields: {name}")
        match = SOURCE.fullmatch(entry["source"])
        if not match or (match[1] != "custom" and match[1] not in data["libraries"]):
            raise ValueError(f"invalid source path: {name}")
        path = source.parent / "sources" / entry["source"]
        if not path.resolve().is_relative_to((source.parent / "sources").resolve()):
            raise ValueError("source paths must remain inside the icon tree")
        raw = path.read_bytes()
        if (match[1] != "custom" or "sha256" in entry) and entry.get("sha256") != hashlib.sha256(raw).hexdigest():
            raise ValueError(f"source integrity mismatch: {name}")
        sizes = entry["display_sizes"]
        if not isinstance(sizes, list) or not sizes or len(set(sizes)) != len(sizes):
            raise ValueError("expected unique display sizes")
        if any(type(size) is not int or not 8 <= size <= 64 for size in sizes):
            raise ValueError("display sizes must be integers from 8 through 64")
        drawings.setdefault(entry["source"], normalized_svg(raw))
    return data, drawings


def web_resources(data, drawings):
    sprite = ET.Element("svg", {"xmlns": "http://www.w3.org/2000/svg"})
    source_ids = {}
    for index, (path, root) in enumerate(sorted(drawings.items())):
        source_ids[path] = f"i{index}"
        attributes = {key: value for key, value in root.attrib.items() if key not in {"x", "y", "width", "height"}}
        attributes["id"] = f"i{index}"
        symbol = ET.SubElement(sprite, "symbol", attributes)
        # Each source is emitted once even when several semantic names share it.
        symbol.extend(root)
    exports = ["// Generated from the shared icon catalogue. Do not edit.", "export const icons = {"]
    for name, entry in sorted(data["icons"].items()):
        path = entry["source"]
        exports.append(f"  {json.dumps(name)}: {{ symbol: {json.dumps(source_ids[path])}, viewBox: {json.dumps(drawings[path].get('viewBox'))} }},")
    exports.extend(["} as const;", "export type IconName = keyof typeof icons;", "export const weatherIcons = {"])
    for name in sorted(data["icons"]):
        if name.startswith("weather."):
            exports.append(f"  {json.dumps(name.removeprefix('weather.'))}: {json.dumps(name)},")
    exports.extend(["} as const;", ""])
    return ET.tostring(sprite, encoding="unicode") + "\n", "\n".join(exports)


def display_resource(data, drawings, renderer):
    """Extract the ready renderer's alpha plane into standard uncompressed LVGL descriptors."""
    header = ["#pragma once", "/// @file", "/// @brief Generated immutable UI-039 LVGL icon masks.",
              "#include <array>", "#include <cstdint>", '#include "lvgl.h"', "namespace enenra::ui::icons {"]
    with tempfile.TemporaryDirectory(prefix="enenra-icons-") as temporary:
        directory = Path(temporary)
        jobs = []
        aliases = {}
        for name, entry in sorted(data["icons"].items()):
            for size in sorted(entry["display_sizes"]):
                key = (entry["source"], size)
                if key not in aliases:
                    canonical = identifier(name) + str(size)
                    aliases[key] = canonical
                    drawing = drawings[entry["source"]]
                    drawing.set("xmlns", "http://www.w3.org/2000/svg")
                    drawing.set("width", str(size))
                    drawing.set("height", str(size))
                    svg = ET.tostring(drawing, encoding="unicode").replace("currentColor", "#ffffff")
                    (directory / (canonical + ".svg")).write_text(svg, encoding="utf-8")
                    jobs.append({"input": canonical + ".svg", "output": canonical + ".a8", "size": size})
        (directory / "render.json").write_text(json.dumps(jobs), encoding="utf-8")
        subprocess.run(["node", str(renderer), str(directory)], check=True)
        for job in jobs:
            pixels = (directory / job["output"]).read_bytes()
            size = job["size"]
            if len(pixels) != size * size or not any(pixels):
                raise ValueError("renderer returned an empty or incorrectly sized mask")
            name = Path(job["input"]).stem
            header.append(f"alignas(4) inline constexpr std::array<std::uint8_t, {len(pixels)}> k{name}Pixels{{{{")
            for offset in range(0, len(pixels), 24):
                header.append("  " + ", ".join(str(v) for v in pixels[offset:offset + 24]) + ",")
            header.extend(["}};", f"inline constexpr lv_image_dsc_t k{name}{{",
                           "  .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_A8, .flags = 0,",
                           f"             .w = {size}, .h = {size}, .stride = {size}, .reserved_2 = 0}},",
                           f"  .data_size = {len(pixels)}, .data = k{name}Pixels.data(),",
                           "  .reserved = nullptr, .reserved_2 = nullptr,", "};"])
        for name, entry in sorted(data["icons"].items()):
            for size in sorted(entry["display_sizes"]):
                alias = identifier(name) + str(size)
                canonical = aliases[(entry["source"], size)]
                if alias != canonical:
                    header.append(f"inline constexpr const auto& k{alias} = k{canonical};")
    return "\n".join(header + ["}  // namespace enenra::ui::icons", ""])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--display", action="store_true")
    parser.add_argument("--renderer", type=Path, default=DEFAULT_SOURCE.parent / "render.mjs")
    args = parser.parse_args()
    data, drawings = load_catalog(args.source.resolve())
    sprite, typescript = web_resources(data, drawings)
    outputs = {"icons.svg": sprite, "icons.ts": typescript}
    if args.display:
        outputs["include/enenra/ui/icons.h"] = display_resource(data, drawings, args.renderer.resolve())
    for path, body in outputs.items():
        write_changed(args.output / path, body)


if __name__ == "__main__":
    main()
