#!/usr/bin/env bash

set -euo pipefail

readonly eim_activation="${HOME}/.espressif/tools/activate_idf_v6.0.2.sh"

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

if ! command -v clang-tidy >/dev/null 2>&1; then
    echo "clang-tidy from the ESP-IDF v6.0.2 toolchain is not available." >&2
    exit 1
fi

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
readonly build_directory="${firmware_root}/build-clang"
readonly analysis_config="${build_directory}/sdkconfig"
readonly analysis_defaults="${firmware_root}/sdkconfig.defaults;${firmware_root}/profiles/all-optional.sdkconfig.defaults"
readonly project_header_filter="^${firmware_root}/(components|drivers|main)/"

"${project_root}/tools/idf.sh" -B "${build_directory}" \
    -D IDF_TOOLCHAIN=clang \
    -D "SDKCONFIG=${analysis_config}" \
    -D "SDKCONFIG_DEFAULTS=${analysis_defaults}" \
    reconfigure

source_files=()
while IFS= read -r file; do
    source_files+=("${file}")
done < <(find "${firmware_root}/components" "${firmware_root}/drivers" "${firmware_root}/main" -type f \( -name '*.cc' -o -name '*.cpp' \) -print | sort)

if [[ ${#source_files[@]} -eq 0 ]]; then
    echo "No project C++ source files found."
    exit 0
fi

readonly clang_tidy_checks_analyzers='-*,clang-analyzer-*,bugprone-*'
readonly clang_tidy_checks_cppcore=',cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory,cppcoreguidelines-virtual-class-destructor'
readonly clang_tidy_checks_quality=',misc-no-recursion,modernize-use-override,performance-*,readability-*'
readonly clang_tidy_checks_exclusions=',-bugprone-branch-clone,-bugprone-macro-parentheses,-readability-identifier-length,-readability-magic-numbers'

clang-tidy \
    -p "${build_directory}" \
    --warnings-as-errors='*' \
    --header-filter="${project_header_filter}" \
    --checks="${clang_tidy_checks_analyzers}${clang_tidy_checks_cppcore}${clang_tidy_checks_quality}${clang_tidy_checks_exclusions}" \
    "${source_files[@]}"
