"""Verify that missing search support cannot silently pass policy checks."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


class ContextPrerequisites(unittest.TestCase):
    def test_requires_working_ripgrep(self):
        script = Path(__file__).resolve().parents[1] / "check-context.sh"
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "dirname").symlink_to(shutil.which("dirname"))
            for case in ("missing", "unsupported"):
                with self.subTest(case=case):
                    if case == "unsupported":
                        (root / "rg").symlink_to(shutil.which("false"))
                    result = subprocess.run(
                        [shutil.which("bash"), script], env={**os.environ, "PATH": directory},
                        capture_output=True, text=True, check=False,
                    )
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("ripgrep (rg)", result.stderr)
                    self.assertNotIn("policy passed", result.stdout)
