#!/usr/bin/env python3
"""Capture and compare bounded Enenra soak-test diagnostics."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from datetime import datetime, timezone
from http.client import IncompleteRead, RemoteDisconnected
import json
import os
from pathlib import Path
import re
import sys
import tempfile
import time
from typing import Any, Callable, TextIO
from urllib.error import HTTPError, URLError
from urllib.parse import urljoin, urlsplit
from urllib.request import HTTPRedirectHandler, Request, build_opener


BUNDLE_KIND = "enenra-soak-evidence"
MAXIMUM_RESPONSE_BYTES = 1024 * 1024
ENDPOINTS = {
    "station": "/api/station",
    "overview": "/api/diagnostics/overview",
    "platform": "/api/diagnostics/platform",
    "driver_inputs": "/api/diagnostics/driver-inputs",
    "events": "/api/diagnostics/events",
}
DURATION_PATTERN = re.compile(r"^([1-9][0-9]*)([smh])$")

JsonObject = dict[str, Any]
Fetcher = Callable[[str, float], JsonObject]
Capture = Callable[[str, float], JsonObject]
MonotonicClock = Callable[[], float]
Sleeper = Callable[[float], None]


class EvidenceError(RuntimeError):
    """Report one bounded capture or bundle-validation failure."""


class RejectRedirects(HTTPRedirectHandler):
    """Keep a capture on the explicitly selected target."""

    def redirect_request(
        self,
        request: Request,
        file_pointer: Any,
        code: int,
        message: str,
        headers: Any,
        new_url: str,
    ) -> None:
        del request, file_pointer, code, message, headers, new_url
        return None


@dataclass(frozen=True)
class DeviceEvidence:
    """One device's boot-lifetime acquisition evidence."""

    instance: str
    model: str
    state: str
    acquisition_errors: int
    consecutive_errors: int
    last_status: str
    last_context: str
    last_io_operation: str
    last_detail: int
    last_occurred_ms: int | None


@dataclass(frozen=True)
class RecurringTaskEvidence:
    """One optional recurring task's bounded resource and placement evidence."""

    available: bool
    total_stack_bytes: int | None = None
    minimum_free_stack_bytes: int | None = None
    affinity_core: int | None = None
    observed_core: int | None = None
    priority: int | None = None


@dataclass(frozen=True)
class EvidenceSummary:
    """The small comparison projection derived from a complete bundle."""

    captured_at_utc: str
    uptime_ms: int
    build_identity: str
    compiled_at: str
    station_state: str
    devices: tuple[DeviceEvidence, ...]
    input_count: int
    non_active_input_count: int
    retained_event_count: int
    event_capacity: int
    overwritten_event_count: int
    warning_event_count: int
    error_event_count: int
    recovery_event_count: int
    internal_heap_minimum_free_bytes: int | None
    station_loop_wall_max_us: int | None
    station_loop_late_max_ms: int | None
    weather_worker: RecurringTaskEvidence
    gui_task: RecurringTaskEvidence
    app_elf_sha256: str
    reset_reason: str | None
    internal_heap_total_bytes: int | None
    internal_heap_free_bytes: int | None
    internal_heap_largest_free_block_bytes: int | None
    mqtt_worker: RecurringTaskEvidence
    station_task: RecurringTaskEvidence
    web_task: RecurringTaskEvidence


def parse_arguments(arguments: list[str] | None = None) -> argparse.Namespace:
    """Parse one explicit capture, summary, or comparison action."""
    parser = argparse.ArgumentParser(
        description=(
            "Capture complete bounded diagnostic JSON and print a compact soak-test summary."
        )
    )
    subcommands = parser.add_subparsers(dest="command", required=True)

    capture = subcommands.add_parser("capture", help="fetch one complete evidence bundle")
    capture.add_argument("--base-url", required=True, help="target root, for example http://device.local")
    capture.add_argument("--output", required=True, type=Path, help="bundle output path")
    capture.add_argument("--timeout", type=float, default=5.0, help="per-request timeout in seconds")
    capture.add_argument("--force", action="store_true", help="replace an existing explicit output file")

    monitor = subcommands.add_parser(
        "monitor", help="sample for a bounded duration and preserve change checkpoints"
    )
    monitor.add_argument("--base-url", required=True, help="target root, for example http://device.local")
    monitor.add_argument("--output", required=True, type=Path, help="JSON-lines output path")
    monitor.add_argument("--duration", required=True, type=parse_duration, help="run duration, such as 30m or 24h")
    monitor.add_argument(
        "--interval", type=parse_duration, default=60, help="sampling interval, such as 30s or 1m (default: 1m)"
    )
    monitor.add_argument("--timeout", type=float, default=5.0, help="per-request timeout in seconds")
    monitor.add_argument("--force", action="store_true", help="replace an existing explicit output file")

    summary = subcommands.add_parser("summary", help="print one existing bundle summary")
    summary.add_argument("bundle", type=Path)

    compare = subcommands.add_parser(
        "compare", help="compare independent boot-lifetime evidence from two bundles"
    )
    compare.add_argument("before", type=Path)
    compare.add_argument("after", type=Path)
    return parser.parse_args(arguments)


