#!/usr/bin/env python3
"""Reuse successful Enenra translation units with the pinned run-clang-tidy driver."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from functools import lru_cache
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import sys


def fingerprints(rows, arguments, jobs):
    """Scan current includes before every lookup, including generated and SDK headers."""
    @lru_cache(maxsize=None)
    def digest(path):
        return hashlib.sha256(path.read_bytes()).digest()

    base = hashlib.sha256(json.dumps(arguments).encode())
    base.update(digest(Path(__file__)))
    compiler = shutil.which("clang++")
    for binary in (compiler, shutil.which("clang-tidy"), shutil.which("run-clang-tidy")):
        if not binary:
            raise ValueError("toolchain not found")
        base.update(digest(Path(binary)))

    # Local configuration can inject extra compiler arguments outside the database.
    parents = {p for row in rows for p in Path(row["file"]).parents}
    if any((p / ".clang-tidy").is_file() for p in parents):
        raise ValueError("external .clang-tidy configuration")

    def scan(row):
        source = row["file"]
        directory = Path(row["directory"])
        args = shlex.split(row["command"])
        if args[0] != compiler or args[-4] != "-o" or args[-2:] != ["-c", source]:
            raise ValueError("unexpected ESP-Clang command")

        # Clang-Tidy enables the analyzer macro. Hash raw files to retain NOLINT comments.
        # Plain -M suppresses diagnostics, including the time macros that prevent reuse.
        command = args[:-4] + ["-D__clang_analyzer__=1", "-Werror=date-time", "-E", "-o", os.devnull,
                               "-MD", "-MT", "_", "-MF", "-", source]
        deps = subprocess.check_output(command, cwd=directory, text=True, stderr=subprocess.PIPE)
        deps = deps.replace("\\\n", " ")
        if not deps.startswith("_:") or "\\" in deps or "$" in deps:
            raise ValueError("unrecognized dependency paths")
        paths = deps[2:].split()
        if source not in paths:
            raise ValueError("missing source dependency")

        key = base.copy()
        key.update(json.dumps(row, sort_keys=True).encode())
        for arg in args:
            if arg.startswith("@"):
                flags = directory / arg[1:]
                if b"@" in flags.read_bytes():
                    raise ValueError("nested response file")
                key.update(digest(flags))
        for name in paths:
            key.update(os.fsencode(name) + b"\0" + digest(directory / name))
        return source, key.hexdigest()

    with ThreadPoolExecutor(max_workers=jobs or os.cpu_count()) as pool:
        return dict(pool.map(scan, rows))


def run_tidy(command, count):
    # The pinned driver can return zero on cancellation. Require its last progress record.
    complete = False
    with subprocess.Popen(command, stdout=subprocess.PIPE, text=True) as runner:
        for line in runner.stdout:
            print(line, end="", flush=True)
            if line.startswith(f"[{count}/{count}]["):
                complete = True
    if not runner.returncode and not complete:
        sys.exit(f"Clang-Tidy did not finish all {count} checks.")
    return runner.returncode


def main(arguments):
    # The LLVM driver uses single-dash options, including -header-filter.
    parser = argparse.ArgumentParser(add_help=False, allow_abbrev=False)
    parser.add_argument("-p", type=Path, required=True)
    parser.add_argument("-j", type=int, required=True)
    parser.add_argument("-source-filter", required=True)
    parser.add_argument("-header-filter", required=True)
    parser.add_argument("-checks", required=True)
    parser.add_argument("-warnings-as-errors", required=True)
    parser.add_argument("-quiet", action="store_true")
    options = parser.parse_args(arguments)
    runner = ["run-clang-tidy", *arguments]
    stamp = options.p / "clang-tidy.passed"
    database = options.p / "compile_commands.json"
    commands = database.read_bytes()
    matches = re.compile(options.source_filter).match
    selected = []
    for row in json.loads(commands):
        name = os.path.abspath(os.path.join(row["directory"], row["file"]))
        if matches(name):
            selected.append((name, row))
    rows = dict(selected)
    if not rows:
        sys.exit("Clang-Tidy selected no project sources.")

    try:
        if len(rows) != len(selected) or any(row["file"] != name for name, row in selected):
            raise ValueError("ambiguous compilation database")
        keys = fingerprints(rows.values(), arguments, options.j)
        passed = set(stamp.read_bytes().splitlines()) if stamp.exists() else set()
    except (OSError, ValueError, KeyError, IndexError, subprocess.CalledProcessError) as error:
        print(f"Clang-Tidy cache unavailable ({type(error).__name__}), running all checks.", flush=True)
        result = run_tidy(runner, len(rows))
        if not result:
            print("Clang-Tidy passed (full analysis, cache unavailable).")
        return result

    changed = [name for name, key in keys.items() if key.encode() not in passed]
    if changed:
        # Keep the native scheduler and diagnostics. Only publish a complete successful set.
        result = run_tidy(runner + ["^" + re.escape(name) + "$" for name in changed], len(changed))
        if result:
            return result
        # A local edit during analysis must never certify the pre-edit source.
        verified = fingerprints([rows[name] for name in changed], arguments, options.j)
        if commands != database.read_bytes() or any(verified[name] != keys[name] for name in changed):
            sys.exit("Clang-Tidy inputs changed during analysis. Retry the check.")
        stamp.write_text("".join(key + "\n" for key in keys.values()), encoding="ascii")
    print(f"Clang-Tidy passed ({len(changed)} checked, {len(keys) - len(changed)} reused).")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
