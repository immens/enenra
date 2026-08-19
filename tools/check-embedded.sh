#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"

production_files=()
while IFS= read -r file; do
    production_files+=("${file}")
done < <(find "${project_root}/components" "${project_root}/drivers" "${project_root}/main" \
    -type f \( -name '*.c' -o -name '*.cc' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
    -print | sort)

if [[ ${#production_files[@]} -eq 0 ]]; then
    echo "No project production source files found." >&2
    exit 1
fi

if find "${project_root}/components" "${project_root}/drivers" "${project_root}/main" \
    "${project_root}/tests" -type f -name '*.hpp' -print -quit | grep -q .; then
    echo "Project headers must use the .h extension:" >&2
    find "${project_root}/components" "${project_root}/drivers" "${project_root}/main" \
        "${project_root}/tests" -type f -name '*.hpp' -print >&2
    exit 1
fi

readonly forbidden_pattern='\b(new|delete)\b|\b(malloc|calloc|realloc|free)\s*\(|\bheap_caps_(malloc|calloc|realloc|free)\s*\(|std::(basic_string|string|wstring|u8string|u16string|u32string|vector|deque|list|forward_list|map|multimap|set|multiset|unordered_map|unordered_set|function|shared_ptr|unique_ptr|make_shared|make_unique)\b|\bxTaskCreate(PinnedToCore)?\s*\(|\bx(Queue|Semaphore|Timer|EventGroup|StreamBuffer|MessageBuffer)Create(?![A-Za-z0-9_]*Static)[A-Za-z0-9_]*\s*\('
readonly forbidden_runtime_type_pattern='\bdynamic_cast\s*<|\btypeid\s*\('

if rg -n --pcre2 "${forbidden_pattern}" "${production_files[@]}"; then
    echo "Project production code violates the allocation-free embedded policy." >&2
    echo "Use fixed storage or document and approve a narrow exception before implementation." >&2
    exit 1
fi

if rg -n --pcre2 "${forbidden_runtime_type_pattern}" "${production_files[@]}"; then
    echo "Project production code violates the runtime type-dispatch policy." >&2
    echo "Use a narrow virtual contract, tagged value, or compile-time dispatch without RTTI." >&2
    exit 1
fi

documentation_failed=false
while IFS= read -r header; do
    if ! rg -q '^/// @file$' "${header}" || ! rg -q '^/// @brief .+' "${header}"; then
        echo "Missing @file/@brief documentation in ${header}" >&2
        documentation_failed=true
    fi
done < <(find "${project_root}/components" "${project_root}/drivers" "${project_root}/main" \
    -type f -name '*.h' -print | sort)

if [[ "${documentation_failed}" == true ]]; then
    exit 1
fi

python3 "${project_root}/tools/check-driver-integration.py"

echo "Embedded source policy checks passed."
