#!/usr/bin/env python3
"""Validate the linear integration contract for every optional sensor driver."""

from __future__ import annotations

import argparse
import json
import re
import shlex
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
FIRMWARE = ROOT / "firmware"
DRIVERS = FIRMWARE / "drivers"
DEFAULTS = (FIRMWARE / "sdkconfig.defaults").read_text(encoding="utf-8")
STATION = (FIRMWARE / "main/station/sensor_station.cpp").read_text(encoding="utf-8")
STATION_PROFILE = (FIRMWARE / "main/station/station_profile.h").read_text(encoding="utf-8")
SOURCE_PREFERENCES = (FIRMWARE / "main/station/source_preferences.h").read_text(encoding="utf-8")
METRIC_CONTRACT = (
    FIRMWARE / "core/enenra_core/include/enenra/core/metric.h"
).read_text(encoding="utf-8")

CONFIG_RE = re.compile(r"(?m)^\s*config\s+(ENENRA_DRIVER_[A-Z0-9_]+)\s*$")
LIVE_CAPACITY_FIELDS = {
    "PROVIDERS": "ENENRA_PROFILE_SENSOR_PROVIDER_COUNT",
    "INSTANCES": "ENENRA_PROFILE_SENSOR_DRIVER_COUNT",
    "ENDPOINTS": "ENENRA_PROFILE_SENSOR_ENDPOINT_COUNT",
    "SOURCES": "ENENRA_PROFILE_SENSOR_SOURCE_COUNT",
    "INPUTS": "ENENRA_PROFILE_DRIVER_INPUT_COUNT",
}
CAPACITY_FIELDS = {
    **LIVE_CAPACITY_FIELDS,
    "INVENTORY_DEVICES": "ENENRA_PROFILE_ACCEPTED_INVENTORY_COUNT",
}
CAPACITY_RE = re.compile(
    rf"(?m)^\s*config\s+(ENENRA_CAPACITY_[A-Z0-9_]+_(?:{'|'.join(CAPACITY_FIELDS)}))\s*$"
)
REGISTER_RE = re.compile(r"\b(register_[a-z0-9_]+_provider)\s*\(")
SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx"}
REFERENCE_HEADING = "## Manufacturer reference audit"
OFFICIAL_IMPLEMENTATION_FIELD = "- **Official implementation:**"
REVIEWED_REVISION_RE = re.compile(
    r"(?m)^- \*\*Reviewed revision:\*\* "
    r"(?:`[0-9a-f]{40}`|not applicable(?:\s|$))"
)
CAPABILITY_ENUM = re.search(
    r"enum class CapabilityId\s*:\s*std::uint8_t\s*\{(?P<body>.*?)\};",
    METRIC_CONTRACT,
    re.DOTALL,
)
if CAPABILITY_ENUM is None:
    raise RuntimeError("Unable to parse CapabilityId from the core metric contract")
CAPABILITY_NAMES = {
    name
    for name in re.findall(r"(?m)^\s*([a-z][a-z0-9_]*)\s*(?:=\s*[^,]+)?\s*,", CAPABILITY_ENUM.group("body"))
    if name != "count"
}
SOURCE_ID_RE = re.compile(r'"([a-z][a-z0-9_]*\.([a-z][a-z0-9_]*))"')


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path)
    parser.add_argument("--compile-commands", type=Path)
    parser.add_argument("--require-defaults", action="store_true")
    args = parser.parse_args()
    if bool(args.config) != bool(args.compile_commands) or (args.require_defaults and not args.config):
        parser.error("target checks require both --config and --compile-commands")
    return args


def fail(message: str, failures: list[str]) -> None:
    failures.append(message)


def configured_integer(text: str, symbol: str) -> int | None:
    match = re.search(rf"(?m)^CONFIG_{re.escape(symbol)}=(\d+)$", text)
    return int(match.group(1)) if match is not None else None


def driver_selection(text: str, token: str) -> bool | None:
    """Require one explicit selection, including any opt-in legacy driver."""
    settings = re.findall(rf"(?m)^(?:{token}=([yn])|# {token} is not set)$", text)
    return settings[0] == "y" if len(settings) == 1 else None


def is_local_system(directory: Path) -> bool:
    """Local peripherals do not contribute environmental capacity or providers."""
    return 'set(ENENRA_DRIVER_ROLE "local_system")' in (
        directory / "CMakeLists.txt"
    ).read_text(encoding="utf-8")


