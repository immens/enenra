#!/usr/bin/env python3
"""Compare Enenra build snapshots and streaming monitor evidence on the host."""

from __future__ import annotations

import argparse
from collections import Counter, deque
from dataclasses import dataclass, field
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
SNAPSHOT = "enenra-build-v1"
APP_SLOT_BYTES = 4 * 1024 * 1024  # STORE-011 gives each OTA slot the same capacity.
TASKS = ("station_task", "web_task", "mqtt_worker", "weather_worker", "gui_task")
Json = dict[str, Any]


def number(value: Any) -> int:
    if type(value) is not int or value < 0:
        raise ValueError("expected a non-negative integer")
    return value


def digest(value: Any) -> str:
    if not isinstance(value, str) or not re.fullmatch("[0-9a-f]{64}", value):
        raise ValueError("invalid SHA-256 identity")
    return value


def linked_sizes(report: Json) -> tuple[dict[str, int], dict[str, int]]:
    """Aggregate IDF json2 attribution, keeping identically named archives additive."""
    totals: Counter[str] = Counter()
    archives: Counter[str] = Counter()
    for entry in report.values():
        archives[entry["abbrev_name"]] += number(entry["size"])
        for region, memory in entry["memory_types"].items():
            totals[region] += number(memory["size"])
            if region in ("DIRAM", "IRAM"):
                for section in memory["sections"].values():
                    name = section["abbrev_name"]
                    if name in (".bss", ".data", ".noinit"):
                        totals["internal " + name] += number(section["size"])
    if not totals["Flash Code"] or not totals["DIRAM"]:
        raise ValueError("missing ESP32-S3 linked sizes")
    return dict(totals), dict(archives)


def snapshot(output: Path) -> None:
    """Refresh the ordinary build and save portable counters without local paths."""
    if output.suffix != ".json" or output.exists():
        raise ValueError("choose a new .json snapshot path")
    build = ROOT / "firmware/build"
    with tempfile.TemporaryDirectory() as directory:
        report = Path(directory) / "components.json"
        # Run build explicitly. IDF size actions alone can tolerate a failed build.
        command = [ROOT / "tools/idf.sh", "--verbose", "-B", build, "build", "size-components",
                   "--format", "json2", "--output-file", report]
        started = time.monotonic()
        with tempfile.NamedTemporaryFile(prefix="enenra-snapshot-", delete=False) as log:
            result = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT)
        elapsed = round((time.monotonic() - started) * 1000)
        log_path = Path(log.name)
        if result.returncode:
            with log_path.open(encoding="utf-8", errors="replace") as lines:
                for line in deque(lines, maxlen=20):
                    print(line.rstrip()[:400], file=sys.stderr)
            print(f"Build failed. Complete log: {log_path}", file=sys.stderr)
            result.check_returncode()
        with log_path.open("rb") as lines:
            warnings = sum(b"warning:" in line.lower() for line in lines)
        log_path.unlink()
        totals, archives = linked_sizes(json.loads(report.read_bytes()))
    image = (build / "enenra.bin").read_bytes()
    elf = hashlib.sha256((build / "enenra.elf").read_bytes()).digest()
    if elf not in image[:256]:
        raise ValueError("image and ELF identities differ")
    profile = hashlib.sha256()
    for name in ("config/sdkconfig.json", "toolchain/cflags", "toolchain/cxxflags", "toolchain/ldflags"):
        profile.update((build / name).read_bytes().replace(bytes(build), b"<build>") + b"\0")
    metrics = {"image": len(image), **totals}
    if "libweb_status.a" in archives:
        source = (ROOT / "build-web-assets/web_assets.cpp").read_text(encoding="utf-8")
        sizes = re.findall(r"std::array<std::uint8_t, (\d+)> kAsset\d+\{", source)
        if not sizes:
            raise ValueError("missing generated Web asset sizes")
        metrics["Web gzip"] = sum(map(int, sizes))
    record = {"kind": SNAPSHOT, "elf": elf.hex(), "profile": profile.hexdigest(),
              "host": {"build + size ms": elapsed, "warning lines": warnings},
              "bytes": metrics, "archives": archives}
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("x", encoding="utf-8") as stream:
        print(json.dumps(record, sort_keys=True, indent=2), file=stream)
    print(f"Saved {output}  image={len(image)} B  ELF={elf.hex()}")