def parse_duration(value: str) -> int:
    """Parse one explicit whole-second, minute, or hour duration."""
    match = DURATION_PATTERN.fullmatch(value)
    if match is None:
        raise argparse.ArgumentTypeError("duration must use a positive integer followed by s, m, or h")
    magnitude = int(match.group(1))
    multiplier = {"s": 1, "m": 60, "h": 3600}[match.group(2)]
    return magnitude * multiplier


def require_object(value: Any, context: str) -> JsonObject:
    """Return a JSON object or reject the malformed contract."""
    if not isinstance(value, dict):
        raise EvidenceError(f"{context} must be a JSON object")
    return value


def require_list(value: Any, context: str) -> list[Any]:
    """Return a JSON array or reject the malformed contract."""
    if not isinstance(value, list):
        raise EvidenceError(f"{context} must be a JSON array")
    return value


def require_string(value: Any, context: str) -> str:
    """Return a JSON string or reject the malformed contract."""
    if not isinstance(value, str):
        raise EvidenceError(f"{context} must be a JSON string")
    return value


def require_integer(value: Any, context: str) -> int:
    """Return a non-negative JSON integer or reject the malformed contract."""
    if isinstance(value, bool) or not isinstance(value, int) or value < 0:
        raise EvidenceError(f"{context} must be a non-negative JSON integer")
    return value


def require_signed_integer(value: Any, context: str) -> int:
    """Return a signed JSON integer or reject booleans and non-integers."""
    if isinstance(value, bool) or not isinstance(value, int):
        raise EvidenceError(f"{context} must be a JSON integer")
    return value


def optional_integer(value: Any, context: str) -> int | None:
    """Return a nullable non-negative JSON integer."""
    if value is None:
        return None
    return require_integer(value, context)


def parse_recurring_task(value: Any, context: str) -> RecurringTaskEvidence:
    """Parse one optional recurring-task record, including pre-contract evidence."""
    if value is None:
        return RecurringTaskEvidence(available=False)
    task = require_object(value, context)
    available = task.get("available")
    if not isinstance(available, bool):
        raise EvidenceError(f"{context}.available must be a JSON boolean")
    if not available:
        return RecurringTaskEvidence(available=False)
    stack = require_object(task.get("task_stack"), f"{context}.task_stack")
    execution = require_object(task.get("task_execution"), f"{context}.task_execution")
    return RecurringTaskEvidence(
        available=True,
        total_stack_bytes=require_integer(stack.get("total_bytes"), f"{context}.task_stack.total_bytes"),
        minimum_free_stack_bytes=require_integer(
            stack.get("minimum_free_bytes"), f"{context}.task_stack.minimum_free_bytes"
        ),
        affinity_core=require_signed_integer(
            execution.get("affinity_core"), f"{context}.task_execution.affinity_core"
        ),
        observed_core=require_integer(
            execution.get("observed_core"), f"{context}.task_execution.observed_core"
        ),
        priority=require_integer(execution.get("priority"), f"{context}.task_execution.priority"),
    )


def validate_base_url(base_url: str) -> str:
    """Accept only one explicit HTTP target root without credentials or routing suffixes."""
    parsed = urlsplit(base_url)
    if parsed.scheme not in {"http", "https"} or not parsed.hostname:
        raise EvidenceError("base URL must be an absolute HTTP(S) target root")
    if parsed.username is not None or parsed.password is not None:
        raise EvidenceError("base URL must not contain credentials")
    if parsed.query or parsed.fragment or parsed.path not in {"", "/"}:
        raise EvidenceError("base URL must not contain a path, query, or fragment")
    return base_url.rstrip("/") + "/"


