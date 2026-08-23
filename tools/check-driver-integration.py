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
MAIN_CMAKE = (FIRMWARE / "main/CMakeLists.txt").read_text(encoding="utf-8")
APP_MAIN = (FIRMWARE / "main/app_main.cpp").read_text(encoding="utf-8")
MAIN_KCONFIG = (FIRMWARE / "main/Kconfig.projbuild").read_text(encoding="utf-8")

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


def config_block(text: str, match: re.Match[str]) -> str:
    next_match = re.search(r"(?m)^\s*(?:config|menu|endmenu)\b", text[match.end() :])
    if next_match is None:
        return text[match.start() :]
    return text[match.start() : match.end() + next_match.start()]


def configured_integer(text: str, symbol: str) -> int | None:
    match = re.search(rf"(?m)^CONFIG_{re.escape(symbol)}=(\d+)$", text)
    return int(match.group(1)) if match is not None else None


def main() -> int:
    args = parse_args()
    failures: list[str] = []
    drivers: list[tuple[Path, str]] = []
    expected_capacity_symbols: set[str] = set()
    declared_capacity_symbols: set[str] = set()

    if not re.search(r"(?m)^\s*config\s+ENENRA_SENSOR_STATION\s*$", MAIN_KCONFIG):
        fail("firmware/main/Kconfig.projbuild must define hidden ENENRA_SENSOR_STATION", failures)
    for path, text in (
        ("firmware/main/CMakeLists.txt", MAIN_CMAKE),
        ("firmware/main/app_main.cpp", APP_MAIN),
    ):
        if "CONFIG_ENENRA_SENSOR_STATION" not in text:
            fail(f"{path} must gate station composition with CONFIG_ENENRA_SENSOR_STATION", failures)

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
        block = config_block(kconfig, matches[0])
        cmake = cmake_path.read_text(encoding="utf-8")
        production_text = "\n".join(
            path.read_text(encoding="utf-8")
            for path in directory.rglob("*")
            if path.is_file() and path.suffix in SOURCE_SUFFIXES
        )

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

        if not re.search(r"(?m)^\s*select\s+ENENRA_SENSOR_STATION\s*$", block):
            fail(f"{kconfig_path.relative_to(ROOT)}: {config} must select ENENRA_SENSOR_STATION", failures)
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
        if station_source in no_sensors_graph:
            fail("no-sensors target graph still compiles firmware/main/station/sensor_station.cpp", failures)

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
