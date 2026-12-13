"""Regression tests for the dependency-free soak-evidence helper."""

from __future__ import annotations

from contextlib import redirect_stdout
import copy
from http.client import IncompleteRead
import importlib.util
import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch


SCRIPT_PATH = Path(__file__).resolve().parents[1] / "capture-soak-evidence.py"
SPEC = importlib.util.spec_from_file_location("capture_soak_evidence", SCRIPT_PATH)
if SPEC is None or SPEC.loader is None:
    raise RuntimeError(f"Cannot load {SCRIPT_PATH}")
SOAK = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = SOAK
SPEC.loader.exec_module(SOAK)


def fixture_bundle(errors: int = 0, occurred_ms: int | None = None) -> dict[str, object]:
    """Build one minimal complete bundle using the current private API contracts."""
    last_acquisition_error: dict[str, object] | None = None
    if occurred_ms is not None:
        last_acquisition_error = {
            "status": "nack",
            "context": "measurement",
            "io_operation": "write",
            "detail": 264,
            "occurred_ms": occurred_ms,
            "age_ms": 100,
        }
    return {
        "kind": SOAK.BUNDLE_KIND,
        "fetch_us": dict.fromkeys(SOAK.ENDPOINTS, 10),
        "captured_at_utc": "2026-08-30T12:00:00+00:00",
        "payloads": {
            "station": {"state": "ready", "faults": [], "metrics": []},
            "overview": {
                "devices": [
                    {
                        "instance": "0x000001234567",
                        "family": "sgp30",
                        "manufacturer": "Sensirion",
                        "model": "SGP30",
                        "bus": 0,
                        "address": 88,
                        "state": "operational",
                        "last_success_ms": 3_599_000,
                        "last_success_age_ms": 1_000,
                        "last_error": {
                            "status": "ok",
                            "context": "none",
                            "io_operation": "none",
                            "detail": 0,
                        },
                        "consecutive_errors": 0,
                        "acquisition_error_count": errors,
                        "last_acquisition_error": last_acquisition_error,
                    }
                ],
            },
            "platform": {
                "uptime_ms": 3_600_000,
                "build": {
                    "project": "enenra",
                    "version": "0.1.0-dev",
                    "compiled_date": "2026-08-30",
                    "compiled_time": "12:00:00Z",
                    "idf_version": "v6.0.2",
                    "app_elf_sha256": "ab" * 32,
                    "board_profile": "test-board",
                },
                "platform": {"reset": {"reason": "power_on"}},
                "resources": {
                    "internal_heap": {
                        "total_bytes": 300_000, "free_bytes": 160_000,
                        "minimum_free_bytes": 150_000, "largest_free_block_bytes": 90_000,
                    },
                    "web_task_stack": {"total_bytes": 6144, "minimum_free_bytes": 2048},
                    "mqtt_worker": {"available": False},
                    "gui_task": {"available": False},
                    "station_loop": {
                        "available": True,
                        "cycle_wall_max_us": 42_000,
                        "scheduler_late_max_ms": 7,
                        "station_task_stack": {"available": False},
                    },
                    "weather_worker": {
                        "available": True,
                        "task_stack": {
                            "total_bytes": 6_144,
                            "minimum_free_bytes": 3_072,
                            "peak_used_percent": 50.0,
                        },
                        "task_execution": {
                            "affinity_core": 0,
                            "observed_core": 0,
                            "priority": 4,
                        },
                    },
                },
            },
            "driver_inputs": {
                "state": "ready",
                "captured_ms": 3_600_000,
                "inputs": [{"state": "active"}],
            },
            "events": {
                "revision": 1,
                "capacity": 32,
                "count": 1,
                "overwritten": 0,
                "events": [
                    {
                        "severity": "warning",
                        "category": "recovery",
                    }
                ],
            },
        },
    }


class FakeClock:
    """Advance monitor scheduling without sleeping in real time."""

    def __init__(self) -> None:
        self.now = 0.0

    def monotonic(self) -> float:
        return self.now

    def sleep(self, seconds: float) -> None:
        self.now += seconds


