#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
readonly project_root
readonly firmware_root="${project_root}/firmware"
readonly managed_components="${firmware_root}/managed_components"

dry_run=false
case "$#:${1:-}" in
    0:) ;;
    1:--dry-run) dry_run=true ;;
    1:--help | 1:-h) echo "Usage: ./tools/clean.sh [--dry-run]"; exit 0 ;;
    *) echo "Usage: ./tools/clean.sh [--dry-run]" >&2; exit 2 ;;
esac

remove_generated() {
    local target="$1"
    local parent="${target%/*}"

    if [[ ! -e "${target}" && ! -L "${target}" ]]; then
        return
    fi
    if [[ "$(cd -- "${parent}" && pwd -P)" != "${parent}" ]]; then
        printf 'Refusing to clean through a symlink: %s\n' "${target}" >&2
        return 1
    fi
    if [[ ! -L "${target}" && ( -e "${target}/CMakeLists.txt" || -e "${target}/.git" || -e "${target}/.svn" ) ]]; then
        printf 'Refusing to clean a source directory: %s\n' "${target}" >&2
        return 1
    fi

    if [[ "${dry_run}" == true ]]; then
        printf '%s\n' "${target}"
    elif [[ "${target}" == "${managed_components}" && -d "${target}" && ! -L "${target}" ]]; then
        # Reuse the fullclean hook's hash checks for downloaded components.
        "${project_root}/tools/idf.sh" remove_managed_components
    else
        rm -rf -- "${target}"
    fi
}

is_project_build() {
    local build_directory="$1"
    local cache="${build_directory}/CMakeCache.txt"

    [[ ! -L "${build_directory}" && -f "${cache}" && ! -L "${cache}" ]] &&
        grep -Fqx -e "CMAKE_HOME_DIRECTORY:INTERNAL=${firmware_root}" \
            -e "CMAKE_HOME_DIRECTORY:INTERNAL=${firmware_root}/tests/host" \
            -e "CMAKE_HOME_DIRECTORY:INTERNAL=${firmware_root}/ui_simulator" "${cache}"
}

shopt -s nullglob
for target in "${project_root}"/{build,build-*,cmake-build-*,out} "${firmware_root}"/{build,build-*,cmake-build-*,out}; do
    case "${target}" in
        "${firmware_root}"/build | "${firmware_root}"/build-clang | \
        "${project_root}"/build-host | "${project_root}"/build-host-sanitized | \
        "${project_root}"/build-profile-default | "${project_root}"/build-profile-no-sensors | \
        "${project_root}"/build-profile-protected-storage | "${project_root}"/build-profile-all-optional | \
        "${project_root}"/build-web-assets | "${project_root}"/build-design-tokens | \
        "${project_root}"/build-icons | "${project_root}"/build-display-simulator) ;;
        "${project_root}"/build-sdk-*)
            [[ "${target##*/}" =~ ^build-sdk-[0-9]+\.[0-9]+\.[0-9]+\.[[:alnum:]]{6}$ && ! -L "${target}" ]] &&
                is_project_build "${target}/build" || continue
            ;;
        *) is_project_build "${target}" || continue ;;
    esac
    remove_generated "${target}"
done

for target in "${firmware_root}"/web/{build-design-tokens,build-icons,dist,node_modules} \
    "${firmware_root}/presentation/icons/node_modules" "${project_root}"/tools/{__pycache__,tests/__pycache__} \
    "${managed_components}"; do
    remove_generated "${target}"
done

for target in "${firmware_root}"/sdkconfig{,.old}; do
    if [[ -f "${target}" || -L "${target}" ]]; then
        remove_generated "${target}"
    fi
done

if [[ "${dry_run}" == false ]]; then
    echo "Project build outputs and local dependencies cleaned."
fi
