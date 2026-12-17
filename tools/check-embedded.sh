#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
source "${project_root}/tools/require-ripgrep.sh"
readonly firmware_root="${project_root}/firmware"

production_files=()
while IFS= read -r file; do
    production_files+=("${file}")
done < <(find "${firmware_root}/core" "${firmware_root}/shared" \
    "${firmware_root}/services" "${firmware_root}/presentation" \
    "${firmware_root}/drivers" "${firmware_root}/main" -type f \
    \( -name '*.c' -o -name '*.cc' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
    -print | sort)

if [[ ${#production_files[@]} -eq 0 ]]; then
    echo "No project production source files found." >&2
    exit 1
fi

if find "${firmware_root}/core" "${firmware_root}/shared" "${firmware_root}/services" \
    "${firmware_root}/presentation" "${firmware_root}/drivers" "${firmware_root}/main" \
    "${firmware_root}/tests" -type f -name '*.hpp' -print -quit | grep -q .; then
    echo "Project headers must use the .h extension:" >&2
    find "${firmware_root}/core" "${firmware_root}/shared" "${firmware_root}/services" \
        "${firmware_root}/presentation" "${firmware_root}/drivers" "${firmware_root}/main" \
        "${firmware_root}/tests" -type f -name '*.hpp' -print >&2
    exit 1
fi

readonly forbidden_allocation_pattern='\b(new|delete)\b|\b(malloc|calloc|realloc|free)\s*\(|\bheap_caps_(malloc|calloc|realloc|free)\s*\('
readonly forbidden_stl_sequence_pattern='std::(basic_string|string|wstring|u8string|u16string|u32string|vector|deque|list|forward_list)\b'
readonly forbidden_stl_associative_pattern='std::(map|multimap|set|multiset|unordered_map|unordered_set)\b'
readonly forbidden_stl_owner_pattern='std::(function|shared_ptr|unique_ptr|make_shared|make_unique)\b'
readonly forbidden_task_pattern='\bxTaskCreate(PinnedToCore)?\s*\('
readonly forbidden_rtos_pattern='\bx(Queue|Semaphore|Timer|EventGroup|StreamBuffer|MessageBuffer)Create(?![A-Za-z0-9_]*Static)[A-Za-z0-9_]*\s*\('
readonly forbidden_stl_pattern="${forbidden_stl_sequence_pattern}|${forbidden_stl_associative_pattern}|${forbidden_stl_owner_pattern}"
readonly forbidden_language_pattern="${forbidden_allocation_pattern}|${forbidden_stl_pattern}"
readonly forbidden_pattern="${forbidden_language_pattern}|${forbidden_task_pattern}|${forbidden_rtos_pattern}"
readonly forbidden_runtime_type_pattern='\bdynamic_cast\s*<|\btypeid\s*\('
readonly forbidden_irreversible_security_pattern='\b(nvs_flash_generate_keys(_v2)?|esp_efuse_(write|set_key|write_key|write_keys))\s*\('

# Skip only the matched comment, literal or deleted declaration. Code on the same line still counts.
# \x27 is a single quote. A digit separator in 1'000 is not a character literal.
readonly ignore_cpp='(?x:
    //[^\n]* | /\*(?s:.*?)\*/
  | R"([^()\\\s]{0,16})\((?s:.*?)\)\1"
  | "(?:\\[\s\S]|[^"\\\n])*"
  | (?<!\w)(?:u8|[uUL])?\x27(?:\\[\s\S]|[^\x27\\\n])+\x27
  | =\s*delete\s*;
)(*SKIP)(*FAIL)'

reject_matches() {
    if rg -n --multiline --pcre2 "${ignore_cpp}|$1" "${production_files[@]}"; then
        echo "$2" >&2
        return 1
    else
        # Only status 1 means no matches. Propagate search errors.
        [[ $? -eq 1 ]]
    fi
}

reject_matches "${forbidden_pattern}" "Use fixed storage for production code."
reject_matches "${forbidden_runtime_type_pattern}" "Use static dispatch or a narrow interface without RTTI."
reject_matches "${forbidden_irreversible_security_pattern}" "Provisioning requires explicit owner action."

documentation_failed=false
while IFS= read -r header; do
    if ! rg -q '^/// @file$' "${header}" || ! rg -q '^/// @brief .+' "${header}"; then
        echo "Missing @file/@brief documentation in ${header}" >&2
        documentation_failed=true
    fi
done < <(find "${firmware_root}/core" "${firmware_root}/shared" \
    "${firmware_root}/services" "${firmware_root}/presentation" \
    "${firmware_root}/drivers" "${firmware_root}/main" -type f -name '*.h' \
    -not -path "${firmware_root}/drivers/sgp4x/vendor/*" -print | sort)

if [[ "${documentation_failed}" == true ]]; then
    exit 1
fi

python3 "${project_root}/tools/check-driver-integration.py"

echo "Embedded source policy checks passed."
