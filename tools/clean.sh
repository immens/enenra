#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"

if [[ $# -ne 0 ]]; then
    echo "Usage: ./tools/clean.sh" >&2
    exit 2
fi

clean_idf_tree() {
    local build_directory="$1"
    local allow_partial="${2:-false}"

    if [[ ! -d "${build_directory}" ]]; then
        return
    fi
    if [[ -z "$(find "${build_directory}" -mindepth 1 -maxdepth 1 -print -quit)" ]]; then
        return
    fi
    if [[ ! -f "${build_directory}/CMakeCache.txt" ]]; then
        if [[ "${allow_partial}" == true ]]; then
            # A failed configure cannot be handled by idf.py fullclean. This fallback is used only for
            # explicitly enumerated repository build roots, never for a discovered/wildcard path.
            cmake -E remove_directory "${build_directory}"
            return
        fi
        echo "Refusing to clean non-empty unrecognized ESP-IDF tree: ${build_directory}" >&2
        exit 1
    fi
    "${project_root}/tools/idf.sh" -B "${build_directory}" fullclean
}

clean_cmake_objects() {
    local build_directory="$1"

    if [[ -f "${build_directory}/CMakeCache.txt" ]]; then
        cmake --build "${build_directory}" --target clean --parallel
    elif [[ -d "${build_directory}" ]] &&
        [[ -n "$(find "${build_directory}" -mindepth 1 -maxdepth 1 -print -quit)" ]]; then
        echo "Refusing to clean non-empty unrecognized CMake tree: ${build_directory}" >&2
        exit 1
    fi
}

clean_idf_tree "${firmware_root}/build" true
rm -f -- "${firmware_root}/sdkconfig" "${firmware_root}/sdkconfig.old"
clean_idf_tree "${firmware_root}/build-clang" true
clean_idf_tree "${project_root}/build-profile-default" true
clean_idf_tree "${project_root}/build-profile-no-sensors" true
clean_idf_tree "${project_root}/build-profile-protected-storage" true
clean_idf_tree "${project_root}/build-profile-all-optional" true

while IFS= read -r build_directory; do
    clean_idf_tree "${build_directory}"
done < <(find "${project_root}" -mindepth 1 -maxdepth 1 -type d -name 'build-debug-*' -print | sort)

clean_cmake_objects "${project_root}/build-host"
clean_cmake_objects "${project_root}/build-host-sanitized"

# This directory contains only reproducibly generated Web distribution and embedded C++ output.
cmake -E remove_directory "${project_root}/build-web-assets"
cmake -E remove_directory "${firmware_root}/web/build-design-tokens"
cmake -E remove_directory "${firmware_root}/web/build-icons"
# Standalone export documented for future display consumers; contains only generator output.
cmake -E remove_directory "${project_root}/build-design-tokens"
cmake -E remove_directory "${project_root}/build-icons"
cmake -E remove_directory "${project_root}/build-display-simulator"

echo "Maintained build outputs cleaned."
