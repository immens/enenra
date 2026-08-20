#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"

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

check_budget "AGENTS.md" 1800
check_budget "STATUS.md" 1200
check_budget "MEMORY.md" 1500
check_budget "PLAN.md" 1500

readonly maximum_total_words=5000
printf '%-12s %5d / %5d words\n' "total" "${total_words}" "${maximum_total_words}"

if (( total_words > maximum_total_words )); then
    echo "Combined live context budget exceeded. Move historical detail to docs/archive or update the budget intentionally." >&2
    exit 1
fi

echo "Live context budgets passed."