@dataclass
class Run:
    build: str = ""
    elf: str | None = None
    samples: int = 0
    failed: int = 0
    skipped: int | None = None
    duration: int = 0
    interval: int = 0
    elapsed: int | None = None
    ended: bool = False
    complete: bool = False
    truncated: bool = False
    restarts: int = 0
    uptime: int | None = None
    reset: str | None = None
    previous: dict[str, int] | None = None
    errors: int = 0
    observed_ms: int = 0
    counter_gaps: int = 0
    changes: int = 0
    transitions: int = 0
    unavailable: set[str] = field(default_factory=set)
    mqtt_samples: int = 0
    mqtt_usable: int = 0
    last_elapsed: int | None = None
    metrics: dict[str, int] = field(default_factory=dict)
    coverage: Counter[str] = field(default_factory=Counter)

    def observe(self, key: str, value: Any, *, peak: bool = False) -> None:
        if value is not None:
            value = number(value)
            self.metrics[key] = (max if peak else min)(value, self.metrics.get(key, value))
            self.coverage[key] += 1

    def memory(self, name: str, free: Any, total: Any) -> None:
        self.observe(name + " min B", free)
        if free is None or total is None or number(total) == 0:
            return
        if free > total:
            raise ValueError(f"{name} free exceeds total")
        self.observe(name + " total B", total)

    def sample(self, row: Json) -> None:
        build = row["build"]
        elf = digest(row["app_elf_sha256"]) if "app_elf_sha256" in row else None
        if not isinstance(build, str) or not build or (self.samples and (build, elf) != (self.build, self.elf)):
            raise ValueError("missing or mixed firmware identity")
        self.build, self.elf = build, elf
        self.samples += 1
        uptime = number(row["uptime_ms"])
        if self.uptime is not None:
            if uptime < self.uptime:
                self.restarts += 1
                self.previous = None
                self.unavailable.clear()
            else:
                self.observed_ms += uptime - self.uptime
        self.uptime = uptime
        self.reset = row.get("reset_reason")
        if isinstance(row.get("mqtt_usable"), bool):
            self.mqtt_samples += 1
            self.mqtt_usable += row["mqtt_usable"]
        if "elapsed_ms" in row:
            elapsed = number(row["elapsed_ms"])
            if self.last_elapsed is not None:
                self.observe("max sample gap ms", elapsed - self.last_elapsed, peak=True)
            self.last_elapsed = elapsed

        devices = {d["instance"]: number(d["acquisition_error_count"]) for d in row["devices"]}
        if len(devices) != len(row["devices"]):
            raise ValueError("duplicate device")
        unavailable = {d["instance"] for d in row["devices"] if d["state"] != "operational"}
        self.transitions += len((self.unavailable & devices.keys()) - unavailable)
        self.unavailable = unavailable
        if self.previous is not None:
            self.changes += devices.keys() != self.previous.keys()
            for key in devices.keys() & self.previous.keys():
                delta = devices[key] - self.previous[key]
                self.counter_gaps += delta < 0
                self.errors += max(0, delta)
        self.previous = devices

        resources = row["resources"]
        for endpoint in ("station", "overview", "platform", "driver_inputs", "events"):
            self.observe(endpoint + " fetch max us", row.get("fetch_us", {}).get(endpoint), peak=True)
        heap = resources.get("internal_heap_free_bytes")
        if heap is not None:
            self.metrics.setdefault("first heap B", number(heap))
            self.metrics["last heap B"] = number(heap)
        total = resources.get("internal_heap_total_bytes")
        self.memory("sampled heap", heap, total)
        self.observe("SDK heap min B", resources.get("internal_heap_minimum_free_bytes"))
        self.observe("largest block min B", resources.get("internal_heap_largest_free_block_bytes"))
        self.observe("loop max us", resources.get("station_loop_wall_max_us"), peak=True)
        self.observe("late max ms", resources.get("station_loop_late_max_ms"), peak=True)
        for task in TASKS:
            stack = resources.get(task, {})
            if stack.get("available") is True:
                self.memory(task, stack["minimum_free_stack_bytes"], stack["total_stack_bytes"])

    def consume(self, row: Json) -> None:
        kind = row["record"]
        if self.complete or (self.ended and kind != "run_completed"):
            raise ValueError("records after end of run")
        if not self.duration:
            if kind != "run_started" or row["kind"] != "enenra-soak-evidence":
                raise ValueError("missing monitor header")
            self.duration = number(row["duration_seconds"])
            self.interval = number(row["interval_seconds"])
            if not 0 < self.interval <= self.duration:
                raise ValueError("invalid monitor timing")
        elif kind == "sample":
            self.sample(row)
        elif kind == "sample_failed":
            self.failed += 1
        elif kind == "checkpoint":
            if not self.samples or not isinstance(row["bundle"], dict):
                raise ValueError("unexpected checkpoint")
            self.ended = row["reason"] == "end"
        elif kind == "run_completed":
            for key, actual in (("attempts", self.samples + self.failed), ("successes", self.samples),
                                ("failures", self.failed)):
                if number(row[key]) != actual:
                    raise ValueError(f"inconsistent {key}")
            if row["has_final_checkpoint"] is not self.ended:
                raise ValueError("inconsistent final checkpoint")
            self.skipped = number(row["skipped_intervals"])
            if "elapsed_ms" in row:
                self.elapsed = number(row["elapsed_ms"])
                if self.elapsed < (self.last_elapsed or 0) or (self.ended and self.elapsed < self.duration * 1000):
                    raise ValueError("inconsistent elapsed time")
            self.complete = True
        else:
            raise ValueError("unexpected monitor record")


