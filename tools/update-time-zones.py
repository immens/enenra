#!/usr/bin/env python3
"""Regenerate Enenra's reviewed IANA-to-POSIX source snapshot from a pinned tzdb release."""

from __future__ import annotations

import argparse
import csv
import hashlib
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import urllib.request


TZDB_VERSION = "2026c"
ARCHIVES = {
    "tzdata": (
        f"https://data.iana.org/time-zones/releases/tzdata{TZDB_VERSION}.tar.gz",
        "e4a178a4477f3d0ea77cc31828ff72aa38feff8d61aa13e7e99e142e9d902be4",
    ),
    "tzcode": (
        f"https://data.iana.org/time-zones/releases/tzcode{TZDB_VERSION}.tar.gz",
        "b1cffc3ace4c4c7cd0efba2f7add86ec3d0b79da48bcf03582671fd3c8feace8",
    ),
}
ZONE_SOURCES = (
    "africa",
    "antarctica",
    "asia",
    "australasia",
    "europe",
    "northamerica",
    "southamerica",
    "etcetera",
    "backward",
)


def download(url: str, expected_sha256: str, destination: Path) -> None:
    request = urllib.request.Request(url, headers={"User-Agent": "Enenra-timezone-updater/1"})
    with urllib.request.urlopen(request, timeout=60) as response:  # noqa: S310 - pinned HTTPS source
        data = response.read()
    actual = hashlib.sha256(data).hexdigest()
    if actual != expected_sha256:
        raise RuntimeError(f"SHA-256 mismatch for {url}: {actual}")
    destination.write_bytes(data)


def safe_extract(archive_path: Path, destination: Path) -> None:
    destination_root = destination.resolve()
    with tarfile.open(archive_path, "r:gz") as archive:
        for member in archive.getmembers():
            if not member.isfile() and not member.isdir():
                raise RuntimeError(f"unsupported archive member type: {member.name}")
            resolved = (destination / member.name).resolve()
            if destination_root not in resolved.parents and resolved != destination_root:
                raise RuntimeError(f"unsafe archive member: {member.name}")
        archive.extractall(destination)  # noqa: S202 - paths and member types were bounded above


def posix_rule(path: Path) -> str:
    pieces = path.read_bytes().rsplit(b"\n", 2)
    if len(pieces) != 3 or pieces[-1] or not pieces[-2]:
        raise RuntimeError(f"missing TZif POSIX footer: {path}")
    return pieces[-2].decode("ascii")


def generate_rows(work: Path) -> list[tuple[str, str]]:
    source = work / "source"
    zoneinfo = work / "zoneinfo"
    source.mkdir()
    zoneinfo.mkdir()
    for archive_name, (_, expected_hash) in ARCHIVES.items():
        archive_path = work / f"{archive_name}.tar.gz"
        download(ARCHIVES[archive_name][0], expected_hash, archive_path)
        safe_extract(archive_path, source)
    subprocess.run(["make", "-s", "-C", os.fspath(source), "zic"], check=True)
    subprocess.run(
        [
            os.fspath(source / "zic"),
            "-b",
            "slim",
            "-d",
            os.fspath(zoneinfo),
            *(os.fspath(source / item) for item in ZONE_SOURCES),
        ],
        check=True,
    )
    rows = [
        (path.relative_to(zoneinfo).as_posix(), posix_rule(path))
        for path in zoneinfo.rglob("*")
        if path.is_file()
    ]
    rows.sort()
    if len(rows) != 597 or len({rule for _, rule in rows}) != 93:
        raise RuntimeError("unexpected pinned catalogue shape")
    return rows


def write_snapshot(path: Path, rows: list[tuple[str, str]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    with temporary.open("w", encoding="utf-8", newline="") as output:
        output.write(f"# tzdb_version={TZDB_VERSION}\n")
        output.write("# source=https://data.iana.org/time-zones/releases/\n")
        for name, (url, digest) in ARCHIVES.items():
            output.write(f"# {name}_url={url}\n# {name}_sha256={digest}\n")
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(("iana_name", "posix_rule"))
        writer.writerows(rows)
    temporary.replace(path)


def main() -> None:
    repository = Path(__file__).resolve().parents[1]
    default_output = repository / "firmware/components/system_time/data/iana_posix_tz.csv"
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, default=default_output)
    arguments = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="enenra-tzdb-") as directory:
        write_snapshot(arguments.output, generate_rows(Path(directory)))


if __name__ == "__main__":
    main()
