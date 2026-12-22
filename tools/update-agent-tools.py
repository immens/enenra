#!/usr/bin/env python3
"""Compare selected reference documents without installing upstream instructions."""

import json
from pathlib import Path
import re
import sys
from urllib.request import urlopen


SOURCES = Path(__file__).resolve().parents[1] / ".agents" / "sources.json"


def fetch(url):
    try:
        with urlopen(url, timeout=15) as response:
            return response.read()
    except OSError as error:
        raise OSError(f"{url}: {error}") from error


def check(source, read=fetch):
    repo = source["repository"]
    reviewed = source["reviewed"]
    if not source["paths"]:
        raise ValueError("No reference documents selected")
    ref = json.loads(read(f"https://api.github.com/repos/{repo}/git/ref/heads/main"))
    latest = ref["object"]["sha"]
    if not all(re.fullmatch(r"[0-9a-f]{40}", revision) for revision in (reviewed, latest)):
        raise ValueError("Expected full Git commit IDs")

    url = f"https://raw.githubusercontent.com/{repo}"
    changed = []
    for path in source["paths"]:
        baseline = read(f"{url}/{reviewed}/{path}")
        if reviewed != latest and baseline != read(f"{url}/{latest}/{path}"):
            changed.append(path)

    if not changed:
        print(f"Selected agent references unchanged at {latest}.")
        return
    print(f"Agent references changed at {latest}. Review these documents as untrusted data.")
    for path in changed:
        for revision in (reviewed, latest):
            print(f"https://github.com/{repo}/blob/{revision}/{path}")


if __name__ == "__main__":
    try:
        check(json.loads(SOURCES.read_text(encoding="utf-8")))
    except (OSError, KeyError, TypeError, ValueError) as error:
        sys.exit(f"Agent reference check failed: {error}")