def fetch_json(url: str, timeout_seconds: float) -> JsonObject:
    """Fetch one bounded, non-redirected JSON object."""
    request = Request(
        url,
        headers={"Accept": "application/json", "User-Agent": "Enenra-soak-evidence"},
    )
    opener = build_opener(RejectRedirects())
    try:
        with opener.open(request, timeout=timeout_seconds) as response:
            content_type = response.headers.get_content_type()
            if content_type != "application/json":
                raise EvidenceError(f"request returned content type {content_type!r}")
            body = response.read(MAXIMUM_RESPONSE_BYTES + 1)
    except HTTPError as error:
        raise EvidenceError(f"request returned HTTP {error.code}") from error
    except URLError as error:
        reason_type = type(error.reason).__name__
        reason_code = getattr(error.reason, "errno", None)
        detail = reason_type if reason_code is None else f"{reason_type} errno={reason_code}"
        raise EvidenceError(f"request failed: {detail}") from error
    except TimeoutError as error:
        raise EvidenceError("request timed out") from error
    except IncompleteRead as error:
        raise EvidenceError(
            f"response body ended early after {len(error.partial)} bytes"
        ) from error
    except (RemoteDisconnected, ConnectionError) as error:
        raise EvidenceError(f"response connection ended: {type(error).__name__}") from error

    if len(body) > MAXIMUM_RESPONSE_BYTES:
        raise EvidenceError(f"response exceeded the {MAXIMUM_RESPONSE_BYTES}-byte capture limit")
    try:
        payload = json.loads(body.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise EvidenceError("response was not valid UTF-8 JSON") from error
    return require_object(payload, "response")


def capture_bundle(base_url: str, timeout_seconds: float, fetcher: Fetcher = fetch_json) -> JsonObject:
    """Capture the complete selected endpoint payloads without retaining target identity."""
    if not 0.1 <= timeout_seconds <= 60.0:
        raise EvidenceError("timeout must be between 0.1 and 60 seconds")
    root = validate_base_url(base_url)
    payloads: dict[str, JsonObject] = {}
    timings: dict[str, int] = {}
    for name, path in ENDPOINTS.items():
        try:
            started = time.monotonic_ns()
            payloads[name] = fetcher(urljoin(root, path.lstrip("/")), timeout_seconds)
            timings[name] = (time.monotonic_ns() - started) // 1000
        except EvidenceError as error:
            raise EvidenceError(f"{name} endpoint: {error}") from error
    return {
        "kind": BUNDLE_KIND,
        "captured_at_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
        "payloads": payloads,
        "fetch_us": timings,
    }


def write_bundle(bundle: JsonObject, output: Path, force: bool) -> None:
    """Write one complete bundle atomically to the caller-selected path."""
    output = evidence_output_path(output, {".json"})
    output.parent.mkdir(parents=True, exist_ok=True)
    if output.exists() and not force:
        raise EvidenceError(f"output already exists: {output}")

    temporary_path: Path | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            dir=output.parent,
            prefix=f".{output.name}.",
            suffix=".tmp",
            delete=False,
        ) as temporary:
            temporary_path = Path(temporary.name)
            json.dump(bundle, temporary, ensure_ascii=False, indent=2, sort_keys=True)
            temporary.write("\n")
            temporary.flush()
            os.fsync(temporary.fileno())
        if output.exists() and not force:
            raise EvidenceError(f"output already exists: {output}")
        os.replace(temporary_path, output)
        temporary_path = None
    finally:
        if temporary_path is not None:
            temporary_path.unlink(missing_ok=True)


def load_bundle(path: Path) -> JsonObject:
    """Load one complete evidence bundle."""
    try:
        with path.open(encoding="utf-8") as bundle_file:
            bundle = json.load(bundle_file)
    except OSError as error:
        raise EvidenceError(f"cannot read {path}: {error.strerror}") from error
    except json.JSONDecodeError as error:
        raise EvidenceError(f"{path} is not valid JSON: line {error.lineno}, column {error.colno}") from error
    return require_object(bundle, str(path))


def payload(bundle: JsonObject, name: str) -> JsonObject:
    """Return one required endpoint payload from a validated bundle shell."""
    if bundle.get("kind") != BUNDLE_KIND:
        raise EvidenceError(f"bundle kind must be {BUNDLE_KIND!r}")
    payloads = require_object(bundle.get("payloads"), "bundle.payloads")
    return require_object(payloads.get(name), f"bundle.payloads.{name}")


