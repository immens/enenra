"""DEC-187: managed component inputs invalidate cached target evidence."""

from pathlib import Path
import runpy
import tempfile
import unittest


TOOLS = Path(__file__).resolve().parents[1]
profiles = runpy.run_path(str(TOOLS / "profile-fingerprint.py"))
profile_fingerprint = profiles["profile_fingerprint"]


class ProfileFingerprintTest(unittest.TestCase):
    def test_dependency_changes_invalidate_protected_profile(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            lockfile = "firmware/dependencies.lock"
            manifest = "firmware/main/idf_component.yml"
            evaluator = "firmware/evaluators/absolute_humidity/CMakeLists.txt"
            profile = "tools/check-protected-target.sh"
            for name in (
                lockfile, manifest, evaluator, "firmware/CMakeLists.txt", "firmware/partitions.csv",
                "firmware/sdkconfig.defaults", "firmware/sdkconfig.ordinary.defaults",
                "tools/idf.sh", "tools/profile-fingerprint.py", profile,
            ):
                path = project / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("initial\n", encoding="utf-8")

            def fingerprint():
                return profile_fingerprint(project, "v6.0.3", [profile])

            self.assertEqual(fingerprint(), fingerprint())
            for changed in (lockfile, manifest, evaluator):
                with self.subTest(changed=changed):
                    before = fingerprint()
                    (project / changed).write_text("replacement\n", encoding="utf-8")
                    self.assertNotEqual(before, fingerprint())
