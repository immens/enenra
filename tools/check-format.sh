#!/usr/bin/env bash

set -euo pipefail

readonly eim_activation="${HOME}/.espressif/tools/activate_idf_v6.0.2.sh"
readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"

if [[ -f "${eim_activation}" ]]; then
    idf_tool_path=""
    while IFS='=' read -r key value; do
        case "${key}" in
            PATH)
                idf_tool_path="${value}"
                ;;
            SYSTEM_PATH)
                ;;
            [A-Z0-9_]*)
                export "${key}=${value}"
                ;;
        esac
    done < <("${eim_activation}" -e)
    export PATH="${IDF_PATH}/tools:${idf_tool_path}:${PATH}"
fi

if ! command -v clang-format >/dev/null 2>&1; then
    echo "clang-format from the ESP-IDF v6.0.2 toolchain is not available." >&2
    exit 1
fi

source_files=()
while IFS= read -r file; do
    source_files+=("${file}")
done < <(find "${firmware_root}/core" "${firmware_root}/shared" \
    "${firmware_root}/services" "${firmware_root}/presentation" \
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
