#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
source "${project_root}/tools/idf-environment.sh"
readonly firmware_root="${project_root}/firmware"

if [[ -f "${eim_activation}" ]]; then
    activate_pinned_idf
fi

if ! command -v clang-format >/dev/null 2>&1; then
    echo "clang-format from the ESP-IDF v${enenra_sdk_version} toolchain is not available." >&2
    exit 1
fi

source_files=()
while IFS= read -r file; do
    source_files+=("${file}")
done < <(find "${firmware_root}/core" "${firmware_root}/shared" \
    "${firmware_root}/services" "${firmware_root}/presentation" "${firmware_root}/evaluators" \
    "${firmware_root}/drivers" "${firmware_root}/main" "${firmware_root}/tests" -type f \
    -not -path '*/tests/host/third_party/*' \
    -not -path "${firmware_root}/drivers/sgp4x/vendor/*" \
    \( -name '*.c' -o -name '*.cc' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' \) \
    -print | sort)

if [[ ${#source_files[@]} -eq 0 ]]; then
    echo "No C or C++ source files found."
    exit 0
fi

clang-format --dry-run --Werror "${source_files[@]}"
