"""UI-039: source integrity, shared aliases and safe SVG-to-resource generation."""

import copy
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("icon_generator", ROOT / "tools/generate-icons.py")
ICONS = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ICONS)


class IconGenerationTest(unittest.TestCase):
    def test_selected_sources_validate_and_aliases_share_one_symbol(self):
        data, drawings = ICONS.load_catalog(ICONS.DEFAULT_SOURCE)
        sprite, typescript = ICONS.web_resources(data, drawings)
        self.assertEqual(sprite.count("<symbol "), len(drawings))
        self.assertIn('"weather.freezing_rain"', typescript)
        self.assertIn('"weather.rain"', typescript)
        self.assertIn('"quality.stale"', typescript)
        self.assertNotIn("http://www.w3.org/1999/xlink", sprite)
        self.assertNotIn("<script", sprite)
        self.assertEqual((sprite, typescript), ICONS.web_resources(data, drawings))

    def test_active_svg_features_and_external_paints_are_rejected(self):
        for geometry in (
            '<script>alert(1)</script>', '<use href="outside.svg#icon"/>',
            '<path d="M0 0" onload="alert(1)"/>', '<path fill="url(https://outside)"/>',
            '<foreignObject/>', '<image href="data:image/png;base64,AAA"/>',
        ):
            with self.subTest(geometry=geometry), self.assertRaises(ValueError):
                ICONS.normalized_svg(('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24">'
                                      + geometry + '</svg>').encode())

    def test_custom_outline_root_paint_survives_generation(self):
        drawing = ICONS.normalized_svg(b'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"'
                                       b' fill="none" stroke="black"><path d="M1 1L23 23"/></svg>')
        data = {"icons": {"metric.custom": {"source": "custom/test.svg"}}}
        sprite, _ = ICONS.web_resources(data, {"custom/test.svg": drawing})
        self.assertIn('fill="none"', sprite)
        self.assertIn('stroke="currentColor"', sprite)

    def test_web_only_icon_keeps_its_web_alias(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            (directory / "sources").symlink_to(ICONS.DEFAULT_SOURCE.parent / "sources", target_is_directory=True)
            (directory / "licenses").symlink_to(ICONS.DEFAULT_SOURCE.parent / "licenses", target_is_directory=True)
            data = json.loads(ICONS.DEFAULT_SOURCE.read_text())
            data["icons"]["metric.voc"]["display_sizes"] = []
            source = directory / "catalog.json"
            source.write_text(json.dumps(data))
            loaded, drawings = ICONS.load_catalog(source)
            sprite, typescript = ICONS.web_resources(loaded, drawings)
            self.assertIn('"metric.voc"', typescript)
            self.assertIn("<symbol ", sprite)

    def test_bad_source_integrity_paths_and_sizes_are_rejected(self):
        original = json.loads(ICONS.DEFAULT_SOURCE.read_text())
        for changes in (
            {"source": "../../outside.svg"}, {"sha256": "0" * 64},
            {"display_sizes": [0]}, {"display_sizes": [24, 24]},
        ):
            with self.subTest(changes=changes), tempfile.TemporaryDirectory() as temp:
                directory = Path(temp)
                # Borrow immutable source/notice trees while mutating only this temporary manifest.
                (directory / "sources").symlink_to(ICONS.DEFAULT_SOURCE.parent / "sources", target_is_directory=True)
                (directory / "licenses").symlink_to(ICONS.DEFAULT_SOURCE.parent / "licenses", target_is_directory=True)
                data = copy.deepcopy(original)
                data["icons"]["metric.temperature"].update(changes)
                source = directory / "catalog.json"
                source.write_text(json.dumps(data))
                with self.assertRaises(ValueError):
                    ICONS.load_catalog(source)

    def test_noop_output_preserves_timestamp(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "icons.svg"
            ICONS.write_changed(path, "example")
            first = path.stat().st_mtime_ns
            ICONS.write_changed(path, "example")
            self.assertEqual(path.stat().st_mtime_ns, first)


if __name__ == "__main__":
    unittest.main()