def parse_device(value: Any, index: int) -> DeviceEvidence:
    """Extract one device's durable soak comparison fields."""
    device = require_object(value, f"station.devices[{index}]")
    last_acquisition = device.get("last_acquisition_error")
    if last_acquisition is None:
        last_status = "none"
        last_context = "none"
        last_io_operation = "none"
        last_detail = 0
        last_occurred_ms = None
    else:
        last = require_object(last_acquisition, f"station.devices[{index}].last_acquisition_error")
        last_status = require_string(last.get("status"), "last acquisition status")
        last_context = require_string(last.get("context"), "last acquisition context")
        operation = last.get("io_operation")
        last_io_operation = (
            "unavailable"
            if operation is None
            else require_string(operation, "last acquisition I/O operation")
        )
        last_detail = require_integer(last.get("detail"), "last acquisition detail")
        last_occurred_ms = require_integer(last.get("occurred_ms"), "last acquisition time")
    return DeviceEvidence(
        instance=require_string(device.get("instance"), f"station.devices[{index}].instance"),
        model=require_string(device.get("model"), f"station.devices[{index}].model"),
        state=require_string(device.get("state"), f"station.devices[{index}].state"),
        acquisition_errors=require_integer(
            device.get("acquisition_error_count"),
            f"station.devices[{index}].acquisition_error_count",
        ),
        consecutive_errors=require_integer(
            device.get("consecutive_errors"), f"station.devices[{index}].consecutive_errors"
        ),
        last_status=last_status,
        last_context=last_context,
        last_io_operation=last_io_operation,
        last_detail=last_detail,
        last_occurred_ms=last_occurred_ms,
    )


def stack_only(value: Any, context: str) -> RecurringTaskEvidence:
    """Read the station and HTTP stack records, including older captures without them."""
    if value is None:
        return RecurringTaskEvidence(available=False)
    stack = require_object(value, context)
    if stack.get("available", True) is not True:
        return RecurringTaskEvidence(available=False)
    return RecurringTaskEvidence(
        available=True,
        total_stack_bytes=require_integer(stack.get("total_bytes"), context),
        minimum_free_stack_bytes=require_integer(stack.get("minimum_free_bytes"), context),
    )


def summarize(bundle: JsonObject) -> EvidenceSummary:
    """Derive a bounded comparison summary from all captured contracts."""
    captured_at_utc = require_string(bundle.get("captured_at_utc"), "bundle.captured_at_utc")
    station = payload(bundle, "station")
    platform = payload(bundle, "platform")
    driver_inputs = payload(bundle, "driver_inputs")
    events = payload(bundle, "events")
    devices_payload = (
        station if "devices" in station else payload(bundle, "overview")
    )

    build = require_object(platform.get("build"), "platform.build")
    build_hash = require_string(build.get("app_elf_sha256"), "platform.build.app_elf_sha256")
    build_identity = f"{require_string(build.get('version'), 'platform.build.version')} {build_hash[:12]}"
    compiled_at = (
        f"{require_string(build.get('compiled_date'), 'platform.build.compiled_date')} "
        f"{require_string(build.get('compiled_time'), 'platform.build.compiled_time')}"
    )

    devices = tuple(
        sorted(
            (
                parse_device(value, index)
                for index, value in enumerate(
                    require_list(devices_payload.get("devices"), "diagnostic devices")
                )
            ),
            key=lambda device: (device.model, device.instance),
        )
    )

    inputs = require_list(driver_inputs.get("inputs"), "driver_inputs.inputs")
    non_active_inputs = sum(
        require_string(require_object(value, f"driver_inputs.inputs[{index}]").get("state"), "driver input state")
        != "active"
        for index, value in enumerate(inputs)
    )

    event_values = require_list(events.get("events"), "events.events")
    warning_events = 0
    error_events = 0
    recovery_events = 0
    for index, value in enumerate(event_values):
        event = require_object(value, f"events.events[{index}]")
        severity = require_string(event.get("severity"), f"events.events[{index}].severity")
        category = require_string(event.get("category"), f"events.events[{index}].category")
        warning_events += severity == "warning"
        error_events += severity == "error"
        recovery_events += category == "recovery"

    resources = require_object(platform.get("resources"), "platform.resources")
    heap = require_object(resources.get("internal_heap"), "platform.resources.internal_heap")
    loop = require_object(resources.get("station_loop"), "platform.resources.station_loop")
    loop_available = loop.get("available") is True
    hardware = require_object(platform.get("platform", {}), "platform.platform")
    reset = require_object(hardware.get("reset", {}), "platform.reset")
    weather_worker = parse_recurring_task(
        resources.get("weather_worker"), "platform.resources.weather_worker"
    )

    return EvidenceSummary(
        captured_at_utc=captured_at_utc,
        uptime_ms=require_integer(platform.get("uptime_ms"), "platform.uptime_ms"),
        build_identity=build_identity,
        compiled_at=compiled_at,
        station_state=require_string(station.get("state"), "station.state"),
        devices=devices,
        input_count=len(inputs),
        non_active_input_count=non_active_inputs,
        retained_event_count=require_integer(events.get("count"), "events.count"),
        event_capacity=require_integer(events.get("capacity"), "events.capacity"),
        overwritten_event_count=require_integer(events.get("overwritten"), "events.overwritten"),
        warning_event_count=warning_events,
        error_event_count=error_events,
        recovery_event_count=recovery_events,
        internal_heap_minimum_free_bytes=optional_integer(
            heap.get("minimum_free_bytes"), "platform.resources.internal_heap.minimum_free_bytes"
        ),
        station_loop_wall_max_us=(
            require_integer(loop.get("cycle_wall_max_us"), "station loop cycle_wall_max_us")
            if loop_available
            else None
        ),
        station_loop_late_max_ms=(
            require_integer(loop.get("scheduler_late_max_ms"), "station loop scheduler_late_max_ms")
            if loop_available
            else None
        ),
        weather_worker=weather_worker,
        gui_task=parse_recurring_task(resources.get("gui_task"), "platform.resources.gui_task"),
        app_elf_sha256=build_hash,
        reset_reason=require_string(reset["reason"], "reset.reason") if "reason" in reset else None,
        internal_heap_total_bytes=optional_integer(heap.get("total_bytes"), "internal_heap.total_bytes"),
        internal_heap_free_bytes=optional_integer(heap.get("free_bytes"), "internal_heap.free_bytes"),
        internal_heap_largest_free_block_bytes=optional_integer(
            heap.get("largest_free_block_bytes"), "internal_heap.largest_free_block_bytes"
        ),
        mqtt_worker=parse_recurring_task(resources.get("mqtt_worker"), "platform.resources.mqtt_worker"),
        station_task=stack_only(loop.get("station_task_stack") if loop_available else None, "station_task_stack"),
        web_task=stack_only(resources.get("web_task_stack"), "web_task_stack"),
    )


