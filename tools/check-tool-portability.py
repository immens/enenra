#!/usr/bin/env python3
"""Reject common macOS/Linux portability hazards in repository shell tools."""

from pathlib import Path
import re


TOOLS_ROOT = Path(__file__).resolve().parent
MKTEMP_CALL = re.compile(r'\bmktemp(?:\s+-d)?\s+"([^"]+)"')
FORBIDDEN = (
    (re.compile(r"\bshasum\b"), "use Python hashlib instead of the macOS-oriented shasum command"),
    (re.compile(r"\bsha256sum\b"), "use Python hashlib instead of the GNU-oriented sha256sum command"),
    (re.compile(r"\bnproc\b"), "use a tool-native automatic job count or a portable Python probe"),
    (re.compile(r"\breadlink\s+-f\b"), "readlink -f is not available on the maintained macOS host"),
    (re.compile(r"\brealpath\b"), "use repository-relative paths or Python pathlib"),
    (re.compile(r"\bstat\s+-(?:c|f)\b"), "GNU and BSD stat use incompatible flags; use Python pathlib"),
    (re.compile(r"\bsed\s+-i\b"), "GNU and BSD sed -i use incompatible arguments"),
    (re.compile(r"\bgrep\s+-P\b"), "BSD grep does not provide the GNU -P option"),
    (re.compile(r"\bfind\b[^\n]*\s-printf\b"), "BSD find does not provide the GNU -printf primary"),
    (re.compile(r"\bdate\s+[^\n]*%N"), "BSD date does not provide GNU nanosecond formatting"),
)


def main() -> int:
    failures: list[str] = []
    shell_scripts = sorted(TOOLS_ROOT.glob("*.sh"))
    for path in shell_scripts:
        for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
            if "mktemp" in line:
                match = MKTEMP_CALL.search(line)
                if match is None:
                    failures.append(
                        f"{path.name}:{line_number}: keep mktemp on one literal, quoted template for portability checking"
                    )
                else:
                    template = match.group(1)
                    if "${TMPDIR:-/tmp}/" not in template:
                        failures.append(
                            f"{path.name}:{line_number}: mktemp must honor TMPDIR with a /tmp fallback"
                        )
                    if not template.endswith("XXXXXX"):
                        failures.append(
                            f"{path.name}:{line_number}: mktemp template must end in XXXXXX for BSD and GNU mktemp"
                        )
            stripped = line.lstrip()
            if stripped.startswith("#"):
                continue
            for pattern, guidance in FORBIDDEN:
                if pattern.search(line):
                    failures.append(f"{path.name}:{line_number}: {guidance}")

    if failures:
        print("Tool portability check failed:")
        for failure in failures:
            print(f"- {failure}")
        return 1

    print(f"Tool portability checks passed ({len(shell_scripts)} shell scripts).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
