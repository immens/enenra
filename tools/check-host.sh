#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly eim_activation="${HOME}/.espressif/tools/activate_idf_v6.0.3.sh"
mode="normal"
verbose=false
mode_was_set=false
host_log=""
preserve_host_log=false

usage() {
    cat <<'EOF'
Usage: ./tools/check-host.sh [normal|sanitized] [--verbose]

  normal      Build and run the host CTest suite.
  sanitized   Run the same suite with AddressSanitizer and
              UndefinedBehaviorSanitizer enabled.
  --verbose   Stream native CMake, Ninja, and CTest output.
EOF
}

for argument in "$@"; do
    case "${argument}" in
        normal | sanitized)
            if [[ "${mode_was_set}" == true ]]; then
                usage >&2
                exit 2
            fi
            mode="${argument}"
            mode_was_set=true
            ;;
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
done

case "${mode}" in
    normal)
        readonly build_directory="${project_root}/build-host"
        readonly sanitizer_flag="OFF"
        ;;
    sanitized)
        readonly build_directory="${project_root}/build-host-sanitized"
        readonly sanitizer_flag="ON"
        ;;
    *)
        usage >&2
        exit 2
        ;;
esac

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

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake is not available. Install it as documented in README.md." >&2
    exit 1
fi

cleanup() {
    if [[ -n "${host_log}" && "${preserve_host_log}" == false ]]; then
        rm -f -- "${host_log}"
    fi
}
trap cleanup EXIT

run_host_command() {
    local status
    if [[ "${verbose}" == true ]]; then
        "$@"
        return
    fi
    if [[ -z "${host_log}" ]]; then
        host_log="$(mktemp "${TMPDIR:-/tmp}/enenra-host.XXXXXX")"
    fi
    if "$@" >> "${host_log}" 2>&1; then
        return
    else
        status=$?
    fi
    echo "Host ${mode} check failed (${status})." >&2
    echo "--- Last 120 lines ---" >&2
    tail -n 120 "${host_log}" >&2
    echo "--- Complete log: ${host_log} ---" >&2
    preserve_host_log=true
    return "${status}"
}

run_host_command cmake \
    -S "${project_root}/firmware/tests/host" \
    -B "${build_directory}" \
    -G Ninja \
    -D "ENENRA_HOST_SANITIZERS=${sanitizer_flag}"
run_host_command cmake --build "${build_directory}" --parallel

if [[ "${mode}" == sanitized ]]; then
    readonly asan_options="${ASAN_OPTIONS:+${ASAN_OPTIONS}:}halt_on_error=1"
    readonly ubsan_options="${UBSAN_OPTIONS:+${UBSAN_OPTIONS}:}halt_on_error=1:print_stacktrace=1"
    run_host_command env ASAN_OPTIONS="${asan_options}" UBSAN_OPTIONS="${ubsan_options}" \
        ctest --test-dir "${build_directory}" --output-on-failure --parallel
else
    run_host_command ctest --test-dir "${build_directory}" --output-on-failure --parallel
fi

if [[ "${verbose}" == false ]]; then
    test_count="$(awk '/100% tests passed/{print $NF}' "${host_log}")"
    if [[ -z "${test_count}" ]]; then
        test_count="unknown"
    fi
    echo "Host tests passed (${mode}, ${test_count} tests)."
fi