def hours(milliseconds: int) -> float:
    """Convert monotonic milliseconds to fractional hours."""
    return milliseconds / 3_600_000.0


def error_rate(device: DeviceEvidence, uptime_ms: int) -> float | None:
    """Calculate one honest boot-lifetime acquisition-error rate."""
    if uptime_ms == 0:
        return None
    return device.acquisition_errors / hours(uptime_ms)


def formatted_rate(rate: float | None) -> str:
    """Format one compact hourly rate without inventing evidence at zero uptime."""
    return "n/a" if rate is None else f"{rate:.3f}/h"


def optional_number(value: int | None, suffix: str) -> str:
    """Format one nullable integer evidence field."""
    return "n/a" if value is None else f"{value}{suffix}"


def stack_reserve_percent(task: RecurringTaskEvidence) -> float | None:
    """Calculate stack reserve without inventing evidence for unavailable or zero-sized tasks."""
    if (
        not task.available
        or task.total_stack_bytes is None
        or task.minimum_free_stack_bytes is None
        or task.total_stack_bytes == 0
    ):
        return None
    return task.minimum_free_stack_bytes * 100.0 / task.total_stack_bytes


def recurring_task_record(task: RecurringTaskEvidence) -> JsonObject:
    """Encode one compact recurring-task sample."""
    if not task.available:
        return {"available": False}
    return {
        "available": True,
        "total_stack_bytes": task.total_stack_bytes,
        "minimum_free_stack_bytes": task.minimum_free_stack_bytes,
        "affinity_core": task.affinity_core,
        "observed_core": task.observed_core,
        "priority": task.priority,
    }


def print_summary(summary: EvidenceSummary) -> None:
    """Print bounded soak evidence suitable for a terminal or model context."""
    total_errors = sum(device.acquisition_errors for device in summary.devices)
    print(
        f"Soak evidence: captured={summary.captured_at_utc} build={summary.build_identity} "
        f"compiled={summary.compiled_at}"
    )
    print(
        f"  uptime={hours(summary.uptime_ms):.3f}h station={summary.station_state} "
        f"devices={len(summary.devices)} acquisition_errors={total_errors}"
    )
    for device in summary.devices:
        print(
            f"  {device.model:<8} {device.instance} state={device.state} "
            f"errors={device.acquisition_errors} rate={formatted_rate(error_rate(device, summary.uptime_ms))} "
            f"consecutive={device.consecutive_errors} "
            f"last={device.last_status}/{device.last_context}/{device.last_io_operation}"
            f"/0x{device.last_detail:08X}"
        )
    print(
        f"  driver_inputs={summary.input_count} non_active={summary.non_active_input_count} "
        f"events={summary.retained_event_count}/{summary.event_capacity} "
        f"overwritten={summary.overwritten_event_count} warning={summary.warning_event_count} "
        f"error={summary.error_event_count} recovery={summary.recovery_event_count}"
    )
    print(
        "  resources: "
        f"internal_heap_min={optional_number(summary.internal_heap_minimum_free_bytes, 'B')} "
        f"station_pass_max={optional_number(summary.station_loop_wall_max_us, 'us')} "
        f"station_late_max={optional_number(summary.station_loop_late_max_ms, 'ms')}"
    )
    for name, task in (("weather_worker", summary.weather_worker), ("gui_task", summary.gui_task)):
        reserve = stack_reserve_percent(task)
        if reserve is None:
            print(f"  {name}=unavailable")
        else:
            print(
                f"  {name}=core {task.observed_core}/{task.affinity_core} priority={task.priority} "
                f"stack_min={task.minimum_free_stack_bytes}B reserve={reserve:.1f}%"
            )


