#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mode="quick"
verbose=false
metrics=false
clean_requested=false
mode_was_set=false
check_log=""
preserve_check_log=false
stage_count=0
total_stage_ms=0
total_captured_bytes=0
gate_started_ms=0

usage() {
    cat <<'EOF'
Usage: ./tools/check.sh [quick|full] [--clean] [--verbose] [--metrics]

  quick   Host tests, formatting, embedded/context policy, shell syntax, and diff checks.
  full    Run quick checks, ASan/UBSan, Clang-Tidy, reproducible Web assets, an incremental
          ordinary target build, and fingerprint-selected profile validation.
  --clean Clean maintained outputs and force fresh target/profile validation. Valid only with full.
  --verbose
          Stream native child-process output. By default, successful stages produce one line; a failed
          stage prints a bounded tail and preserves its complete temporary log.
  --metrics
          Add per-stage and total elapsed time. In concise mode, also report child-output bytes captured
          instead of being forwarded to the terminal or AI context.
EOF
}

for argument in "$@"; do
    case "${argument}" in
        quick | full)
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
        --metrics)
            metrics=true
            ;;
        --clean)
            clean_requested=true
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

if [[ "${clean_requested}" == true && "${mode}" != full ]]; then
    echo "--clean is valid only with the full gate." >&2
    exit 2
fi

monotonic_ms() {
    python3 -c 'import time; print(time.monotonic_ns() // 1000000)'
}

if [[ "${metrics}" == true ]]; then
    gate_started_ms="$(monotonic_ms)"
fi

cleanup() {
    if [[ -n "${check_log}" && "${preserve_check_log}" == false ]]; then
        rm -f -- "${check_log}"
    fi
}
trap cleanup EXIT

run_step() {
    local label="$1"
    local status
    local started_ms=0
    local elapsed_ms=0
    local captured_bytes=0
    local initial_log_bytes=0
    shift

    if [[ "${metrics}" == true ]]; then
        started_ms="$(monotonic_ms)"
    fi

    if [[ "${verbose}" == true ]]; then
        echo "==> ${label}"
        if "$@"; then
            status=0
        else
            status=$?
        fi
        if [[ "${metrics}" == true ]]; then
            elapsed_ms=$(( $(monotonic_ms) - started_ms ))
            stage_count=$((stage_count + 1))
            total_stage_ms=$((total_stage_ms + elapsed_ms))
            echo "<== ${label}: status=${status} elapsed=${elapsed_ms}ms output=streamed"
        fi
        return "${status}"
    fi

    if [[ -z "${check_log}" ]]; then
        check_log="$(mktemp "${TMPDIR:-/tmp}/enenra-check.XXXXXX")"
    fi
    {
        printf 'stage: %s\ncommand:' "${label}"
        printf ' %q' "$@"
        printf '\n\n'
    } > "${check_log}"
    if [[ "${metrics}" == true ]]; then
        initial_log_bytes="$(wc -c < "${check_log}" | tr -d ' ')"
    fi

    printf '%-42s' "${label}"
    if "$@" >> "${check_log}" 2>&1; then
        status=0
        if [[ "${metrics}" == true ]]; then
            elapsed_ms=$(( $(monotonic_ms) - started_ms ))
            captured_bytes=$(( $(wc -c < "${check_log}" | tr -d ' ') - initial_log_bytes ))
            stage_count=$((stage_count + 1))
            total_stage_ms=$((total_stage_ms + elapsed_ms))
            total_captured_bytes=$((total_captured_bytes + captured_bytes))
            echo "PASS (${elapsed_ms}ms, ${captured_bytes} B captured)"
        else
            echo "PASS"
        fi
        return
    else
        status=$?
    fi

    if [[ "${metrics}" == true ]]; then
        elapsed_ms=$(( $(monotonic_ms) - started_ms ))
        captured_bytes=$(( $(wc -c < "${check_log}" | tr -d ' ') - initial_log_bytes ))
        stage_count=$((stage_count + 1))
        total_stage_ms=$((total_stage_ms + elapsed_ms))
        total_captured_bytes=$((total_captured_bytes + captured_bytes))
        echo "FAIL (${status}; ${elapsed_ms}ms, ${captured_bytes} B captured)"
    else
        echo "FAIL (${status})"
    fi
    echo "--- Last 120 lines of ${label} ---" >&2
    tail -n 120 "${check_log}" >&2
    echo "--- Complete log: ${check_log} ---" >&2
    preserve_check_log=true
    return "${status}"
}

