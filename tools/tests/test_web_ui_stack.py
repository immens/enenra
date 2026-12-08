"""WEB-004: bounded Tailwind/daisyUI integration and retained-license policy."""

import json
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]
WEB = ROOT / "firmware/web"


class WebUiStackTest(unittest.TestCase):
    def test_direct_dependencies_and_source_scan_are_bounded(self):
        package = json.loads((WEB / "package.json").read_text(encoding="utf-8"))
        versions = package["devDependencies"]
        lock = json.loads((WEB / "package-lock.json").read_text(encoding="utf-8"))["packages"]
        for name in ("tailwindcss", "@tailwindcss/vite", "daisyui"):
            self.assertRegex(versions[name], r"^\d+\.\d+\.\d+$")
            self.assertEqual(versions[name], lock[f"node_modules/{name}"]["version"])
        self.assertEqual(versions["tailwindcss"], versions["@tailwindcss/vite"])

        css = (WEB / "src/style.css").read_text(encoding="utf-8")
        self.assertIn('@import "tailwindcss" source(none);', css)
        self.assertIn('@source "./";', css)
        self.assertIn('themes: false;', css)
        self.assertIn('prefix: "d-";', css)
        match = re.search(r"include:\s*([^;]+);", css)
        self.assertIsNotNone(match)
        self.assertEqual(
            {item.strip() for item in match.group(1).split(",")},
            {
                "alert", "badge", "button", "card", "checkbox", "fieldset", "input", "list",
                "select", "stat", "status", "tab", "textarea", "tooltip",
            },
        )

    def test_legacy_widget_classes_are_not_kept_as_a_parallel_style_system(self):
        source = "\n".join(path.read_text(encoding="utf-8") for path in sorted((WEB / "src").glob("*.tsx")))
        legacy = {
            "authority-prompt", "checkbox-field", "configuration-result", "diagnostic-panel",
            "diagnostic-state", "evaluator-settings", "event-heading", "expert-toggle",
            "inventory-match", "maintenance-record", "network-settings", "owner-password",
            "password-result", "primary-nav", "resource-card", "settings-empty", "settings-error",
            "system-alert", "weather-freshness", "weather-panel",
        }
        for name in sorted(legacy):
            with self.subTest(name=name):
                self.assertNotRegex(source, rf'class=(?:"[^"\n]*|\{{[^\n]*)\b{re.escape(name)}\b')

    def test_static_daisy_button_modifiers_include_the_base_component(self):
        for path in sorted((WEB / "src").glob("*.tsx")):
            source = path.read_text(encoding="utf-8")
            for classes in re.findall(r'class="([^"]*)"', source):
                tokens = set(classes.split())
                if any(token.startswith("d-btn-") for token in tokens):
                    with self.subTest(path=path.name, classes=classes):
                        self.assertIn("d-btn", tokens)

    def test_daisy_list_rows_do_not_override_the_component_grid(self):
        for path in sorted((WEB / "src").glob("*.tsx")):
            source = path.read_text(encoding="utf-8")
            for classes in re.findall(r'class="([^"]*)"', source):
                tokens = set(classes.split())
                if "d-list-row" in tokens:
                    with self.subTest(path=path.name, classes=classes):
                        self.assertFalse(any("grid-cols-" in token for token in tokens))

    def test_required_mit_notices_are_retained(self):
        notices = (ROOT / "THIRD_PARTY_NOTICES.md").read_text(encoding="utf-8")
        for name in ("TAILWINDCSS.txt", "DAISYUI.txt"):
            text = (WEB / "licenses" / name).read_text(encoding="utf-8")
            self.assertIn("MIT License", text)
            self.assertIn(name, notices)


if __name__ == "__main__":
    unittest.main()