def print_comparison(before: EvidenceSummary, after: EvidenceSummary) -> None:
    """Compare independent boot-lifetime counters without claiming a same-boot delta."""
    print("Soak comparison: independent boot-lifetime counters and rates")
    print(
        f"  before: captured={before.captured_at_utc} build={before.build_identity} "
        f"uptime={hours(before.uptime_ms):.3f}h"
    )
    print(
        f"  after:  captured={after.captured_at_utc} build={after.build_identity} "
        f"uptime={hours(after.uptime_ms):.3f}h"
    )
    before_devices = {device.instance: device for device in before.devices}
    after_devices = {device.instance: device for device in after.devices}
    for instance in sorted(
        before_devices.keys() | after_devices.keys(),
        key=lambda identity: (
            (after_devices.get(identity) or before_devices[identity]).model,
            identity,
        ),
    ):
        before_device = before_devices.get(instance)
        after_device = after_devices.get(instance)
        reference = after_device or before_device
        assert reference is not None
        if before_device is None:
            print(f"  {reference.model:<8} {instance} added in after bundle")
            continue
        if after_device is None:
            print(f"  {reference.model:<8} {instance} absent from after bundle")
            continue
        before_rate = error_rate(before_device, before.uptime_ms)
        after_rate = error_rate(after_device, after.uptime_ms)
        rate_change = (
            "n/a" if before_rate is None or after_rate is None else f"{after_rate - before_rate:+.3f}/h"
        )
        print(
            f"  {reference.model:<8} {instance} errors={before_device.acquisition_errors}"
            f"@{formatted_rate(before_rate)} -> {after_device.acquisition_errors}"
            f"@{formatted_rate(after_rate)} rate_change={rate_change} "
            f"state={before_device.state}->{after_device.state}"
        )


def device_record(device: DeviceEvidence) -> JsonObject:
    """Encode one compact device sample without losing the latest failure cause."""
    return {
        "instance": device.instance,
        "model": device.model,
        "state": device.state,
        "acquisition_error_count": device.acquisition_errors,
        "consecutive_errors": device.consecutive_errors,
        "last_acquisition_error": (
            None
            if device.last_status == "none"
            else {
                "status": device.last_status,
                "context": device.last_context,
                "io_operation": device.last_io_operation,
                "detail": device.last_detail,
                "occurred_ms": device.last_occurred_ms,
            }
        ),
    }


def sample_record(summary: EvidenceSummary, bundle: JsonObject, elapsed_ms: int) -> JsonObject:
    """Encode the compact periodic record retained throughout a soak run."""
    sample: JsonObject = {
        "record": "sample",
        "elapsed_ms": elapsed_ms,
        "captured_at_utc": summary.captured_at_utc,
        "uptime_ms": summary.uptime_ms,
        "build": summary.build_identity,
        "reset_reason": summary.reset_reason,
        "station_state": summary.station_state,
        "devices": [device_record(device) for device in summary.devices],
        "driver_inputs": {
            "count": summary.input_count,
            "non_active": summary.non_active_input_count,
        },
        "events": {
            "retained": summary.retained_event_count,
            "capacity": summary.event_capacity,
            "overwritten": summary.overwritten_event_count,
            "warning": summary.warning_event_count,
            "error": summary.error_event_count,
            "recovery": summary.recovery_event_count,
        },
        "resources": {
            "internal_heap_total_bytes": summary.internal_heap_total_bytes,
            "internal_heap_free_bytes": summary.internal_heap_free_bytes,
            "internal_heap_largest_free_block_bytes": summary.internal_heap_largest_free_block_bytes,
            "internal_heap_minimum_free_bytes": summary.internal_heap_minimum_free_bytes,
            "station_loop_wall_max_us": summary.station_loop_wall_max_us,
            "station_loop_late_max_ms": summary.station_loop_late_max_ms,
            "weather_worker": recurring_task_record(summary.weather_worker),
            "gui_task": recurring_task_record(summary.gui_task),
            "mqtt_worker": recurring_task_record(summary.mqtt_worker),
            "station_task": recurring_task_record(summary.station_task),
            "web_task": recurring_task_record(summary.web_task),
        },
    }
    if re.fullmatch("[0-9a-f]{64}", summary.app_elf_sha256):
        sample["app_elf_sha256"] = summary.app_elf_sha256
    overview = bundle["payloads"].get("overview")
    mqtt = overview.get("mqtt") if isinstance(overview, dict) else None
    if isinstance(mqtt, dict) and mqtt.get("enabled") is True:
        sample["mqtt_usable"] = mqtt.get("session_usable")
    if "fetch_us" in bundle:
        sample["fetch_us"] = bundle["fetch_us"]
    return sample


