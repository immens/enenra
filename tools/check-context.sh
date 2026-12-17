#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
source "${project_root}/tools/require-ripgrep.sh"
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

report_size() {
    local name="$1" words="$2" budget="$3"
    printf '%-12s %5d / %5d words\n' "${name}" "${words}" "${budget}"
    if (( words * 100 >= budget * 85 )); then
        echo "Context warning: ${name} uses ${words}/${budget} words. Review for stale or repeated content." >&2
    fi
}

total_words=0
check_budget() {
    local relative_path="$1"
    local maximum_words="$2"
    local words

    words="$(wc -w < "${project_root}/${relative_path}" | tr -d ' ')"
    report_size "${relative_path}" "${words}" "${maximum_words}"
    total_words=$((total_words + words))
}

check_budget "AGENTS.md" 1700
check_budget "STATUS.md" 650
check_budget "MEMORY.md" 1450
check_budget "PLAN.md" 1000

report_size "total" "${total_words}" 4600

if rg -q '^## Current implementation snapshot' "${project_root}/MEMORY.md"; then
    echo "MEMORY.md must not contain a fast-changing implementation snapshot; route current state to STATUS.md." >&2
    exit 1
elif [[ $? -ne 1 ]]; then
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
elif [[ $? -ne 1 ]]; then
    exit 1
fi

in_progress_count="$(printf '%s\n' "${current_queue}" | rg -c '\|[[:space:]]*`?in_progress`?[[:space:]]*\|' || [[ $? -eq 1 ]])"
if (( in_progress_count > 1 )); then
    echo "PLAN.md current work queue has ${in_progress_count} in-progress tasks; exactly one bounded task is allowed." >&2
    exit 1
fi

python3 "${project_root}/tools/context-audit.py" "${mode}"
echo "Live context policy passed (${mode})."
