#!/usr/bin/env python3
"""Validate and summarize the bounded active Markdown context graph."""

from __future__ import annotations

import argparse
import os
import re
import sys
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
from urllib.parse import unquote


MAX_RESULTS = 10
LONG_LINE_COLUMNS = 300
MIN_DUPLICATE_CHARS = 160
LIVE_CONTEXT = ("AGENTS.md", "STATUS.md", "PLAN.md")
SKIPPED_DIRECTORIES = {
    ".git",
    ".idea",
    ".vscode",
    "managed_components",
    "node_modules",
    "dist",
}
LINK_PATTERN = re.compile(r"!?\[[^\]]*\]\(([^)]+)\)")


@dataclass(frozen=True)
class DocumentMetric:
    path: Path
    byte_count: int
    word_count: int
    long_line_count: int
    maximum_line_columns: int


def relative(path: Path, root: Path) -> str:
    return path.relative_to(root).as_posix()


def active_markdown_files(root: Path) -> list[Path]:
    files: list[Path] = []
    archive = root / "docs" / "archive"
    for directory, directory_names, file_names in os.walk(root):
        current = Path(directory)
        directory_names[:] = sorted(
            name
            for name in directory_names
            if name not in SKIPPED_DIRECTORIES and not name.startswith("build")
        )
        if current == archive or archive in current.parents:
            directory_names.clear()
            continue
        for name in sorted(file_names):
            if name.endswith(".md"):
                files.append(current / name)
    return sorted(files)


def markdown_lines_without_fences(text: str) -> list[tuple[int, str]]:
    result: list[tuple[int, str]] = []
    in_fence = False
    fence_marker = ""
    for line_number, line in enumerate(text.splitlines(), start=1):
        stripped = line.lstrip()
        if stripped.startswith("```") or stripped.startswith("~~~"):
            marker = stripped[:3]
            if not in_fence:
                in_fence = True
                fence_marker = marker
            elif marker == fence_marker:
                in_fence = False
                fence_marker = ""
            continue
        if not in_fence:
            result.append((line_number, line))
    return result


def document_metric(path: Path) -> DocumentMetric:
    data = path.read_bytes()
    text = data.decode("utf-8")
    lengths = [len(line) for line in text.splitlines()]
    return DocumentMetric(
        path=path,
        byte_count=len(data),
        word_count=len(text.split()),
        long_line_count=sum(length > LONG_LINE_COLUMNS for length in lengths),
        maximum_line_columns=max(lengths, default=0),
    )


def parse_link_target(raw_target: str) -> str:
    target = raw_target.strip()
    if target.startswith("<") and ">" in target:
        target = target[1 : target.index(">")]
    elif any(character.isspace() for character in target):
        target = target.split(maxsplit=1)[0]
    return unquote(target.split("#", maxsplit=1)[0].split("?", maxsplit=1)[0])


def broken_local_links(root: Path, files: list[Path]) -> tuple[int, list[tuple[Path, int, str]]]:
    link_count = 0
    broken: list[tuple[Path, int, str]] = []
    for path in files:
        text = path.read_text(encoding="utf-8")
        for line_number, line in markdown_lines_without_fences(text):
            for match in LINK_PATTERN.finditer(line):
                target = parse_link_target(match.group(1))
                if not target or "://" in target or target.startswith(("mailto:", "/")):
                    continue
                link_count += 1
                resolved = (path.parent / target).resolve()
                try:
                    resolved.relative_to(root)
                except ValueError:
                    broken.append((path, line_number, target))
                    continue
                if not resolved.exists():
                    broken.append((path, line_number, target))
    return link_count, broken