def read_run(path: Path) -> Run:
    """Keep only the previous device counters and aggregate measurements."""
    run = Run()
    with path.open("rb") as stream:
        for index, line in enumerate(stream, 1):
            try:
                row = json.loads(line.decode("utf-8"))
            except ValueError:
                if not line.endswith(b"\n") and not run.complete:
                    run.truncated = True
                    break
                raise ValueError(f"{path} line {index}: malformed JSON") from None
            try:
                run.consume(row)
            except (KeyError, TypeError, AttributeError, ValueError) as error:
                raise ValueError(f"{path} line {index}: invalid record ({error})") from None
    if not run.duration:
        raise ValueError("no monitor header")
    return run


def rows(data: list[dict[str, int]], keys: list[str]) -> None:
    for key in keys:
        values = [entry[key] if isinstance(entry, Counter) else entry.get(key) for entry in data]
        cells = "".join(f"{value if value is not None else 'n/a':>12}" for value in values)
        if len(values) == 2 and None not in values:
            cells += f"{values[1] - values[0]:+12}"
        print(f"  {key:<28}{cells}")


def show_builds(builds: list[Json]) -> None:
    for index, build in enumerate(builds, 1):
        if build["kind"] != SNAPSHOT:
            raise ValueError("expected an Enenra build snapshot")
        digest(build["profile"])
        for table in (build["bytes"], build["archives"], build["host"]):
            for value in table.values():
                number(value)
        remaining = APP_SLOT_BYTES - build["bytes"]["image"]
        status = "fits both" if remaining >= 0 else "exceeds"
        print(f"Build {index} ELF={digest(build['elf'])}  NFR-008 {status} 4 MiB OTA slots,"
              f" remaining per slot={remaining:+} B")
    if len(builds) == 2 and builds[0]["profile"] != builds[1]["profile"]:
        print("WARNING: configuration or flags differ. Deltas include profile changes.")
    print("Image, generated Web assets and IDF linked attribution (overlapping, bytes)")
    sizes = [build["bytes"] for build in builds]
    rows(sizes, sorted(set().union(*sizes)))
    print("Incremental host invocation (cache dependent)")
    rows([build["host"] for build in builds], ["build + size ms", "warning lines"])
    if len(builds) == 2:
        before, after = (Counter(build["archives"]) for build in builds)
        changed = [key for key in sorted(before.keys() | after.keys()) if before[key] != after[key]]
        if changed:
            print("Largest linked archive changes (all regions, bytes)")
            changed.sort(key=lambda key: abs(after[key] - before[key]), reverse=True)
            rows([before, after], changed[:8])


