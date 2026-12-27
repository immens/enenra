"""DEC-131: cleanup removes local build state without touching sources or external paths."""

from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


class CleanTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name).resolve()
        self.project = self.root / "test checkout"
        self.write("firmware/CMakeLists.txt")
        self.script = self.project / "tools/clean.sh"
        self.script.parent.mkdir()
        shutil.copy2(Path(__file__).resolve().parents[1] / "clean.sh", self.script)

    def write(self, name, content="fixture\n"):
        path = self.project / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8")
        return path

    def clean(self, *args, check=True):
        return subprocess.run([self.script, *args], cwd=self.root, capture_output=True, text=True, check=check)

    def test_preview_and_removal_of_generated_outputs_only(self):
        idf = self.write(
            "tools/idf.sh",
            '#!/usr/bin/env bash\nset -eu\n'
            '[[ $# -eq 1 && "$1" == remove_managed_components ]]\n'
            'rm -r -- "${BASH_SOURCE[0]%/*}/../firmware/managed_components"\n',
        )
        idf.chmod(0o755)
        generated = (
            "build-host", "build-profile-protected-storage", "firmware/build", "firmware/build-clang", "firmware/web/dist",
            "firmware/web/node_modules", "firmware/presentation/icons/node_modules",
            "firmware/managed_components", "tools/tests/__pycache__",
        )
        for directory in generated:
            self.write(f"{directory}/artifact")
        for directory in ("build-debug-i2c", "firmware/cmake-build-debug", "build-sdk-6.0.3.a1B2c3/build"):
            self.write(f"{directory}/CMakeCache.txt", f"CMAKE_HOME_DIRECTORY:INTERNAL={self.project}/firmware\n")
        self.write("build-sdk-6.0.3.a1B2c3/sdkconfig")
        outside = self.root / "external builds"
        outside.mkdir()
        (self.project / "build-web-assets").symlink_to(outside, target_is_directory=True)
        (outside / "keep").touch()
        local_configs = ("firmware/sdkconfig", "firmware/sdkconfig.old")
        for name in local_configs:
            self.write(name)
        kept = (
            self.write("firmware/sdkconfig.defaults"), self.write("firmware/dependencies.lock"),
            self.write("firmware/web/package-lock.json"), self.write("build-personal/notes"),
            self.write("out/CMakeCache.txt", "CMAKE_HOME_DIRECTORY:INTERNAL=/another/project\n"),
            outside / "keep",
        )
        removed = (
            *generated, "build-debug-i2c", "firmware/cmake-build-debug", "build-sdk-6.0.3.a1B2c3",
            "build-web-assets", *local_configs,
        )
        targets = [self.project / name for name in removed]

        self.assertCountEqual(self.clean("--dry-run").stdout.splitlines(), [str(path) for path in targets])
        self.assertTrue(all(path.exists() for path in targets))
        self.clean()
        self.assertTrue(all(not path.exists() and not path.is_symlink() for path in targets))
        self.assertTrue(all(path.is_file() for path in kept))
        self.assertEqual(self.clean("--dry-run").stdout, "")

    def test_refuses_to_clean_through_a_symlink(self):
        outside = self.root / "external web"
        (outside / "dist").mkdir(parents=True)
        (self.project / "firmware/web").symlink_to(outside, target_is_directory=True)
        result = self.clean(check=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Refusing to clean through a symlink", result.stderr)
        self.assertTrue((outside / "dist").is_dir())

    def test_refuses_to_clean_a_source_directory_at_a_build_path(self):
        source = self.write("build-host/CMakeLists.txt")
        result = self.clean(check=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Refusing to clean a source directory", result.stderr)
        self.assertTrue(source.is_file())