run_shell_syntax_check() {
    local file
    local -a shell_files=()
    while IFS= read -r file; do
        shell_files+=("${file}")
    done < <(find "${project_root}/tools" -maxdepth 1 -type f -name '*.sh' -print | sort)

    if [[ ${#shell_files[@]} -eq 0 ]]; then
        echo "No repository shell scripts found." >&2
        return 1
    fi

    for file in "${shell_files[@]}"; do
        bash -n "${file}" || return 1
    done
}

run_quick() {
    run_step "Host tests" "${project_root}/tools/check-host.sh" normal
    run_step "Formatting" "${project_root}/tools/check-format.sh"
    run_step "Embedded policy" "${project_root}/tools/check-embedded.sh"
    run_step "Context policy" "${project_root}/tools/check-context.sh"
    run_step "Tool portability" python3 "${project_root}/tools/check-tool-portability.py"
    run_step "Python tool tests" python3 -m unittest discover -s "${project_root}/tools/tests" -p 'test_*.py'
    run_step "Shell syntax" run_shell_syntax_check
    run_step "Patch whitespace" git -C "${project_root}" diff --check
}

case "${mode}" in
    quick)
        run_quick
        ;;
    full)
        if [[ "${clean_requested}" == true ]]; then
            run_step "Generated-output cleanup" "${project_root}/tools/clean.sh"
        fi
        run_quick
        run_step "Sanitized host tests" "${project_root}/tools/check-host.sh" sanitized
        run_step "Clang-Tidy" "${project_root}/tools/check-static.sh"
        run_step "Reproducible Web assets" "${project_root}/tools/check-web-assets.sh"
        run_step "Ordinary target" "${project_root}/tools/idf.sh" build
        if [[ "${clean_requested}" == true ]]; then
            run_step "Protected-storage target" "${project_root}/tools/check-protected-target.sh" clean
            run_step "Driver/OLED target profiles" "${project_root}/tools/check-build-profiles.sh" measure
        else
            run_step "Protected-storage target" "${project_root}/tools/check-protected-target.sh" auto
            run_step "Driver/OLED target profiles" "${project_root}/tools/check-build-profiles.sh" auto
        fi
        ;;
esac

if [[ "${mode}" == full && "${verbose}" == false ]]; then
    printf 'Images: default=%s B, protected-storage=%s B, no-sensors=%s B\n' \
        "$(wc -c < "${project_root}/firmware/build/enenra.bin" | tr -d ' ')" \
        "$(wc -c < "${project_root}/build-profile-protected-storage/enenra.bin" | tr -d ' ')" \
        "$(wc -c < "${project_root}/build-profile-no-sensors/enenra.bin" | tr -d ' ')"
fi
if [[ "${metrics}" == true ]]; then
    gate_elapsed_ms=$(( $(monotonic_ms) - gate_started_ms ))
    if [[ "${verbose}" == true ]]; then
        printf 'Metrics: stages=%d stage_elapsed=%dms gate_elapsed=%dms output=streamed\n' \
            "${stage_count}" "${total_stage_ms}" "${gate_elapsed_ms}"
    else
        printf 'Metrics: stages=%d stage_elapsed=%dms gate_elapsed=%dms captured_output=%d B\n' \
            "${stage_count}" "${total_stage_ms}" "${gate_elapsed_ms}" "${total_captured_bytes}"
    fi
fi
echo "Repository checks passed (${mode})."
