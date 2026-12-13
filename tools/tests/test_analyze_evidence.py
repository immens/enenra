"""Exercise the real monitor producer and offline resource comparisons."""

from contextlib import redirect_stdout
import csv
import io
import json
from pathlib import Path
import runpy
import tempfile
import unittest

TOOLS = Path(__file__).resolve().parents[1]
analysis = runpy.run_path(str(TOOLS / "analyze-evidence.py"))
fixtures = runpy.run_path(str(TOOLS / "tests/test_capture_soak_evidence.py"))
ELF = "ab" * 32


def monitor(path, *, legacy=False):
    """Include a transient device error and distinct sampled and lifetime minima."""
    clock = fixtures["FakeClock"]()

    def capture(url, timeout):
        index = int(clock.now)
        bundle = fixtures["fixture_bundle"](errors=3 if index else 1)
        payloads = bundle["payloads"]
        platform = payloads["platform"]
        platform["uptime_ms"] += index * 1000
        if not legacy:
            platform["build"]["app_elf_sha256"] = ELF
            platform["platform"] = {"reset": {"reason": "power_on"}}
            resources = platform["resources"]
            resources["internal_heap"] = {"total_bytes": 1001, "free_bytes": 250 if index == 1 else 251,
                                          "minimum_free_bytes": 180, "largest_free_block_bytes": 160 - index}
            stack = {"total_bytes": 1024, "minimum_free_bytes": 256}
            resources["station_loop"]["station_task_stack"] = dict(stack, available=True)
            resources["web_task_stack"] = stack
            resources["mqtt_worker"] = resources["gui_task"] = resources["weather_worker"]
            payloads["overview"] = {"mqtt": {"enabled": True, "session_usable": index != 1}}
            bundle["fetch_us"] = {"platform": 20 + index}
        if index == 1:
            payloads["station"]["devices"][0]["state"] = "degraded"
        return bundle

    with redirect_stdout(io.StringIO()):
        fixtures["SOAK"].monitor_run("http://fixture.local", path, 2, 1, 5, False, capture,
                                     clock.monotonic, clock.sleep)
    return [json.loads(line) for line in path.read_text().splitlines()]


class EvidenceTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name) / "run.jsonl"
        self.records = monitor(self.path)
        self.samples = [row for row in self.records if row["record"] == "sample"]

    def read(self, tail=b""):
        self.path.write_bytes(b"".join(json.dumps(row).encode() + b"\n" for row in self.records) + tail)
        return analysis["read_run"](self.path)

    def test_memory_measurements_and_counter_deltas(self):
        run = self.read()
        self.assertEqual((run.elapsed, run.samples, run.ended), (2000, 3, True))
        self.assertEqual((run.errors, run.transitions, run.mqtt_usable), (2, 1, 2))
        self.assertEqual(run.metrics["sampled heap min B"], 250)
        self.assertEqual(run.metrics["sampled heap total B"], 1001)
        self.assertEqual(run.metrics["largest block min B"], 158)
        self.assertEqual(run.metrics["SDK heap min B"], 180)
        self.assertEqual(run.metrics["web_task min B"], 256)
        self.assertEqual(run.metrics["web_task total B"], 1024)
        self.assertEqual(run.metrics["platform fetch max us"], 22)
        self.assertEqual(run.metrics["max sample gap ms"], 1000)
        self.assertEqual(run.reset, "power_on")
        with redirect_stdout(io.StringIO()) as output:
            analysis["report"]([self.path], [])
        self.assertNotIn("25%", output.getvalue())
        self.assertIn("errors_per_hour=3600.000", output.getvalue())
        self.assertNotIn("missing measurements", output.getvalue())

    def test_reject_impossible_sample(self):
        self.samples[1]["resources"]["internal_heap_free_bytes"] = 1002
        with self.assertRaisesRegex(ValueError, "free exceeds total"):
            self.read()

    def test_legacy_unavailable_without_false_violation(self):
        old = self.path.with_suffix(".ndjson")
        self.records = monitor(old, legacy=True)
        for row in self.records:
            row.pop("elapsed_ms", None)
        run = self.read()
        self.assertIsNone(run.elf)
        self.assertIsNone(run.elapsed)
        self.assertNotIn("largest block min B", run.metrics)
        self.assertNotIn("sampled heap total B", run.metrics)
        self.assertNotIn("gui_task min B", run.metrics)
        self.assertEqual(run.metrics["weather_worker min B"], 3072)

    def test_restart_on_last_sample_and_counter_reset(self):
        self.samples[1]["devices"][0]["acquisition_error_count"] = 0
        self.samples[-1]["uptime_ms"] = 20
        run = self.read()
        self.assertEqual((run.restarts, run.errors, run.counter_gaps, run.transitions), (1, 0, 1, 0))

    def test_failure_remains_visible_after_recovery(self):
        self.records.insert(3, {"record": "sample_failed", "failure": "private text"})
        self.records[-1].update(attempts=4, failures=1, skipped_intervals=2)
        run = self.read()
        self.assertEqual((run.samples, run.failed, run.skipped), (3, 1, 2))
        with redirect_stdout(io.StringIO()) as output:
            analysis["show_runs"]([run])
        self.assertIn("sampling gaps", output.getvalue())
        self.assertNotIn("private text", output.getvalue())

    def test_partial_tail_and_corruption(self):
        self.records.pop()
        run = self.read(b'{"rec')
        self.assertTrue(run.truncated)
        self.assertFalse(run.complete)
        with self.assertRaisesRegex(ValueError, "malformed JSON"):
            self.read(b'{"rec' + b"\n")

    def test_reject_inconsistent_completion(self):
        self.records[-1]["successes"] += 1
        with self.assertRaisesRegex(ValueError, "inconsistent successes"):
            self.read()

    def test_mixed_elf_with_identical_short_prefix(self):
        self.samples[-1]["app_elf_sha256"] = ELF[:12] + "0" * 52
        with self.assertRaisesRegex(ValueError, "mixed firmware"):
            self.read()

    def test_ota_capacity_matches_both_maintained_slots(self):
        with (TOOLS.parent / "firmware/partitions.csv").open(newline="") as stream:
            slots = {row[2].strip(): int(row[4].strip(), 0) for row in csv.reader(stream)
                     if len(row) >= 5 and row[1].strip() == "app"}
        self.assertEqual(slots, {name: analysis["APP_SLOT_BYTES"] for name in ("ota_0", "ota_1")})

    def test_build_comparison_and_matching(self):
        build = {"kind": analysis["SNAPSHOT"], "elf": ELF, "profile": "0" * 64,
                 "bytes": {"image": 4194304}, "archives": {"old": 90}, "host": {}}
        before = self.path.with_name("before.json")
        after = self.path.with_name("after.json")
        before.write_text(json.dumps(build))
        after.write_text(json.dumps(dict(build, bytes={"image": 4194305}, archives={"new": 12},
                                         profile="1" * 64, elf="f" * 64)))
        with redirect_stdout(io.StringIO()) as output:
            analysis["report"]([before, after], [])
            analysis["report"]([before], [self.path])
        text = output.getvalue()
        self.assertIn("fits both 4 MiB OTA slots, remaining per slot=+0", text)
        self.assertIn("exceeds 4 MiB OTA slots, remaining per slot=-1", text)
        self.assertIn("flags differ", text)
        self.assertRegex(text, r"old\s+90\s+0\s+-90")
        self.assertRegex(text, r"new\s+0\s+12\s+\+12")
        with self.assertRaisesRegex(ValueError, "mismatched"):
            analysis["report"]([after], [self.path])

    def test_distinguish_internal_and_external_bss(self):
        bss = {"size": 20, "sections": {"x": {"abbrev_name": ".bss", "size": 20}}}
        entry = {"abbrev_name": "same.a", "size": 42,
                 "memory_types": {"DIRAM": bss, "External RAM": bss, "Flash Code": {"size": 2}}}
        sizes, archives = analysis["linked_sizes"]({"a": entry, "b": entry})
        self.assertEqual(sizes["internal .bss"], 40)
        self.assertEqual(sizes["External RAM"], 40)
        self.assertEqual(archives["same.a"], 84)


if __name__ == "__main__":
    unittest.main()