class SoakEvidenceTest(unittest.TestCase):
    """Exercise extraction, privacy, comparison, and JSON-lines monitoring."""

    def test_monitor_duration_can_span_multiple_weeks(self) -> None:
        self.assertEqual(SOAK.parse_duration("336h"), 14 * 24 * 3600)

    def test_capture_does_not_retain_target_url(self) -> None:
        payloads = fixture_bundle()["payloads"]
        assert isinstance(payloads, dict)

        def fetcher(url: str, timeout_seconds: float) -> dict[str, object]:
            self.assertEqual(timeout_seconds, 5.0)
            name = next(name for name, path in SOAK.ENDPOINTS.items() if url.endswith(path))
            value = payloads[name]
            assert isinstance(value, dict)
            return copy.deepcopy(value)

        bundle = SOAK.capture_bundle("http://private-device.local", 5.0, fetcher)
        self.assertNotIn("private-device.local", json.dumps(bundle))
        self.assertEqual(set(bundle["payloads"]), set(SOAK.ENDPOINTS))
        self.assertEqual(SOAK.summarize(bundle).devices[0].model, "SGP30")

    def test_fetch_maps_incomplete_chunked_body_to_bounded_evidence_error(self) -> None:
        class Headers:
            @staticmethod
            def get_content_type() -> str:
                return "application/json"

        class Response:
            headers = Headers()

            def __enter__(self) -> "Response":
                return self

            def __exit__(self, *args: object) -> None:
                return None

            @staticmethod
            def read(size: int) -> bytes:
                self.assertEqual(size, SOAK.MAXIMUM_RESPONSE_BYTES + 1)
                raise IncompleteRead(b"partial")

        class Opener:
            @staticmethod
            def open(request: object, timeout: float) -> Response:
                self.assertEqual(timeout, 5.0)
                return Response()

        with patch.object(SOAK, "build_opener", return_value=Opener()):
            with self.assertRaisesRegex(SOAK.EvidenceError, "ended early after 7 bytes"):
                SOAK.fetch_json("http://private-device.local/api/station", 5.0)

    def test_summary_preserves_error_operation_and_rate(self) -> None:
        summary = SOAK.summarize(fixture_bundle(errors=6, occurred_ms=3_500_000))
        self.assertEqual(summary.uptime_ms, 3_600_000)
        self.assertEqual(summary.devices[0].last_io_operation, "write")
        self.assertEqual(SOAK.error_rate(summary.devices[0], summary.uptime_ms), 6.0)
        self.assertTrue(summary.weather_worker.available)
        self.assertEqual(summary.weather_worker.observed_core, 0)
        self.assertEqual(SOAK.stack_reserve_percent(summary.weather_worker), 50.0)

    def test_summary_distinguishes_unavailable_workers_from_missing_records(self) -> None:
        bundle = fixture_bundle()
        platform = bundle["payloads"]["platform"]
        assert isinstance(platform, dict)
        resources = platform["resources"]
        assert isinstance(resources, dict)
        resources["weather_worker"] = {"available": False}
        resources["station_loop"] = {"available": False}
        summary = SOAK.summarize(bundle)
        self.assertFalse(summary.station_task.available)
        self.assertFalse(summary.weather_worker.available)
        self.assertIsNone(SOAK.stack_reserve_percent(summary.weather_worker))
        del resources["weather_worker"]
        with self.assertRaisesRegex(SOAK.EvidenceError, "weather_worker"):
            SOAK.summarize(bundle)

    def test_error_evidence_requires_the_io_operation(self) -> None:
        bundle = fixture_bundle(errors=6, occurred_ms=3_500_000)
        overview = bundle["payloads"]["overview"]
        assert isinstance(overview, dict)
        devices = overview["devices"]
        assert isinstance(devices, list)
        last_error = devices[0]["last_acquisition_error"]
        assert isinstance(last_error, dict)
        del last_error["io_operation"]

        with self.assertRaisesRegex(SOAK.EvidenceError, "io_operation"):
            SOAK.summarize(bundle)

    def test_malformed_bundle_is_rejected(self) -> None:
        with self.assertRaisesRegex(SOAK.EvidenceError, "bundle.payloads"):
            SOAK.summarize({"kind": SOAK.BUNDLE_KIND, "captured_at_utc": "now"})

    def test_unavailable_device_rows_are_a_failed_sample(self) -> None:
        bundle = fixture_bundle()
        bundle["payloads"]["overview"]["devices"] = None
        with self.assertRaisesRegex(SOAK.EvidenceError, "overview.devices"):
            SOAK.summarize(bundle)

    def test_comparison_labels_independent_boot_lifetime_rates(self) -> None:
        before = SOAK.summarize(fixture_bundle(errors=6, occurred_ms=3_500_000))
        after_bundle = fixture_bundle(errors=1, occurred_ms=3_500_000)
        after_platform = after_bundle["payloads"]["platform"]
        assert isinstance(after_platform, dict)
        after_platform["uptime_ms"] = 7_200_000
        after = SOAK.summarize(after_bundle)
        output = io.StringIO()
        with redirect_stdout(output):
            SOAK.print_comparison(before, after)
        self.assertIn("independent boot-lifetime", output.getvalue())
        self.assertIn("6@6.000/h -> 1@0.500/h", output.getvalue())

    def test_uptime_regression_requires_target_restart_checkpoint(self) -> None:
        before = SOAK.summarize(fixture_bundle())
        after_bundle = fixture_bundle()
        after_platform = after_bundle["payloads"]["platform"]
        assert isinstance(after_platform, dict)
        after_platform["uptime_ms"] = 1_000
        after = SOAK.summarize(after_bundle)
        self.assertEqual(SOAK.checkpoint_reason(before, after, []), "target_restart")

    def test_monitor_writes_periodic_samples_and_change_checkpoints(self) -> None:
        clock = FakeClock()
        captures = [
            fixture_bundle(),
            fixture_bundle(errors=1, occurred_ms=900),
            fixture_bundle(errors=1, occurred_ms=900),
        ]

        def capture(base_url: str, timeout_seconds: float) -> dict[str, object]:
            self.assertEqual(base_url, "http://private-device.local")
            self.assertEqual(timeout_seconds, 5.0)
            bundle = copy.deepcopy(captures.pop(0))
            bundle["captured_at_utc"] = f"2026-08-30T12:00:0{2 - len(captures)}+00:00"
            return bundle

        with tempfile.TemporaryDirectory() as directory:
            output_path = Path(directory) / "run.jsonl"
            terminal = io.StringIO()
            with redirect_stdout(terminal):
                status = SOAK.monitor_run(
                    base_url="http://private-device.local",
                    output_path=output_path,
                    duration_seconds=2,
                    interval_seconds=1,
                    timeout_seconds=5.0,
                    force=False,
                    capture=capture,
                    clock=clock.monotonic,
                    sleep=clock.sleep,
                )
            self.assertEqual(status, 0)
            records = [json.loads(line) for line in output_path.read_text(encoding="utf-8").splitlines()]
            self.assertEqual(sum(record["record"] == "sample" for record in records), 3)
            sample = next(record for record in records if record["record"] == "sample")
            self.assertEqual(sample["resources"]["weather_worker"]["priority"], 4)
            self.assertEqual(
                [record["reason"] for record in records if record["record"] == "checkpoint"],
                ["start", "device_change", "end"],
            )
            self.assertNotIn("private-device.local", output_path.read_text(encoding="utf-8"))

    def test_monitor_continues_after_one_failed_sample(self) -> None:
        clock = FakeClock()
        captures: list[dict[str, object] | SOAK.EvidenceError] = [
            fixture_bundle(),
            SOAK.EvidenceError("station endpoint: response body ended early after 1792 bytes"),
            fixture_bundle(),
        ]

        def capture(base_url: str, timeout_seconds: float) -> dict[str, object]:
            self.assertEqual(base_url, "http://private-device.local")
            self.assertEqual(timeout_seconds, 5.0)
            value = captures.pop(0)
            if isinstance(value, SOAK.EvidenceError):
                raise value
            return copy.deepcopy(value)

        with tempfile.TemporaryDirectory() as directory:
            output_path = Path(directory) / "run.jsonl"
            terminal = io.StringIO()
            with redirect_stdout(terminal):
                status = SOAK.monitor_run(
                    base_url="http://private-device.local",
                    output_path=output_path,
                    duration_seconds=2,
                    interval_seconds=1,
                    timeout_seconds=5.0,
                    force=False,
                    capture=capture,
                    clock=clock.monotonic,
                    sleep=clock.sleep,
                )
            self.assertEqual(status, 0)
            records = [json.loads(line) for line in output_path.read_text(encoding="utf-8").splitlines()]
            self.assertEqual(sum(record["record"] == "sample" for record in records), 2)
            failures = [record for record in records if record["record"] == "sample_failed"]
            self.assertEqual(len(failures), 1)
            self.assertIn("ended early after 1792 bytes", failures[0]["failure"])
            completed = [record for record in records if record["record"] == "run_completed"]
            self.assertEqual(completed[0]["successes"], 2)
            self.assertEqual(completed[0]["failures"], 1)
            self.assertTrue(completed[0]["has_final_checkpoint"])

    def test_output_location_is_caller_owned_but_format_remains_bounded(self) -> None:
        output = Path("arbitrary/location/evidence.jsonl").resolve()
        self.assertEqual(SOAK.evidence_output_path(output, {".jsonl"}), output)
        with self.assertRaisesRegex(SOAK.EvidenceError, "must use one of these suffixes"):
            SOAK.evidence_output_path(output.with_suffix(".txt"), {".jsonl"})


if __name__ == "__main__":
    unittest.main()