def main() -> int:
    args = parse_args()
    failures: list[str] = []
    drivers: list[tuple[Path, str]] = []
    expected_capacity_symbols: set[str] = set()
    declared_capacity_symbols: set[str] = set()

    for directory in sorted(path for path in DRIVERS.iterdir() if path.is_dir()):
        kconfig_path = directory / "Kconfig"
        cmake_path = directory / "CMakeLists.txt"
        if not kconfig_path.is_file() or not cmake_path.is_file():
            continue

        kconfig = kconfig_path.read_text(encoding="utf-8")
        matches = list(CONFIG_RE.finditer(kconfig))
        if len(matches) != 1:
            fail(f"{directory.relative_to(ROOT)} must declare exactly one ENENRA_DRIVER_* flag", failures)
            continue

        config = matches[0].group(1)
        drivers.append((directory, config))
        family = config.removeprefix("ENENRA_DRIVER_")
        config_token = f"CONFIG_{config}"
        cmake = cmake_path.read_text(encoding="utf-8")
        production_text = "\n".join(
            path.read_text(encoding="utf-8")
            for path in directory.rglob("*")
            if path.is_file() and path.suffix in SOURCE_SUFFIXES
        )

        if not is_local_system(directory):
            component_capacity_symbols = {
                f"ENENRA_CAPACITY_{family}_{field}" for field in CAPACITY_FIELDS
            }
            expected_capacity_symbols.update(component_capacity_symbols)
            declared_capacity_symbols.update(CAPACITY_RE.findall(kconfig))
            for capacity_symbol in sorted(component_capacity_symbols):
                declarations = re.findall(
                    rf"(?m)^\s*config\s+{re.escape(capacity_symbol)}\s*$", kconfig
                )
                if len(declarations) != 1:
                    fail(
                        f"{kconfig_path.relative_to(ROOT)} must declare {capacity_symbol} exactly once",
                        failures,
                    )
                if capacity_symbol.endswith("_INVENTORY_DEVICES"):
                    continue
                if f"CONFIG_{capacity_symbol}" not in production_text:
                    fail(
                        f"{directory.relative_to(ROOT)} production sources must assert "
                        f"CONFIG_{capacity_symbol}",
                        failures,
                    )

        if is_local_system(directory):
            if CAPACITY_RE.search(kconfig) or REGISTER_RE.search(production_text):
                fail(f"{directory.name} must not contribute environmental capacity/providers", failures)
        if not re.search(rf"(?m)^\s*if\(\s*{config_token}\s*\)", cmake):
            fail(f"{cmake_path.relative_to(ROOT)} must gate sources with {config_token}", failures)
        if driver_selection(DEFAULTS, config_token) is None:
            fail(f"firmware/sdkconfig.defaults must select {config_token} exactly once", failures)
        if config_token not in STATION:
            fail(
                f"firmware/main/station/sensor_station.cpp must conditionally register {config_token}",
                failures,
            )
        if config_token not in STATION_PROFILE:
            fail(
                f"firmware/main/station/station_profile.h must conditionally profile {config_token}",
                failures,
            )
        if not is_local_system(directory):
            if config_token not in SOURCE_PREFERENCES:
                fail(
                    f"firmware/main/station/source_preferences.h must conditionally rank {config_token}",
                    failures,
                )
            source_ids = {
                source_id
                for source_id, capability in SOURCE_ID_RE.findall(production_text)
                if capability in CAPABILITY_NAMES
            }
            if not source_ids:
                fail(f"{directory.relative_to(ROOT)} must declare at least one source capability", failures)
            for source_id in sorted(source_ids):
                if SOURCE_PREFERENCES.count(f'"{source_id}"') != 1:
                    fail(
                        "firmware/main/station/source_preferences.h must contain "
                        f"{source_id} exactly once",
                        failures,
                    )

            registration_headers = sorted(
                (directory / "include/enenra/sensors").glob("*_registration.h")
            )
            if len(registration_headers) != 1:
                fail(
                    f"{directory.relative_to(ROOT)} must expose exactly one *_registration.h header",
                    failures,
                )
            else:
                header = registration_headers[0]
                header_text = header.read_text(encoding="utf-8")
                register_functions = REGISTER_RE.findall(header_text)
                include_name = header.relative_to(directory / "include").as_posix()
                if len(register_functions) != 1:
                    fail(f"{header.relative_to(ROOT)} must declare one register_*_provider function", failures)
                else:
                    if include_name not in STATION:
                        fail(
                            f"firmware/main/station/sensor_station.cpp must include {include_name}",
                            failures,
                        )
                    if register_functions[0] not in STATION:
                        fail(
                            "firmware/main/station/sensor_station.cpp must call "
                            f"{register_functions[0]} for {config_token}",
                            failures,
                        )

        host_directory = FIRMWARE / "tests/host/drivers" / directory.name
        if not (host_directory / "CMakeLists.txt").is_file():
            fail(f"{host_directory.relative_to(ROOT)} must own a host-test CMakeLists.txt", failures)
        readme_path = directory / "README.md"
        if not readme_path.is_file():
            fail(f"{directory.relative_to(ROOT)} must document its integration and evidence", failures)
        else:
            readme = readme_path.read_text(encoding="utf-8")
            if REFERENCE_HEADING not in readme:
                fail(
                    f"{readme_path.relative_to(ROOT)} must contain {REFERENCE_HEADING}",
                    failures,
                )
            if OFFICIAL_IMPLEMENTATION_FIELD not in readme:
                fail(
                    f"{readme_path.relative_to(ROOT)} must record the official implementation or its absence",
                    failures,
                )
            if REVIEWED_REVISION_RE.search(readme) is None:
                fail(
                    f"{readme_path.relative_to(ROOT)} must pin a full 40-hex reviewed revision or mark it not applicable",
                    failures,
                )

    if not drivers:
        fail("No optional sensor driver components were discovered", failures)
    orphan_capacity_symbols = declared_capacity_symbols - expected_capacity_symbols
    if orphan_capacity_symbols:
        fail(
            "orphan driver capacity metadata: " + ", ".join(sorted(orphan_capacity_symbols)),
            failures,
        )

    declared = {f"CONFIG_{name}" for _, name in drivers}
    selections = set(re.findall(r"(?m)^(?:# )?(CONFIG_ENENRA_DRIVER_[A-Z0-9_]+)\b", DEFAULTS))
    for token in sorted(selections - declared):
        fail(f"Unknown driver selection in firmware/sdkconfig.defaults: {token}", failures)

    if args.config is not None:
        settings = args.config.read_text(encoding="utf-8")
        # Ninja also lists uncompiled files as dependencies of the image timestamp.
        commands = {Path(row["file"]).resolve(): row["command"]
                    for row in json.loads(args.compile_commands.read_bytes())}
        totals = {field: 0 for field in CAPACITY_FIELDS}
        for directory, config in drivers:
            token = f"CONFIG_{config}"
            enabled = driver_selection(settings, token)
            if enabled is None:
                fail(f"Missing or ambiguous target selection for {token}", failures)
                continue
            if args.require_defaults and enabled != driver_selection(DEFAULTS, token):
                fail(f"Target selection differs from the maintained default for {token}", failures)

            sources = [p for p in directory.rglob("*") if p.is_file() and p.suffix in SOURCE_SUFFIXES]
            if not sources:
                fail(f"{directory.relative_to(ROOT)} has no production source", failures)
            for source in sources:
                if (source.resolve() in commands) != enabled:
                    fail(f"Target graph disagrees with {token} for {source.relative_to(ROOT)}", failures)

            if is_local_system(directory):
                continue
            family = config.removeprefix("ENENRA_DRIVER_")
            for field in CAPACITY_FIELDS:
                symbol = f"ENENRA_CAPACITY_{family}_{field}"
                value = configured_integer(settings, symbol)
                if value is None:
                    fail(f"Target config must define CONFIG_{symbol}", failures)
                    continue
                if not enabled and value != (1 if field == "INVENTORY_DEVICES" else 0):
                    fail(f"Invalid disabled-driver capacity CONFIG_{symbol}={value}", failures)
                totals[field] += value

        station_source = (FIRMWARE / "main/station/sensor_station.cpp").resolve()
        if station_source not in commands:
            fail("Target graph must compile firmware/main/station/sensor_station.cpp", failures)
        station_args = shlex.split(commands.get(station_source, ""))
        for field, definition in CAPACITY_FIELDS.items():
            flag = f"-D{definition}={totals[field]}"
            if flag not in station_args:
                fail(f"Target graph must contain {flag}", failures)

    if failures:
        print("Sensor-driver integration contract failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        return 1

    suffix = " with target graph" if args.config is not None else ""
    print(f"Sensor-driver integration contract passed for {len(drivers)} components{suffix}.")
    if args.config is not None:
        rendered = ", ".join(
            f"{field.lower()}={totals[field]}" for field in CAPACITY_FIELDS
        )
        print(f"Derived sensor capacity profile: {rendered}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
