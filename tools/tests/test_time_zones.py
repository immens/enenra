"""Exercise the pinned projection check without downloading tzdb."""

from datetime import datetime, timezone
from pathlib import Path
import runpy
import unittest


updater = runpy.run_path(str(Path(__file__).resolve().parents[1] / "update-time-zones.py"))
verify = updater["verify_projection"]
zone = updater["recurring_zone"]


class TimeZoneProjection(unittest.TestCase):
    def test_skip_one_rollback_only_for_cuba(self):
        winter = datetime(2026, 12, 17, 12, tzinfo=timezone.utc)
        rule = "CST5CDT,M3.2.0/0,M11.1.0/1"
        for name in ("America/Havana", "Cuba"):
            verify(name, zone("CDT4"), rule, [winter])
            verify(name, zone("CST5"), rule, [winter.replace(year=2027)])
        with self.assertRaisesRegex(ValueError, "Other"):
            verify("Other", zone("CDT4"), rule, [winter])

    def test_mismatch_blocks_publication(self):
        with self.assertRaisesRegex(ValueError, "Etc/UTC"):
            verify("Etc/UTC", zone("UTC0"), "UTC1", [datetime(2027, 1, 1, tzinfo=timezone.utc)])
