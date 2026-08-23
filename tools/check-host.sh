#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly eim_activation="${HOME}/.espressif/tools/activate_idf_v6.0.2.sh"
readonly mode="${1:-normal}"

usage() {
    cat <<'EOF'
Usage: ./tools/check-host.sh [normal|sanitized]

  normal      Build and run the host CTest suite.
  sanitized   Run the same suite with AddressSanitizer and
              UndefinedBehaviorSanitizer enabled.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi

case "${mode}" in
    normal)
        readonly build_directory="${project_root}/build-host"
        readonly sanitizer_flag="OFF"
        ;;
    sanitized)
        readonly build_directory="${project_root}/build-host-sanitized"
        readonly sanitizer_flag="ON"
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

cmake --fresh \
    -S "${project_root}/firmware/tests/host" \
    -B "${build_directory}" \
    -G Ninja \
    -D "ENENRA_HOST_SANITIZERS=${sanitizer_flag}"
cmake --build "${build_directory}" --parallel

if [[ "${mode}" == sanitized ]]; then
    readonly asan_options="${ASAN_OPTIONS:+${ASAN_OPTIONS}:}halt_on_error=1"
    readonly ubsan_options="${UBSAN_OPTIONS:+${UBSAN_OPTIONS}:}halt_on_error=1:print_stacktrace=1"
    ASAN_OPTIONS="${asan_options}" UBSAN_OPTIONS="${ubsan_options}" \
        ctest --test-dir "${build_directory}" --output-on-failure --parallel
else
    ctest --test-dir "${build_directory}" --output-on-failure --parallel
fi
