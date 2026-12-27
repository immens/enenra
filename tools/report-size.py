#!/usr/bin/env python3
"""Report linked driver costs in the ordinary ESP32-S3 image."""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parent.parent
FIRMWARE = ROOT / "firmware"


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


def memory_size(entry: dict[str, Any], memory_type: str) -> int:
    """Return one ESP-IDF memory-type size, or zero when it is absent."""
    memory_types = entry.get("memory_types", {})
    if not isinstance(memory_types, dict):
        return 0
    value = memory_types.get(memory_type, {})
    return int(value.get("size", 0)) if isinstance(value, dict) else 0


def static_ram_size(entry: dict[str, Any]) -> int:
    """Count linked data, BSS, and no-init sections by normalized name."""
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
                total += int(section.get("size", 0))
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


def sensor_driver_names(build: Path) -> list[str]:
    """Report only drivers compiled in this configuration."""
    drivers = FIRMWARE / "drivers"
    commands = json.loads((build / "compile_commands.json").read_bytes())
    compiled = {
        path.relative_to(drivers).parts[0] for row in commands
        if (path := Path(row["file"])).is_relative_to(drivers)
    }
    return sorted(name for name in compiled if (drivers / name / "Kconfig").is_file())


def main() -> None:
    """Read the existing link map without rebuilding the target."""
    build = FIRMWARE / "build"

    def report(kind: str) -> dict[str, Any]:
        return json.loads(subprocess.check_output([
            sys.executable, "-m", "esp_idf_size", "--format", "json2", kind, build / "enenra.map",
        ]))

    component_report = report("--archives")
    file_report = report("--files")
    image_size = (build / "enenra.bin").stat().st_size
    print(f"Ordinary image: {image_size} B")
    for driver_name in sensor_driver_names(build):
        archive_name = f"lib{driver_name}.a"
        print_component(
            f"linked component {archive_name}",
            find_entry(component_report, archive_name),
        )
    print_object(
        "target composition",
        find_entry(file_report, "sensor_station.cpp.obj"),
        build,
        "sensor_station.cpp.obj",
    )
    print(
        "  object_rodata is a pre-link upper bound for all read-only constants, including strings; "
        "the linker may merge or discard entries."
    )
    print("Shared components:")
    print_component(
        "shared core",
        find_entry(component_report, "libenenra_core.a"),
    )
    print_component(
        "ESP-IDF I2C driver",
        find_entry(component_report, "libesp_driver_i2c.a"),
    )


if __name__ == "__main__":
    main()
