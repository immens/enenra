#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mode="check"

usage() {
    echo "Usage: ./tools/check-context.sh [audit]" >&2
}

if [[ $# -gt 1 ]]; then
    usage
    exit 2
fi
if [[ $# -eq 1 ]]; then
    if [[ "$1" != "audit" ]]; then
        usage
        exit 2
    fi
    mode="audit"
fi

total_words=0

check_budget() {
    local relative_path="$1"
    local maximum_words="$2"
    local words

    words="$(wc -w < "${project_root}/${relative_path}" | tr -d ' ')"
    printf '%-12s %5d / %5d words\n' "${relative_path}" "${words}" "${maximum_words}"
    total_words=$((total_words + words))

    if (( words > maximum_words )); then
        echo "Context budget exceeded for ${relative_path}. Move history to docs/archive or update the budget intentionally." >&2
        return 1
    fi
}

check_budget "AGENTS.md" 1700
check_budget "STATUS.md" 650
check_budget "MEMORY.md" 1450
check_budget "PLAN.md" 1000

readonly maximum_total_words=4600
printf '%-12s %5d / %5d words\n' "total" "${total_words}" "${maximum_total_words}"

if (( total_words > maximum_total_words )); then
    echo "Combined live context budget exceeded. Move historical detail to docs/archive or update the budget intentionally." >&2
    exit 1
fi

if rg -q '^## Current implementation snapshot' "${project_root}/MEMORY.md"; then
    echo "MEMORY.md must not contain a fast-changing implementation snapshot; route current state to STATUS.md." >&2
    exit 1
fi

current_queue="$(awk '
    /^## Current work queue$/ { in_queue = 1; next }
    /^## / && in_queue { exit }
    in_queue { print }
' "${project_root}/PLAN.md")"

if printf '%s\n' "${current_queue}" | rg -q '\|[[:space:]]*`?complete(d)?`?[[:space:]]*\|'; then
    echo "PLAN.md current work queue contains a completed task; move completion evidence to docs/archive/." >&2
    exit 1
fi

in_progress_count="$(printf '%s\n' "${current_queue}" | rg -c '\|[[:space:]]*`?in_progress`?[[:space:]]*\|' || true)"
if (( in_progress_count > 1 )); then
    echo "PLAN.md current work queue has ${in_progress_count} in-progress tasks; exactly one bounded task is allowed." >&2
    exit 1
fi

python3 "${project_root}/tools/context-audit.py" "${mode}"
echo "Live context policy passed (${mode})."
