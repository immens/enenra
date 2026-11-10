#!/usr/bin/env bash

set -euo pipefail

readonly eim_activation="${HOME}/.espressif/tools/activate_idf_v6.0.3.sh"
verbose=false
analysis_log=""
preserve_analysis_log=false

usage() {
    cat <<'EOF'
Usage: ./tools/check-static.sh [--verbose]

  --verbose  Stream ESP-IDF configure and run-clang-tidy output. By default, success is one line; failure
             prints a bounded tail and preserves the complete temporary log.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi
case "${1:-}" in
    "") ;;
    --verbose)
        verbose=true
        ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        usage >&2
        exit 2
        ;;
esac

cleanup() {
    if [[ -n "${analysis_log}" && "${preserve_analysis_log}" == false ]]; then
        rm -f -- "${analysis_log}"
    fi
}
trap cleanup EXIT

run_analysis_command() {
    if [[ "${verbose}" == true ]]; then
        "$@"
    else
        "$@" >> "${analysis_log}" 2>&1
    fi
}

report_failure() {
    local stage="$1"
    local status="$2"

    echo "Clang-Tidy ${stage} failed (${status})." >&2
    if [[ "${verbose}" == true ]]; then
        return
    fi
    echo "--- Last 120 lines ---" >&2
    tail -n 120 "${analysis_log}" >&2
    echo "--- Complete log: ${analysis_log} ---" >&2
    preserve_analysis_log=true
}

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

if ! command -v clang-tidy >/dev/null 2>&1 || ! command -v run-clang-tidy >/dev/null 2>&1; then
    echo "clang-tidy/run-clang-tidy from the ESP-IDF v6.0.3 toolchain is not available." >&2
    exit 1
fi

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
readonly build_directory="${firmware_root}/build-clang"
readonly analysis_config="${build_directory}/sdkconfig"
readonly analysis_defaults="${firmware_root}/sdkconfig.defaults;${firmware_root}/sdkconfig.debug.defaults;${firmware_root}/profiles/protected-storage.sdkconfig.defaults"
readonly project_header_filter="^${firmware_root}/(core|shared|services|presentation|drivers|main)/"
readonly project_source_filter="${project_header_filter}.*\\.(cc|cpp)$"
readonly clang_tidy_jobs="${ENENRA_CLANG_TIDY_JOBS:-0}"

if ! [[ "${clang_tidy_jobs}" =~ ^[0-9]+$ ]]; then
    echo "ENENRA_CLANG_TIDY_JOBS must be a non-negative integer (0 selects all logical CPUs)." >&2
    exit 2
fi

readonly source_count="$(find "${firmware_root}/core" "${firmware_root}/shared" \
    "${firmware_root}/services" "${firmware_root}/presentation" \
    "${firmware_root}/drivers" "${firmware_root}/main" \
    -type f \( -name '*.cc' -o -name '*.cpp' \) -print | wc -l | tr -d ' ')"
if [[ "${source_count}" == 0 ]]; then
    echo "No project C++ source files found."
    exit 0
fi

if [[ "${verbose}" == false ]]; then
    analysis_log="$(mktemp "${TMPDIR:-/tmp}/enenra-clang-tidy.XXXXXX")"
fi

if run_analysis_command "${project_root}/tools/idf.sh" -B "${build_directory}" \
    -D IDF_TOOLCHAIN=clang \
    -D "SDKCONFIG=${analysis_config}" \
    -D "SDKCONFIG_DEFAULTS=${analysis_defaults}" \
    -D "ENENRA_DIAGNOSTIC_LOG_TAGS=all" \
    reconfigure; then
    :
else
    status=$?
    report_failure "configure" "${status}"
    exit "${status}"
fi

if ! rg -q '^CONFIG_BOOTLOADER_LOG_LEVEL_WARN=y$' "${analysis_config}" ||
    ! rg -q '^CONFIG_LOG_DEFAULT_LEVEL_WARN=y$' "${analysis_config}" ||
    ! rg -q '^CONFIG_LOG_MAXIMUM_LEVEL_DEBUG=y$' "${analysis_config}" ||
    ! rg -q '^CONFIG_LOG_DYNAMIC_LEVEL_CONTROL=y$' "${analysis_config}" ||
    ! rg -q '^CONFIG_LOG_TAG_LEVEL_IMPL_LINKED_LIST=y$' "${analysis_config}"; then
    echo "Clang-Tidy profile does not retain the selected project DEBUG logging contract." >&2
    exit 1
fi

# clang-tidy consumes the compilation database without invoking normal object dependencies. Materialize
# generated headers required by project translation units before analysis, while avoiding a duplicate target build.
if run_analysis_command cmake --build "${build_directory}" \
    --target enenra_display_tokens enenra_display_icons --parallel; then
    :
else
    status=$?
    report_failure "generated prerequisites" "${status}"
    exit "${status}"
fi

readonly clang_tidy_checks_analyzers='-*,clang-analyzer-*,bugprone-*'
readonly clang_tidy_checks_cppcore=',cppcoreguidelines-no-malloc,cppcoreguidelines-owning-memory,cppcoreguidelines-virtual-class-destructor'
readonly clang_tidy_checks_quality=',misc-no-recursion,modernize-use-override,performance-*,readability-*'
readonly clang_tidy_checks_exclusions=',-bugprone-branch-clone,-bugprone-macro-parentheses,-readability-identifier-length,-readability-magic-numbers'

if run_analysis_command run-clang-tidy \
    -p "${build_directory}" \
    -j "${clang_tidy_jobs}" \
    -quiet \
    -warnings-as-errors='*' \
    -header-filter="${project_header_filter}" \
    -source-filter="${project_source_filter}" \
    -checks="${clang_tidy_checks_analyzers}${clang_tidy_checks_cppcore}${clang_tidy_checks_quality}${clang_tidy_checks_exclusions}"; then
    :
else
    status=$?
    report_failure "analysis" "${status}"
    exit "${status}"
fi

if [[ "${verbose}" == false ]]; then
    jobs_label="${clang_tidy_jobs}"
    if [[ "${clang_tidy_jobs}" == 0 ]]; then
        jobs_label="auto"
    fi
    echo "Clang-Tidy passed (${source_count} files, jobs=${jobs_label})."
fi