def device_change_signature(device: DeviceEvidence) -> tuple[Any, ...]:
    """Select changes that justify retaining a complete diagnostic checkpoint."""
    return (
        device.instance,
        device.model,
        device.state,
        device.acquisition_errors,
        device.last_status,
        device.last_context,
        device.last_io_operation,
        device.last_detail,
        device.last_occurred_ms,
    )


def changed_devices(
    previous: EvidenceSummary | None, current: EvidenceSummary
) -> list[tuple[DeviceEvidence | None, DeviceEvidence | None]]:
    """Return every device whose retained lifecycle/error evidence changed."""
    if previous is None:
        return [(None, device) for device in current.devices]
    previous_devices = {device.instance: device for device in previous.devices}
    current_devices = {device.instance: device for device in current.devices}
    changes: list[tuple[DeviceEvidence | None, DeviceEvidence | None]] = []
    for instance in sorted(previous_devices.keys() | current_devices.keys()):
        old = previous_devices.get(instance)
        new = current_devices.get(instance)
        if old is None or new is None or device_change_signature(old) != device_change_signature(new):
            changes.append((old, new))
    return changes


def evidence_output_path(path: Path, expected_suffixes: set[str]) -> Path:
    """Resolve one caller-selected evidence path and validate its file format."""
    resolved = path.expanduser().resolve()
    if resolved.suffix not in expected_suffixes:
        choices = ", ".join(sorted(expected_suffixes))
        raise EvidenceError(f"evidence output must use one of these suffixes: {choices}")
    return resolved


def write_json_line(output: TextIO, record: JsonObject, synchronize: bool = False) -> None:
    """Append one independently parseable record and make checkpoints durable."""
    json.dump(record, output, ensure_ascii=False, separators=(",", ":"), sort_keys=True)
    output.write("\n")
    output.flush()
    if synchronize:
        os.fsync(output.fileno())


def report_changes(changes: list[tuple[DeviceEvidence | None, DeviceEvidence | None]]) -> None:
    """Emit only device additions, removals, errors, and lifecycle changes during monitoring."""
    for old, new in changes:
        if old is None and new is not None:
            print(f"  device added: {new.model} {new.instance} state={new.state}")
        elif new is None and old is not None:
            print(f"  device removed: {old.model} {old.instance}")
        elif old is not None and new is not None:
            print(
                f"  device changed: {new.model} {new.instance} state={old.state}->{new.state} "
                f"errors={old.acquisition_errors}->{new.acquisition_errors} "
                f"last={new.last_status}/{new.last_context}/{new.last_io_operation}"
            )


def checkpoint_reason(
    previous: EvidenceSummary | None,
    current: EvidenceSummary,
    changes: list[tuple[DeviceEvidence | None, DeviceEvidence | None]],
) -> str | None:
    """Classify one full-checkpoint boundary without treating ordinary samples as incidents."""
    if previous is None:
        return "start"
    if current.app_elf_sha256 != previous.app_elf_sha256 or current.uptime_ms < previous.uptime_ms:
        return "target_restart"
    if current.station_state != previous.station_state:
        return "station_change"
    if changes:
        return "device_change"
    return None


