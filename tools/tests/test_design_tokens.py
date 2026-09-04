"""WEB-004: shared-palette validation, deterministic exports and consumer contracts."""

import copy
import importlib.util
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("design_tokens", ROOT / "tools/generate-design-tokens.py")
TOKENS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(TOKENS)


class DesignTokensTest(unittest.TestCase):
    def setUp(self):
        self.data = json.loads(TOKENS.DEFAULT_SOURCE.read_text(encoding="utf-8"))

    def test_exports_are_deterministic_and_resolve_one_changed_color(self):
        files = TOKENS.render(self.data)
        for section in ("colors", "overlays", "web_radii_px"):
            self.data[section] = dict(reversed(list(self.data[section].items())))
        self.assertEqual(files, TOKENS.render(self.data))
        self.data["colors"]["accent"] = "#123456"
        files = TOKENS.render(self.data)
        self.assertIn("--en-color-accent: #123456;", files["tokens.css"])
        self.assertIn("--en-overlay-focus: rgb(18 52 86 / 0.2);", files["tokens.css"])
        self.assertIn("--color-primary: #123456;", files["daisy-theme.css"])
        self.assertIn("kAccent = 0x123456U;", files["include/enenra/ui/design_tokens.h"])
        self.data["web_radii_px"]["field"] = 6
        files = TOKENS.render(self.data)
        self.assertIn("--en-radius-field: 6px;", files["tokens.css"])
        self.assertIn("--radius-field: 6px;", files["daisy-theme.css"])

    def test_rejects_bad_types_ranges_names_and_references(self):
        cases = [
            ("colors", "accent", "red"), ("colors", "accent", "#abcdef00"),
            ("colors", "accent", 123), ("colors", "Bad Name", "#abcdef"),
            ("overlays", "focus", {"color": "absent", "opacity": 0.2}),
            ("overlays", "focus", {"color": "accent", "opacity": -0.1}),
            ("overlays", "focus", {"color": "accent", "opacity": float("nan")}),
            ("overlays", "focus", {"color": "accent", "opacity": True}),
            ("overlays", "focus", {"color": "accent", "opacity": 1.1}),
            ("web_radii_px", "field", -1), ("web_radii_px", "field", float("inf")),
            ("web_radii_px", "field", "8px"), ("web_radii_px", "field", 1025),
        ]
        for section, name, value in cases:
            with self.subTest(section=section, name=name, value=value):
                data = copy.deepcopy(self.data)
                data[section][name] = value
                with self.assertRaises(ValueError):
                    TOKENS.render(data)
        for section in self.data:
            data = copy.deepcopy(self.data)
            del data[section]
            with self.assertRaises(ValueError):
                TOKENS.render(data)
        for group, key, value in (("colors", "primary", "missing"), ("radii", "field", "missing"),
                                  ("effects", "noise", 2), ("size_px", "field", 0)):
            data = copy.deepcopy(self.data)
            data["daisyui"][group][key] = value
            with self.assertRaises(ValueError):
                TOKENS.render(data)
        self.data["colors"].update({"a1": "#123456", "a-1": "#654321"})
        with self.assertRaisesRegex(ValueError, "collide"):
            TOKENS.render(self.data)

    def test_duplicate_json_and_invalid_source_do_not_overwrite_outputs(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "generated"
            source = Path(directory) / "tokens.json"
            source.write_text(json.dumps(self.data), encoding="utf-8")
            TOKENS.generate(source, output)
            first = {str(path.relative_to(output)): (path.read_bytes(), path.stat().st_mtime_ns)
                     for path in output.rglob("*") if path.is_file()}
            TOKENS.generate(source, output)
            self.assertEqual(first, {str(path.relative_to(output)): (path.read_bytes(), path.stat().st_mtime_ns)
                                    for path in output.rglob("*") if path.is_file()})
            source.write_text('{"colors": {}, "colors": {}}', encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "duplicate"):
                TOKENS.generate(source, output)
            self.assertEqual(first, {str(path.relative_to(output)): (path.read_bytes(), path.stat().st_mtime_ns)
                                    for path in output.rglob("*") if path.is_file()})

    def test_generated_header_compiles_without_ui_or_platform_dependencies(self):
        compiler = shutil.which("c++")
        self.assertIsNotNone(compiler, "the maintained host gate requires a C++ compiler")
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory)
            TOKENS.generate(TOKENS.DEFAULT_SOURCE, output)
            assertions = []
            for name, color in self.data["colors"].items():
                identifier = "k" + "".join(part.capitalize() for part in name.split("-"))
                assertions.append(f"static_assert(enenra::ui::tokens::{identifier} == 0x{color[1:]}U);")
            source = output / "check.cpp"
            source.write_text('#include "enenra/ui/design_tokens.h"\n' + "\n".join(assertions), encoding="utf-8")
            result = subprocess.run([compiler, "-std=c++20", "-fno-exceptions", "-fno-rtti", "-Wall", "-Wextra",
                                     "-Werror", "-fsyntax-only", "-I", str(output / "include"), str(source)],
                                    capture_output=True, text=True, timeout=30, check=False)
            self.assertEqual(result.returncode, 0, result.stderr[-2000:])

    def test_web_color_consumers_only_reference_exported_tokens(self):
        css = TOKENS.render(self.data)["tokens.css"]
        exported = set(re.findall(r"(--en-[a-z0-9-]+):", css))
        for path in (ROOT / "firmware/web/src").glob("*"):
            if path.suffix not in (".css", ".ts", ".tsx"):
                continue
            source = path.read_text(encoding="utf-8")
            references = set(re.findall(r"--en-[a-z0-9-]+", source))
            self.assertFalse(references - exported, f"{path.name}: undefined tokens {references - exported}")
            self.assertIsNone(re.search(r"#[0-9a-fA-F]{3,8}\b|\brgba?\(", source),
                              f"{path.name}: keep color definitions in the shared source")

    def test_ordinary_text_and_daisy_content_pairs_have_contrast(self):
        def luminance(color):
            channels = [int(color[index:index + 2], 16) / 255 for index in (1, 3, 5)]
            linear = [value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4 for value in channels]
            return sum(channel * weight for channel, weight in zip(linear, (0.2126, 0.7152, 0.0722)))

        colors = self.data["colors"]
        pairs = [(fg, bg) for fg in ("text", "text-secondary", "muted") for bg in ("canvas", "panel", "raised")]
        theme = self.data["daisyui"]["colors"]
        pairs.extend((theme[name + "-content"], theme[name]) for name in
                     ("primary", "secondary", "accent", "neutral", "info", "success", "warning", "error"))
        for foreground, background in pairs:
            levels = sorted((luminance(colors[foreground]), luminance(colors[background])))
            self.assertGreaterEqual((levels[1] + 0.05) / (levels[0] + 0.05), 4.5, (foreground, background))


if __name__ == "__main__":
    unittest.main()
