"""DEC-187: managed component inputs invalidate cached target evidence."""

from pathlib import Path
import runpy
import tempfile
import unittest


TOOLS = Path(__file__).resolve().parents[1]
profile_fingerprint = runpy.run_path(str(TOOLS / "profile-fingerprint.py"))["profile_fingerprint"]


class ProfileFingerprintTest(unittest.TestCase):
    def test_dependency_changes_invalidate_both_profile_fingerprints(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            lockfile = "firmware/dependencies.lock"
            manifest = "firmware/main/idf_component.yml"
            profiles = ("tools/check-build-profiles.sh", "tools/check-protected-target.sh")
            for name in (
                lockfile, manifest, "firmware/CMakeLists.txt", "firmware/partitions.csv",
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
            for changed in (lockfile, manifest):
                with self.subTest(changed=changed):
                    before = fingerprints()
                    (project / changed).write_text("replacement\n", encoding="utf-8")
                    for old, new in zip(before, fingerprints()):
                        self.assertNotEqual(old, new)