def show_runs(runs: list[Run]) -> None:
    for index, run in enumerate(runs, 1):
        issues = []
        if not (run.complete and run.ended and run.samples >= 2):
            issues.append("incomplete")
        if run.truncated:
            issues.append("truncated tail")
        if run.failed or run.skipped:
            issues.append("sampling gaps")
        if run.restarts:
            issues.append("uptime decreased")
        if run.changes or run.counter_gaps:
            issues.append("device or counter discontinuity")
        print(f"Run {index} {run.build or 'unknown'}  {' / '.join(issues) or 'finished'}")
        print(f"  planned={run.duration}s interval={run.interval}s elapsed_ms={run.elapsed if run.elapsed is not None else 'n/a'}"
              f" samples={run.samples} failed={run.failed} skipped={run.skipped if run.complete else 'n/a'}")
        print(f"  uptime_drops={run.restarts} last_uptime_ms={run.uptime if run.samples else 'n/a'}"
              f" last_reset={run.reset or 'n/a'}")
        if run.samples:
            rate = "n/a"
            if run.observed_ms and run.previous and not (run.restarts or run.counter_gaps or run.changes):
                rate = f"{run.errors * 3_600_000 / run.observed_ms:.3f}"
            print(f"  inventory_changes={run.changes} counter_drops={run.counter_gaps}"
                  f" observed_error_increments={run.errors if run.samples > run.restarts + 1 else 'n/a'}"
                  f" errors_per_hour={rate}")
            print(f"  returns_to_operational={run.transitions} last_nonoperational={len(run.unavailable)}")
            mqtt = f"{run.mqtt_usable}/{run.mqtt_samples}" if run.mqtt_samples else "n/a"
            print(f"  MQTT usable samples (when reported and enabled)={mqtt}")
        required = [name + " total B" for name in ("sampled heap", *TASKS)] + ["largest block min B"]
        partial = [f"{key}={run.coverage[key]}/{run.samples}" for key in required
                   if not run.samples or run.coverage[key] != run.samples]
        if partial:
            print("  NFR-009 missing measurements: " + ", ".join(partial))
    if len(runs) == 2:
        print("Check workload, duration, uptime and sampling before interpreting runtime deltas.")
    print("Minimum free and configured bytes (SDK low and stack minima can predate capture)")
    data = [run.metrics for run in runs]
    keys = [name + suffix for name in ("sampled heap", *TASKS) for suffix in (" min B", " total B")]
    rows(data, keys + ["first heap B", "last heap B", "SDK heap min B", "largest block min B",
                       "loop max us", "late max ms", "max sample gap ms"])
    fetches = sorted(key for key in set().union(*data) if key.endswith(" fetch max us"))
    if fetches:
        print("Successful diagnostic fetches including transfer and decoding")
        rows(data, fetches)
    print("TEST-020 / NFR-011 / NFR-016 remain open. Verify workload, resets, trends, recovery,"
          " failures and final accepted inventory separately.")


def report(paths: list[Path], logs: list[Path]) -> None:
    if len(paths) > 2:
        raise ValueError("provide one file or a before/after pair")
    builds = []
    if all(path.suffix in (".jsonl", ".ndjson") for path in paths):
        if logs:
            raise ValueError("use --runs only with build snapshots")
        logs = paths
    else:
        builds = [json.loads(path.read_bytes()) for path in paths]
        if logs and len(logs) != len(builds):
            raise ValueError("supply one monitor log per build")
    runs = [read_run(path) for path in logs]
    for build, run in zip(builds, runs):
        if run.elf != digest(build["elf"]):
            raise ValueError("missing or mismatched full monitor ELF identity")
    if len(paths) == 2:
        print("Columns: before, after, change (after minus before)")
    if builds:
        show_builds(builds)
    if runs:
        show_runs(runs)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="action", required=True)
    capture = actions.add_parser("snapshot", help="build the ordinary image and record its resource sizes")
    capture.add_argument("output", type=Path)
    analyze = actions.add_parser("report", help="inspect or compare snapshots (.json) or monitor logs (.jsonl)")
    analyze.add_argument("files", nargs="+", type=Path, metavar="FILE")
    analyze.add_argument("--runs", nargs="+", type=Path, default=[], help="matching monitor logs in build order")
    args = parser.parse_args()
    try:
        if args.action == "snapshot":
            snapshot(args.output)
        else:
            report(args.files, args.runs)
    except subprocess.CalledProcessError as error:
        return error.returncode
    except (OSError, ValueError, TypeError, KeyError, AttributeError) as error:
        print(f"Evidence analysis failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
