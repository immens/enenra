#!/usr/bin/env python3
"""Validate the linear integration contract for every optional sensor driver."""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
FIRMWARE = ROOT / "firmware"
DRIVERS = FIRMWARE / "drivers"
DEFAULTS = (FIRMWARE / "sdkconfig.defaults").read_text(encoding="utf-8")
NO_SENSORS = (FIRMWARE / "profiles/no-sensors.sdkconfig.defaults").read_text(encoding="utf-8")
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
    parser.add_argument("--default-config", type=Path)
    parser.add_argument("--no-sensors-config", type=Path)
    parser.add_argument("--default-build-ninja", type=Path)
    parser.add_argument("--no-sensors-build-ninja", type=Path)
    args = parser.parse_args()
    build_arguments = (
        args.default_config,
        args.no_sensors_config,
        args.default_build_ninja,
        args.no_sensors_build_ninja,
    )
    if any(build_arguments) and not all(build_arguments):
        parser.error("all four build-profile paths must be supplied together")
    return args


def fail(message: str, failures: list[str]) -> None:
    failures.append(message)


def configured_integer(text: str, symbol: str) -> int | None:
    match = re.search(rf"(?m)^CONFIG_{re.escape(symbol)}=(\d+)$", text)
    return int(match.group(1)) if match is not None else None


def is_local_system(directory: Path) -> bool:
    """Local peripherals have exclusion tests but never environmental capacity/registration."""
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
        if config_token not in cmake:
            fail(f"{cmake_path.relative_to(ROOT)} must gate sources with {config_token}", failures)
        if not re.search(rf"(?m)^\s*{re.escape(config_token)}=y\s*$", DEFAULTS):
            fail(f"firmware/sdkconfig.defaults must explicitly enable {config_token}", failures)
        if not re.search(
            rf"(?m)^\s*#\s*{re.escape(config_token)}\s+is\s+not\s+set\s*$", NO_SENSORS
        ):
            fail(
                f"firmware/profiles/no-sensors.sdkconfig.defaults must explicitly disable {config_token}",
                failures,
            )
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

    if args.default_config is not None:
        default_config = args.default_config.read_text(encoding="utf-8")
        no_sensors_config = args.no_sensors_config.read_text(encoding="utf-8")
        default_graph = args.default_build_ninja.read_text(encoding="utf-8")
        no_sensors_graph = args.no_sensors_build_ninja.read_text(encoding="utf-8")
        default_capacity_totals = {field: 0 for field in CAPACITY_FIELDS}
        no_sensors_capacity_totals = {field: 0 for field in CAPACITY_FIELDS}

        for directory, config in drivers:
            config_token = f"CONFIG_{config}"
            if not re.search(rf"(?m)^{re.escape(config_token)}=y$", default_config):
                fail(f"default target config must enable {config_token}", failures)
            if re.search(rf"(?m)^{re.escape(config_token)}=y$", no_sensors_config):
                fail(f"no-sensors target config unexpectedly enables {config_token}", failures)

            if not is_local_system(directory):
                family = config.removeprefix("ENENRA_DRIVER_")
                for field in CAPACITY_FIELDS:
                    symbol = f"ENENRA_CAPACITY_{family}_{field}"
                    default_value = configured_integer(default_config, symbol)
                    no_sensors_value = configured_integer(no_sensors_config, symbol)
                    if default_value is None:
                        fail(f"default target config must define CONFIG_{symbol}", failures)
                    else:
                        default_capacity_totals[field] += default_value
                    if no_sensors_value is None:
                        fail(f"no-sensors target config must define CONFIG_{symbol}", failures)
                    else:
                        no_sensors_capacity_totals[field] += no_sensors_value
                        expected_no_sensors_value = 1 if field == "INVENTORY_DEVICES" else 0
                        if no_sensors_value != expected_no_sensors_value:
                            fail(
                                f"no-sensors target config must set CONFIG_{symbol}="
                                f"{expected_no_sensors_value}",
                                failures,
                            )

            sources = sorted(
                path.resolve().as_posix()
                for path in directory.rglob("*")
                if path.is_file() and path.suffix in SOURCE_SUFFIXES
            )
            if not sources:
                fail(f"{directory.relative_to(ROOT)} has no production source", failures)
            for source in sources:
                relative_source = Path(source).relative_to(ROOT).as_posix()
                if source not in default_graph:
                    fail(f"default target graph does not compile {relative_source}", failures)
                if source in no_sensors_graph:
                    fail(f"no-sensors target graph still compiles {relative_source}", failures)

        station_source = (FIRMWARE / "main/station/sensor_station.cpp").resolve().as_posix()
        if station_source not in default_graph:
            fail("default target graph does not compile firmware/main/station/sensor_station.cpp", failures)
        if station_source not in no_sensors_graph:
            fail("no-sensors target graph must retain mandatory station composition", failures)

        for field, compile_definition in CAPACITY_FIELDS.items():
            default_definition = f"-D{compile_definition}={default_capacity_totals[field]}"
            no_sensors_definition = f"-D{compile_definition}={no_sensors_capacity_totals[field]}"
            if default_definition not in default_graph:
                fail(f"default target graph must contain {default_definition}", failures)
            if no_sensors_definition not in no_sensors_graph:
                fail(f"no-sensors target graph must contain {no_sensors_definition}", failures)

    if failures:
        print("Sensor-driver integration contract failed:", file=sys.stderr)
        for failure in failures:
            print(f"  - {failure}", file=sys.stderr)
        return 1

    suffix = " with target graphs" if args.default_config is not None else ""
    print(f"Sensor-driver integration contract passed for {len(drivers)} components{suffix}.")
    if args.default_config is not None:
        rendered = ", ".join(
            f"{field.lower()}={default_capacity_totals[field]}" for field in CAPACITY_FIELDS
        )
        print(f"Derived default sensor capacity profile: {rendered}.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
