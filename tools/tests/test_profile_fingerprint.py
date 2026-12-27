"""DEC-187: managed component inputs invalidate cached target evidence."""

from pathlib import Path
import runpy
import tempfile
import unittest


TOOLS = Path(__file__).resolve().parents[1]
profiles = runpy.run_path(str(TOOLS / "profile-fingerprint.py"))
profile_fingerprint = profiles["profile_fingerprint"]
matching_builds = profiles["matching_builds"]


class ProfileFingerprintTest(unittest.TestCase):
    def test_reuse_requires_matching_resolved_inputs(self):
        with tempfile.TemporaryDirectory() as directory:
            a, b = Path(directory) / "ordinary", Path(directory) / "reference"
            for name in ("config/sdkconfig.json", "compile_commands.json", "toolchain/cflags",
                         "toolchain/cxxflags", "toolchain/ldflags"):
                for root in (a, b):
                    (root / name).parent.mkdir(parents=True, exist_ok=True)
                    (root / name).write_text(str(root / "output"))
            self.assertTrue(matching_builds(a, b))
            (a / "toolchain/cxxflags").write_text("-DDEBUG")
            self.assertFalse(matching_builds(a, b))
            (a / "toolchain/cxxflags").unlink()
            self.assertFalse(matching_builds(a, b))

    def test_dependency_changes_invalidate_both_profile_fingerprints(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            lockfile = "firmware/dependencies.lock"
            manifest = "firmware/main/idf_component.yml"
            evaluator = "firmware/evaluators/absolute_humidity/CMakeLists.txt"
            profiles = ("tools/check-build-profiles.sh", "tools/check-protected-target.sh")
            for name in (
                lockfile, manifest, evaluator, "firmware/CMakeLists.txt", "firmware/partitions.csv",
                "firmware/sdkconfig.defaults", "firmware/sdkconfig.ordinary.defaults",
                "tools/idf.sh", "tools/profile-fingerprint.py", *profiles,
            ):
                path = project / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("initial\n", encoding="utf-8")

            def fingerprints():
                return [profile_fingerprint(project, "v6.0.3", [profile]) for profile in profiles]

            initial = fingerprints()
            self.assertNotEqual(*initial)
            self.assertEqual(fingerprints(), initial)
            for changed in (lockfile, manifest, evaluator):
                with self.subTest(changed=changed):
                    before = fingerprints()
                    (project / changed).write_text("replacement\n", encoding="utf-8")
                    for old, new in zip(before, fingerprints()):
                        self.assertNotEqual(old, new)
