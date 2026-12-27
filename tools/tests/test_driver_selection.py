"""Check driver selection without an ESP-IDF build."""

import json
from pathlib import Path
import runpy
import subprocess
import sys
import tempfile
import unittest


CHECK = Path(__file__).resolve().parents[1] / "check-driver-integration.py"
driver = runpy.run_path(str(CHECK))


class DriverSelectionTest(unittest.TestCase):
    def test_explicit_defaults(self):
        token = "CONFIG_ENENRA_DRIVER_EXAMPLE"
        selection = driver["driver_selection"]
        self.assertTrue(selection(f"{token}=y", token))
        self.assertFalse(selection(f"# {token} is not set", token))
        self.assertFalse(selection(f"{token}=n", token))
        self.assertIsNone(selection("", token))
        self.assertIsNone(selection(f"{token}=y\n{token}=n", token))

    def test_local_override_requires_matching_sources_and_capacities(self):
        with tempfile.TemporaryDirectory() as directory:
            config = Path(directory) / "sdkconfig"
            graph = Path(directory) / "compile_commands.json"
            config_lines, sources = [], [str(driver["FIRMWARE"] / "main/station/sensor_station.cpp")]
            totals = dict.fromkeys(driver["CAPACITY_FIELDS"], 0)
            for path in driver["DRIVERS"].glob("*/Kconfig"):
                name = driver["CONFIG_RE"].search(path.read_text()).group(1)
                token = f"CONFIG_{name}"
                enabled = driver["driver_selection"](driver["DEFAULTS"], token)
                if name == "ENENRA_DRIVER_SCD4X":
                    enabled = not enabled
                config_lines.append(f"{token}=y" if enabled else f"# {token} is not set")
                if enabled:
                    sources.extend(str(p) for p in path.parent.rglob("*") if p.suffix in driver["SOURCE_SUFFIXES"])
                if not driver["is_local_system"](path.parent):
                    family = name.removeprefix("ENENRA_DRIVER_")
                    for field in totals:
                        value = int(enabled or field == "INVENTORY_DEVICES")
                        config_lines.append(f"CONFIG_ENENRA_CAPACITY_{family}_{field}={value}")
                        totals[field] += value
            flags = [f"-D{flag}={totals[field]}" for field, flag in driver["CAPACITY_FIELDS"].items()]
            config.write_text("\n".join(config_lines))
            commands = [{"file": src, "command": "clang++ -c"} for src in sources]
            commands[0]["command"] += " " + " ".join(flags)
            graph.write_text(json.dumps(commands))

            def check(*args):
                return subprocess.run([sys.executable, CHECK, "--config", config, "--compile-commands", graph, *args],
                                      capture_output=True, text=True)

            result = check()
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("differs from the maintained default", check("--require-defaults").stderr)
            # A dependency string in another command does not compile the missing file.
            missing = commands.pop()["file"]
            commands[0]["command"] = "clang++ -include " + missing + " " + " ".join(flags[1:])
            graph.write_text(json.dumps(commands))
            failure = check()
            self.assertNotEqual(failure.returncode, 0)
            self.assertIn("Target graph disagrees", failure.stderr)
            self.assertIn("ENENRA_PROFILE_SENSOR_PROVIDER_COUNT", failure.stderr)