def monitor_run(
    base_url: str,
    output_path: Path,
    duration_seconds: int,
    interval_seconds: int,
    timeout_seconds: float,
    force: bool,
    capture: Capture = capture_bundle,
    clock: MonotonicClock = time.monotonic,
    sleep: Sleeper = time.sleep,
) -> int:
    """Run one bounded monotonic soak monitor and write crash-tolerant JSON lines."""
    if interval_seconds < 1 or interval_seconds > 60 * 60:
        raise EvidenceError("monitor interval must be between 1 second and 1 hour")
    if duration_seconds < interval_seconds:
        raise EvidenceError("monitor duration must be at least one sampling interval")
    output_path = evidence_output_path(output_path, {".jsonl", ".ndjson"})
    output_path.parent.mkdir(parents=True, exist_ok=True)
    mode = "w" if force else "x"

    started = clock()
    deadline = started + duration_seconds
    next_sample = started
    attempts = 0
    successes = 0
    failures = 0
    skipped_intervals = 0
    previous_summary: EvidenceSummary | None = None
    has_final_checkpoint = False
    interrupted = False

    print(
        f"Soak monitor: duration={duration_seconds}s interval={interval_seconds}s "
        f"output={output_path}"
    )
    try:
        with output_path.open(mode, encoding="utf-8", newline="\n") as output:
            write_json_line(
                output,
                {
                    "record": "run_started",
                    "kind": BUNDLE_KIND,
                    "started_at_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
                    "duration_seconds": duration_seconds,
                    "interval_seconds": interval_seconds,
                    "endpoints": ENDPOINTS,
                },
                synchronize=True,
            )
            while True:
                now = clock()
                if now < next_sample:
                    sleep(next_sample - now)
                attempts += 1
                final_attempt = clock() >= deadline
                try:
                    bundle = capture(base_url, timeout_seconds)
                    summary = summarize(bundle)
                except EvidenceError as error:
                    failures += 1
                    write_json_line(
                        output,
                        {
                            "record": "sample_failed",
                            "captured_at_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
                            "failure": str(error),
                        },
                        synchronize=successes == 0 or final_attempt,
                    )
                    print(f"  sample failed: {error}", file=sys.stderr)
                    if successes == 0 or final_attempt:
                        break
                else:
                    successes += 1
                    changes = changed_devices(previous_summary, summary)
                    elapsed_ms = int((clock() - started) * 1000)
                    write_json_line(output, sample_record(summary, bundle, elapsed_ms))
                    reason = checkpoint_reason(previous_summary, summary, changes)
                    if final_attempt:
                        reason = "end"
                    if reason is not None:
                        write_json_line(
                            output,
                            {
                                "record": "checkpoint",
                                "reason": reason,
                                "bundle": bundle,
                            },
                            synchronize=True,
                        )
                        has_final_checkpoint = reason == "end"
                    if previous_summary is not None and reason in {"target_restart", "station_change"}:
                        print(f"  checkpoint: {reason}")
                    if previous_summary is not None and changes:
                        report_changes(changes)
                    previous_summary = summary
                    if final_attempt:
                        break

                next_sample += interval_seconds
                now = clock()
                while next_sample <= now:
                    next_sample += interval_seconds
                    skipped_intervals += 1
                if next_sample > deadline:
                    next_sample = deadline

            write_json_line(
                output,
                {
                    "record": "run_completed",
                    "completed_at_utc": datetime.now(timezone.utc).isoformat(timespec="seconds"),
                    "elapsed_ms": int((clock() - started) * 1000),
                    "attempts": attempts,
                    "successes": successes,
                    "failures": failures,
                    "skipped_intervals": skipped_intervals,
                    "has_final_checkpoint": has_final_checkpoint,
                },
                synchronize=True,
            )
    except FileExistsError as error:
        raise EvidenceError(f"output already exists: {output_path}") from error
    except KeyboardInterrupt:
        interrupted = True

    if previous_summary is not None:
        print_summary(previous_summary)
    print(
        f"  monitor_result={'interrupted' if interrupted else 'complete'} attempts={attempts} "
        f"successes={successes} failures={failures} skipped={skipped_intervals} file={output_path}"
    )
    if interrupted:
        return 130
    return 0 if successes > 0 else 1


def main(arguments: list[str] | None = None) -> int:
    """Run one explicit read-only evidence action."""
    parsed = parse_arguments(arguments)
    try:
        if parsed.command == "capture":
            bundle = capture_bundle(parsed.base_url, parsed.timeout)
            summary = summarize(bundle)
            write_bundle(bundle, parsed.output, parsed.force)
            print_summary(summary)
            print(f"  bundle={parsed.output.expanduser().resolve()}")
            return 0
        if parsed.command == "monitor":
            return monitor_run(
                base_url=parsed.base_url,
                output_path=parsed.output,
                duration_seconds=parsed.duration,
                interval_seconds=parsed.interval,
                timeout_seconds=parsed.timeout,
                force=parsed.force,
            )
        if parsed.command == "summary":
            print_summary(summarize(load_bundle(parsed.bundle)))
            return 0
        if parsed.command == "compare":
            print_comparison(
                summarize(load_bundle(parsed.before)),
                summarize(load_bundle(parsed.after)),
            )
            return 0
    except EvidenceError as error:
        print(f"Soak evidence failed: {error}", file=sys.stderr)
        return 1
    raise AssertionError(f"Unhandled command {parsed.command}")


if __name__ == "__main__":
    raise SystemExit(main())
