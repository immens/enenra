#!/usr/bin/env python3
"""Print the resource delta of the maintained sensor-station build profile."""

from __future__ import annotations

import argparse
import json
import subprocess
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
FIRMWARE = ROOT / "firmware"


def parse_arguments() -> argparse.Namespace:
    """Parse paths produced by the paired ESP-IDF profile builds."""
    parser = argparse.ArgumentParser()
    parser.add_argument("--enabled-bin", required=True, type=Path)
    parser.add_argument("--disabled-bin", required=True, type=Path)
    parser.add_argument("--build-directory", required=True, type=Path)
    parser.add_argument("--components", required=True, type=Path)
    parser.add_argument("--files", required=True, type=Path)
    return parser.parse_args()


def load_report(path: Path) -> dict[str, Any]:
    """Load an ESP-IDF json2 size report."""
    with path.open(encoding="utf-8") as report_file:
        report = json.load(report_file)
    if not isinstance(report, dict):
        raise ValueError(f"Unexpected size-report root in {path}")
    return report


def find_entry(report: dict[str, Any], suffix: str) -> dict[str, Any]:
    """Find one component or object by its stable abbreviated-name suffix."""
    matches = [
        entry
        for entry in report.values()
        if isinstance(entry, dict) and str(entry.get("abbrev_name", "")).endswith(suffix)
    ]
    if len(matches) != 1:
        raise ValueError(f"Expected one {suffix} entry, found {len(matches)}")
    return matches[0]


def find_optional_entry(report: dict[str, Any], suffix: str) -> dict[str, Any]:
    """Find an optional diff entry, using zero when ESP-IDF omits an unchanged archive."""
    matches = [
        entry
        for entry in report.values()
        if isinstance(entry, dict) and str(entry.get("abbrev_name", "")).endswith(suffix)
    ]
    if len(matches) > 1:
        raise ValueError(f"Expected at most one {suffix} entry, found {len(matches)}")
    return matches[0] if matches else {}


def memory_size(entry: dict[str, Any], memory_type: str) -> int:
    """Return one ESP-IDF memory-type delta, or zero when it is absent."""
    memory_types = entry.get("memory_types", {})
    if not isinstance(memory_types, dict):
        return 0
    value = memory_types.get(memory_type, {})
    return int(value.get("size_diff", 0)) if isinstance(value, dict) else 0


def static_ram_size(entry: dict[str, Any]) -> int:
    """Count linked data, BSS, and no-init section deltas by normalized name."""
    total = 0
    memory_types = entry.get("memory_types", {})
    if not isinstance(memory_types, dict):
        return total
    for memory_type in memory_types.values():
        if not isinstance(memory_type, dict):
            continue
        sections = memory_type.get("sections", {})
        if not isinstance(sections, dict):
            continue
        for section in sections.values():
            if not isinstance(section, dict):
                continue
            if section.get("abbrev_name") in {".data", ".bss", ".noinit"}:
                total += int(section.get("size_diff", 0))
    return total


def raw_object_sections(build_directory: Path, suffix: str) -> tuple[int, int, int]:
    """Read pre-link sections because the linker map merges some string sections."""
    project_description = load_report(build_directory / "project_description.json")
    compiler = Path(str(project_description.get("c_compiler", "")))
    size_tool = compiler.with_name(compiler.name.removesuffix("gcc") + "size")
    matches = list((build_directory / "esp-idf").rglob(suffix))
    if len(matches) != 1 or not size_tool.is_file():
        raise ValueError(f"Cannot inspect pre-link sections for {suffix}")

    result = subprocess.run(
        [size_tool, "-A", matches[0]],
        check=True,
        capture_output=True,
        text=True,
    )
    code = 0
    read_only = 0
    static_ram = 0
    for line in result.stdout.splitlines():
        fields = line.split()
        if len(fields) != 3 or not fields[1].isdigit():
            continue
        section = fields[0]
        size = int(fields[1])
        if section == ".literal" or section.startswith(".literal."):
            code += size
        elif section == ".text" or section.startswith(".text."):
            code += size
        elif section == ".rodata" or section.startswith(".rodata."):
            read_only += size
        elif section in {".data", ".bss", ".noinit"} or section.startswith(
            (".data.", ".bss.", ".noinit.")
        ):
            static_ram += size
    return code, read_only, static_ram


def print_component(label: str, entry: dict[str, Any]) -> None:
    """Print one linked component contribution."""
    code = memory_size(entry, "Flash Code")
    read_only = memory_size(entry, "Flash Data")
    static_ram = static_ram_size(entry)
    print(
        f"  {label}: code={code} B, rodata={read_only} B, "
        f"static_ram={static_ram} B"
    )


def print_object(
    label: str, entry: dict[str, Any], build_directory: Path, suffix: str
) -> None:
    """Print linked code/RAM and an honest pre-link read-only-data upper bound."""
    linked_code = memory_size(entry, "Flash Code")
    linked_static_ram = static_ram_size(entry)
    _, object_read_only, _ = raw_object_sections(build_directory, suffix)
    print(
        f"  {label}: linked_code={linked_code} B, "
        f"object_rodata<={object_read_only} B, static_ram={linked_static_ram} B"
    )


def sensor_driver_names() -> list[str]:
    """Discover optional driver components from the same layout as the integration gate."""
    drivers = FIRMWARE / "drivers"
    return [
        directory.name
        for directory in sorted(path for path in drivers.iterdir() if path.is_dir())
        if (directory / "Kconfig").is_file() and (directory / "CMakeLists.txt").is_file()
    ]


def main() -> None:
    """Render the concise profile report used by the repository gate."""
    arguments = parse_arguments()
    enabled_size = arguments.enabled_bin.stat().st_size
    disabled_size = arguments.disabled_bin.stat().st_size
    component_report = load_report(arguments.components)
    file_report = load_report(arguments.files)

    print("Sensor-station resource report:")
    print(
        f"  image: enabled={enabled_size} B, disabled={disabled_size} B, "
        f"dependency-closure delta={enabled_size - disabled_size} B"
    )
    for driver_name in sensor_driver_names():
        archive_name = f"lib{driver_name}.a"
        print_component(
            f"linked component {archive_name}",
            find_entry(component_report, archive_name),
        )
    print_object(
        "target composition",
        find_entry(file_report, "sensor_station.cpp.obj"),
        arguments.build_directory,
        "sensor_station.cpp.obj",
    )
    print(
        "  object_rodata is a pre-link upper bound for all read-only constants, including strings; "
        "the linker may merge or discard entries."
    )
    print("One-time dependency activation:")
    print_component(
        "shared core",
        find_entry(component_report, "libenenra_core.a"),
    )
    print_component(
        "ESP-IDF I2C driver",
        find_entry(component_report, "libesp_driver_i2c.a"),
    )
    print_component(
        "linker-attributed pooled rodata",
        find_optional_entry(component_report, "libesp_app_format.a"),
    )


if __name__ == "__main__":
    main()
