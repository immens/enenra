#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
readonly simulator_root="${project_root}/firmware/ui_simulator"
readonly build_directory="${project_root}/build-display-simulator"
readonly lvgl_source="${project_root}/firmware/managed_components/lvgl__lvgl"
action="${1:-build}"
if [[ $# -gt 0 ]]; then
    shift
fi

if { [[ "${action}" == build || "${action}" == clean ]] && [[ $# -gt 0 ]]; } ||
    [[ "${action}" != build && "${action}" != run && "${action}" != capture && "${action}" != clean ]]; then
    echo "Usage: ./tools/display-simulator.sh [build|run|capture|clean] [simulator arguments for run/capture]" >&2
    exit 2
fi

if [[ "${action}" == clean ]]; then
    cmake -E remove_directory "${build_directory}"
    echo "Display simulator build output cleaned."
    exit 0
fi

if ! command -v pkg-config >/dev/null 2>&1 || ! pkg-config --exists sdl2; then
    echo "SDL2 development files and pkg-config are required." >&2
    echo "macOS: brew install sdl2 pkgconf" >&2
    echo "Debian/Ubuntu: sudo apt install libsdl2-dev pkg-config" >&2
    exit 1
fi
if [[ ! -f "${lvgl_source}/lvgl.h" ]]; then
    echo "Pinned LVGL source is absent; run ./tools/idf.sh reconfigure first." >&2
    exit 1
fi

run_logged() {
    local stage="$1"
    shift
    local stage_log
    stage_log="$(mktemp "${TMPDIR:-/tmp}/enenra-display-simulator.XXXXXX")"
    local status=0
    if "$@" > "${stage_log}" 2>&1; then
        rm -f -- "${stage_log}"
        echo "Display simulator ${stage} passed."
        return
    else
        status=$?
    fi
    echo "Display simulator ${stage} failed (${status})." >&2
    tail -n 80 "${stage_log}" >&2
    echo "Complete log: ${stage_log}" >&2
    exit "${status}"
}

run_logged configure cmake -S "${simulator_root}" -B "${build_directory}" \
    -DLVGL_SOURCE_DIR="${lvgl_source}"
run_logged build cmake --build "${build_directory}" --parallel

if [[ "${action}" == run ]]; then
    exec "${build_directory}/enenra-display-simulator" "$@"
fi
if [[ "${action}" == capture ]]; then
    readonly screenshot="${build_directory}/enenra-display-simulator.bmp"
    "${build_directory}/enenra-display-simulator" --screenshot "${screenshot}" "$@"
    echo "Display simulator capture written to ${screenshot}."
fi
