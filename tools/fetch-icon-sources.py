#!/usr/bin/env python3
"""Restore the selected upstream SVGs from the explicitly pinned icon archives."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import io
import json
from pathlib import Path
import re
import tarfile
import urllib.request

DEFAULT_SOURCE = Path(__file__).resolve().parents[1] / "firmware/presentation/icons/catalog.json"


def fetch_library(item):
    name, library, entries = item
    request = urllib.request.Request(library["archive_url"], headers={"User-Agent": "Enenra-asset-tools"})
    with urllib.request.urlopen(request, timeout=30) as response:
        archive_bytes = response.read()
    if hashlib.sha256(archive_bytes).hexdigest() != library["archive_sha256"]:
        raise ValueError(f"upstream archive integrity mismatch: {name}")
    outputs = {}
    with tarfile.open(fileobj=io.BytesIO(archive_bytes), mode="r:gz") as archive:
        for entry in entries:
            path = entry["source"]
            if not re.fullmatch(re.escape(name) + r"/[a-z0-9-]+\.svg", path):
                raise ValueError("invalid selected source path")
            member = archive.getmember(library["prefix"] + "svg/" + Path(path).name)
            if not member.isfile():
                raise ValueError("expected an ordinary SVG file")
            body = archive.extractfile(member).read()
            if hashlib.sha256(body).hexdigest() != entry["sha256"]:
                raise ValueError(f"selected SVG integrity mismatch: {path}")
            outputs[path] = body
    return outputs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    args = parser.parse_args()
    data = json.loads(args.source.read_text(encoding="utf-8"))
    jobs = [(name, library, [entry for entry in data["icons"].values()
                            if entry["source"].startswith(name + "/")])
            for name, library in data["libraries"].items()]
    # Download/verify the complete requested set before changing any local source.
    with ThreadPoolExecutor(max_workers=2) as pool:
        results = list(pool.map(fetch_library, jobs))
    count = 0
    for result in results:
        for path, body in result.items():
            destination = args.source.parent / "sources" / path
            destination.parent.mkdir(parents=True, exist_ok=True)
            if not destination.exists() or destination.read_bytes() != body:
                destination.write_bytes(body)
            count += 1
    print(f"Verified {count} selected upstream SVG files.")


if __name__ == "__main__":
    main()
