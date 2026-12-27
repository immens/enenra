"""Exercise Clang-Tidy reuse with real compiler dependencies and a controlled runner."""

from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import re
import runpy
import shlex
import shutil
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch


cache = runpy.run_path(str(Path(__file__).resolve().parents[1] / "clang-tidy-cache.py"))


class ClangTidyCacheTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = root = Path(directory.name).resolve()
        self.header = root / "generated.h"
        self.header.write_text("#pragma once\n")
        (root / "nested.h").write_text('#ifdef __clang_analyzer__\n#include "generated.h"\n#endif\n')
        self.flags = root / "flags"
        self.flags.write_text("-DTEST=1")
        self.sources = [root / name for name in ("unit.cpp", "other.cpp")]
        self.sources[0].write_text('#include "nested.h"\n')
        self.sources[1].write_text("// independent\n")
        compiler = shutil.which("clang++") or shutil.which("c++")
        rows = [{"directory": str(root), "file": str(src),
                 "command": shlex.join([compiler, "@flags", "-o", "unit.o", "-c", str(src)])}
                for src in self.sources]
        (root / "compile_commands.json").write_text(json.dumps(rows))
        self.arguments = ["-p", str(root), "-j", "1", r"-source-filter=.*\.cpp$", "-quiet",
                          "-warnings-as-errors=*", "-header-filter=.*", "-checks=clang-analyzer-*"]
        # The host tool tests run before ESP-IDF activation.
        tools = patch.object(shutil, "which", return_value=compiler)
        tools.start()
        self.addCleanup(tools.stop)

    def verify(self, expected, status=0):
        runner = Mock(return_value=status)
        with patch.dict(cache["main"].__globals__, run_tidy=runner), redirect_stdout(io.StringIO()):
            self.assertEqual(cache["main"](self.arguments), status)
        if expected is None:
            runner.assert_not_called()
        else:
            filters = ["^" + re.escape(str(self.sources[i])) + "$" for i in expected]
            runner.assert_called_once_with(["run-clang-tidy", *self.arguments, *filters], len(filters) or 2)

    def test_interrupted_driver_cannot_report_success(self):
        with redirect_stdout(io.StringIO()), self.assertRaisesRegex(SystemExit, "did not finish"):
            cache["run_tidy"]([sys.executable, "-c", "print('[1/2][1.2s] clang-tidy')"], 2)

    def test_edit_during_analysis_does_not_certify_the_previous_source(self):
        for path in (self.header, self.root / "compile_commands.json"):
            def edit(*args):
                path.write_bytes(path.read_bytes() + b"\n")
                return 0

            with self.subTest(path=path), patch.dict(cache["main"].__globals__, run_tidy=edit):
                with self.assertRaisesRegex(SystemExit, "inputs changed"):
                    cache["main"](self.arguments)
                self.assertFalse((self.root / "clang-tidy.passed").exists())

    def test_selective_reuse_and_failed_run(self):
        self.verify([0, 1])
        self.verify(None)
        self.header.write_text("// changed generated dependency\n")
        self.verify([0], status=1)
        self.verify([0])
        self.sources[1].write_text("// NOLINT\n")
        self.verify([1])
        self.flags.write_text("-DTEST=2")
        self.verify([0, 1])
        self.arguments[-1] = "-checks=bugprone-*"
        self.verify([0, 1])
        self.verify(None)

    def test_missing_dependency_retries_all_without_recording_success(self):
        self.verify([0, 1])
        stamp = self.root / "clang-tidy.passed"
        before = stamp.read_bytes()
        self.header.unlink()
        self.verify([], status=1)
        self.assertEqual(stamp.read_bytes(), before)
        self.header.write_text("// repaired\n")
        self.verify([0])

    def test_external_config_and_time_macros_require_fresh_checks(self):
        self.verify([0, 1])
        config = self.root / ".clang-tidy"
        config.write_text("ExtraArgs: [-DLOCAL=1]\n")
        self.verify([])
        config.unlink()
        self.sources[1].write_text("auto now = __TIME__;\n")
        self.verify([])