def duplicate_paragraphs(files: list[Path]) -> list[tuple[str, list[tuple[Path, int]]]]:
    occurrences: dict[str, list[tuple[Path, int]]] = defaultdict(list)
    previews: dict[str, str] = {}
    for path in files:
        paragraph: list[str] = []
        paragraph_start = 0

        def finish() -> None:
            nonlocal paragraph, paragraph_start
            if not paragraph:
                return
            stripped_lines = [line.strip() for line in paragraph if line.strip()]
            paragraph = []
            if not stripped_lines or all(line.startswith("|") for line in stripped_lines):
                return
            normalized = " ".join(" ".join(stripped_lines).split())
            if len(normalized) < MIN_DUPLICATE_CHARS:
                return
            occurrences[normalized].append((path, paragraph_start))
            previews.setdefault(normalized, normalized[:77] + ("..." if len(normalized) > 77 else ""))

        for line_number, line in markdown_lines_without_fences(path.read_text(encoding="utf-8")):
            if not line.strip():
                finish()
                continue
            if not paragraph:
                paragraph_start = line_number
            paragraph.append(line)
        finish()

    duplicates: list[tuple[str, list[tuple[Path, int]]]] = []
    for normalized, references in occurrences.items():
        if len({path for path, _ in references}) > 1:
            duplicates.append((previews[normalized], references))
    return sorted(duplicates, key=lambda item: (-len(item[1]), item[0]))


def validate(root: Path, files: list[Path]) -> int:
    link_count, broken = broken_local_links(root, files)
    if broken:
        print(f"Broken local Markdown links: {len(broken)}", file=sys.stderr)
        for path, line_number, target in broken[:MAX_RESULTS]:
            print(f"  {relative(path, root)}:{line_number}: {target}", file=sys.stderr)
        if len(broken) > MAX_RESULTS:
            print(f"  ... {len(broken) - MAX_RESULTS} more", file=sys.stderr)
        return 1
    print(f"Active Markdown links passed ({len(files)} documents, {link_count} local links).")
    return 0


def audit(root: Path, files: list[Path]) -> int:
    metrics = [document_metric(path) for path in files]
    total_bytes = sum(metric.byte_count for metric in metrics)
    total_words = sum(metric.word_count for metric in metrics)
    live_metrics = [document_metric(root / path) for path in LIVE_CONTEXT]
    print("Context audit (active Markdown; archives and generated trees excluded)")
    print(f"documents={len(metrics)} words={total_words} bytes={total_bytes}")
    print(
        "always_read="
        f"{sum(metric.word_count for metric in live_metrics)} words/"
        f"{sum(metric.byte_count for metric in live_metrics)} bytes"
    )

    print(f"largest_documents_top_{MAX_RESULTS}:")
    for metric in sorted(metrics, key=lambda item: (-item.byte_count, str(item.path)))[:MAX_RESULTS]:
        print(
            f"  {relative(metric.path, root)}: {metric.word_count} words, {metric.byte_count} bytes"
        )

    long_line_metrics = [metric for metric in metrics if metric.long_line_count > 0]
    print(
        f"long_lines_over_{LONG_LINE_COLUMNS}: "
        f"documents={len(long_line_metrics)} lines={sum(item.long_line_count for item in long_line_metrics)}"
    )
    for metric in sorted(
        long_line_metrics,
        key=lambda item: (-item.long_line_count, -item.maximum_line_columns, str(item.path)),
    )[:MAX_RESULTS]:
        print(
            f"  {relative(metric.path, root)}: count={metric.long_line_count} "
            f"max={metric.maximum_line_columns}"
        )

    duplicates = duplicate_paragraphs(files)
    print(f"exact_duplicate_prose_candidates: {len(duplicates)}")
    for preview, references in duplicates[:MAX_RESULTS]:
        locations = ", ".join(
            f"{relative(path, root)}:{line_number}" for path, line_number in references[:4]
        )
        if len(references) > 4:
            locations += f", +{len(references) - 4} more"
        print(f'  "{preview}" -> {locations}')

    status = validate(root, files)
    print(
        "manual_review_required: semantic ownership/conflicts, useful routing, justified long rows, "
        "and archive/split decisions"
    )
    return status


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("check", "audit"), nargs="?", default="check")
    arguments = parser.parse_args()
    root = Path(__file__).resolve().parent.parent
    files = active_markdown_files(root)
    if arguments.mode == "audit":
        return audit(root, files)
    return validate(root, files)


if __name__ == "__main__":
    raise SystemExit(main())
