#!/bin/bash
# Build and test the built-in action menu inside Docker.
#
# Single entry point:
#   ./run.sh          build the image and run the complete test suite
#   ./run.sh --help   show usage
if [ -z "${BASH_VERSION:-}" ]; then
        exec bash "$0" "$@"
fi
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../.." && pwd)"
IMAGE="${DOCKER_IMAGE:-dunst-functional-test}"
BASE_IMAGE="${DOCKER_BASE_IMAGE:-ubuntu:24.04}"
APT_MIRROR="${DOCKER_APT_MIRROR:-http://archive.ubuntu.com/ubuntu}"
APT_SECURITY_MIRROR="${DOCKER_APT_SECURITY_MIRROR:-http://security.ubuntu.com/ubuntu}"
RESULTS_DIR="${RESULTS_DIR:-$REPO_ROOT/test-results/built-in-menu}"
WORKDIR="${WORKDIR:-$RESULTS_DIR/work}"
OUT="${OUT:-$RESULTS_DIR/screenshots}"
LOGDIR="${LOGDIR:-$RESULTS_DIR/logs}"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 1)}"

export RESULTS_DIR WORKDIR OUT LOGDIR
export PYTHONDONTWRITEBYTECODE=1

usage() {
        cat <<'EOF'
Usage: run.sh [--docker] [--help]

Build the Docker image and run the complete test suite inside it:
clean strict build, unit tests, install test, valgrind, meson build/test
matrix, X11 functional tests and Wayland layer-shell tests.

  --docker      Run the Docker test suite (default)
  --help        Show this help

Environment:
  DOCKER_BASE_IMAGE           Base image (default: ubuntu:24.04)
  DOCKER_IMAGE                Test image name (default: dunst-functional-test)
  DOCKER_APT_MIRROR           Ubuntu archive mirror used in the image
  DOCKER_APT_SECURITY_MIRROR  Ubuntu security mirror used in the image
  RESULTS_DIR                 Output root (default: test-results/built-in-menu)
EOF
}

run_logged() {
        local desc="$1"
        local log="$2"
        shift 2
        echo "== $desc =="
        if ! "$@" >"$log" 2>&1; then
                echo "FAILED: $desc (log: $log)" >&2
                tail -n 40 "$log" >&2 || true
                exit 1
        fi
}

validate_functional_outputs() {
        local base_shots=(
                01_enable_menu_false
                02_two_actions
                03_three_actions_long_ellipsis
                04_five_actions_two_rows
                05_fifteen_actions_five_rows
                06_sixteen_actions_fallback
                07_progress_bar_with_menu
                08_icon_top_with_menu
                09_icon_left_with_menu
                10_stacked_notifications
                11_custom_colors
                12_bg_foreground_fg_frame
                13_rounded_corners
                14_proportional_font_unicode
                15_scale_2_hidpi
                16_single_action_full_width
                17_no_frame
                18_max_per_row_2
                19_no_actions
                20_low_urgency
                21_height_limit_fallback
                22_corner_radius_clamped
                23_transparent_bg
                24_keyboard_focus_before
                25_keyboard_focus_after_right
                26_keyboard_focus_two_notifications_before
                27_keyboard_focus_two_notifications_after_right
        )
        local backend name shot
        for backend in x11 wayland; do
                for name in "${base_shots[@]}"; do
                        shot="$OUT/${name}_${backend}.png"
                        if [ ! -s "$shot" ]; then
                                echo "FAILED: missing screenshot: $shot" >&2
                                exit 1
                        fi
                done
        done

        local results="$LOGDIR/click_tests.txt"
        local passed=0
        if [ -f "$results" ]; then
                passed=$(grep -c '^PASS' "$results" || true)
        fi
        if [ ! -f "$results" ] || grep -q '^FAIL' "$results" || [ "$passed" -ne 8 ]; then
                echo "FAILED: click hit tests did not all pass ($passed/8)" >&2
                if [ -f "$results" ]; then
                        cat "$results" >&2
                fi
                exit 1
        fi

        results="$LOGDIR/layer_shell_tests.txt"
        if [ ! -f "$results" ]; then
                echo "FAILED: layer-shell test results missing" >&2
                exit 1
        fi
        if grep -q '^FAIL' "$results"; then
                echo "FAILED: layer-shell tests failed" >&2
                cat "$results" >&2
                exit 1
        fi
        if grep -q '^SKIP' "$results"; then
                echo "FAILED: layer-shell tests skipped in required mode" >&2
                cat "$results" >&2
                exit 1
        fi
        passed=$(grep -c '^PASS' "$results" || true)
        if [ "$passed" -ne 2 ]; then
                echo "FAILED: layer-shell tests did not all pass ($passed/2)" >&2
                cat "$results" >&2
                exit 1
        fi

        results="$LOGDIR/x11_keyboard_tests.txt"
        if [ ! -f "$results" ]; then
                echo "FAILED: X11 keyboard test results missing" >&2
                exit 1
        fi
        if grep -q '^FAIL' "$results"; then
                echo "FAILED: X11 keyboard tests failed" >&2
                cat "$results" >&2
                exit 1
        fi
        passed=$(grep -c '^PASS' "$results" || true)
        if [ "$passed" -ne 3 ]; then
                echo "FAILED: X11 keyboard tests did not all pass ($passed/3)" >&2
                cat "$results" >&2
                exit 1
        fi

        results="$LOGDIR/pointer_button_tests.txt"
        if [ ! -f "$results" ]; then
                echo "FAILED: pointer button test results missing" >&2
                exit 1
        fi
        if grep -q '^FAIL' "$results"; then
                echo "FAILED: pointer button tests failed" >&2
                cat "$results" >&2
                exit 1
        fi
        passed=$(grep -c '^PASS' "$results" || true)
        if [ "$passed" -ne 3 ]; then
                echo "FAILED: pointer button tests did not all pass ($passed/3)" >&2
                cat "$results" >&2
                exit 1
        fi
}

run_functional_tests() {
        local cases=(
                layout_screenshots:x11
                layout_screenshots:wayland
                stacked_notifications:x11
                stacked_notifications:wayland
                hidpi_screenshot:x11
                hidpi_screenshot:wayland
                click_hit_tests:
                pointer_buttons:
                x11_keyboard_focus:
                layer_shell_focus:
        )
        local entry name backend log
        for entry in "${cases[@]}"; do
                name="${entry%%:*}"
                backend="${entry#*:}"
                if [ -n "$backend" ]; then
                        log="$LOGDIR/${name}_${backend}.log"
                        run_logged "Functional: $name ($backend)" "$log" \
                                "$SCRIPT_DIR/cases/$name.sh" "$backend"
                else
                        log="$LOGDIR/${name}.log"
                        run_logged "Functional: $name" "$log" \
                                "$SCRIPT_DIR/cases/$name.sh"
                fi
        done
        validate_functional_outputs
}

run_suite() {
        rm -rf "$OUT" "$LOGDIR"
        rm -f "$RESULTS_DIR/index.html"
        mkdir -p "$WORKDIR" "$OUT" "$LOGDIR"
        rm -rf "$WORKDIR/builds"
        cd "$REPO_ROOT"

        if ! command -v make >/dev/null 2>&1; then
                echo "error: make is required inside the test image" >&2
                exit 1
        fi

        make clean > "$LOGDIR/clean.log" 2>&1 || true
        run_logged "Strict build" "$LOGDIR/build_werror.log" \
                make -j"$JOBS" EXTRA_CFLAGS="-Werror" all dunstify test/test
        run_logged "Unit tests" "$LOGDIR/make_test.log" \
                "$REPO_ROOT/test/test" -v
        run_logged "Install/uninstall test" "$LOGDIR/install_test.log" \
                ./test/test-install.sh

        if command -v valgrind >/dev/null 2>&1; then
                run_logged "Valgrind" "$LOGDIR/valgrind_test.log" \
                        make -j"$JOBS" EXTRA_CFLAGS="-Werror" test-valgrind
        else
                echo "SKIP: valgrind not installed" \
                        > "$LOGDIR/valgrind_test.log"
        fi

        if command -v meson >/dev/null 2>&1 && command -v ninja >/dev/null 2>&1; then
                local variant
                for variant in both x11only waylandonly; do
                        local args=()
                        case "$variant" in
                                both) ;;
                                x11only) args=(-Dwayland=disabled -Dx11=enabled) ;;
                                waylandonly) args=(-Dx11=disabled -Dwayland=enabled) ;;
                        esac
                        local builddir="$WORKDIR/builds/$variant"
                        run_logged "Meson setup ($variant)" \
                                "$LOGDIR/meson_setup_$variant.log" \
                                meson setup "$builddir" "${args[@]}"
                        run_logged "Meson build ($variant)" \
                                "$LOGDIR/meson_build_$variant.log" \
                                meson compile -C "$builddir"
                        run_logged "Meson test ($variant)" \
                                "$LOGDIR/meson_test_$variant.log" \
                                meson test -C "$builddir" --print-errorlogs
                done
        else
                local variant
                for variant in both x11only waylandonly; do
                        echo "SKIP: meson/ninja not installed" \
                                > "$LOGDIR/meson_test_$variant.log"
                done
        fi

        grep -RInP "\b(malloc|calloc|free)\s*\(" \
                --include="*.c" --include="*.h" src \
                > "$LOGDIR/g_malloc.log" 2>&1 || true

        run_functional_tests
        echo "== Summary =="
        run_logged "HTML summary" "$LOGDIR/summary.log" \
                python3 "$SCRIPT_DIR/lib/make_summary.py"
}

run_docker() {
        if ! command -v docker >/dev/null 2>&1; then
                echo "error: docker is required" >&2
                exit 1
        fi

        mkdir -p "$RESULTS_DIR"
        docker build -t "$IMAGE" \
                --build-arg "BASE_IMAGE=$BASE_IMAGE" \
                --build-arg "APT_MIRROR=$APT_MIRROR" \
                --build-arg "APT_SECURITY_MIRROR=$APT_SECURITY_MIRROR" \
                -f "$SCRIPT_DIR/Dockerfile" "$SCRIPT_DIR"

        docker run --rm \
                -v "$REPO_ROOT:/src:ro" \
                -v "$RESULTS_DIR:/results" \
                -e "HOST_UID=$(id -u)" \
                -e "HOST_GID=$(id -g)" \
                -e "RESULTS_DIR=/results" \
                -e "REQUIRE_LAYER_SHELL=1" \
                -e "DUNST_IN_CONTAINER=1" \
                "$IMAGE" bash -lc '
set -euo pipefail
HOST_UID="${HOST_UID:-0}"
HOST_GID="${HOST_GID:-0}"
cleanup() {
        rm -rf /results/work
        chown -R "$HOST_UID:$HOST_GID" /results 2>/dev/null || true
}
trap cleanup EXIT
rm -rf /results/logs /results/screenshots /results/work /results/index.html
mkdir -p /work
tar -C /src --exclude=.git --exclude=test-results --exclude=__pycache__ -cf - . | tar -C /work -xf -
cd /work
./test/functional-tests/built-in-menu/run.sh
'

        echo "Docker-based test suite passed."
}

# Internal entry point used only inside the Docker container.
if [ "${DUNST_IN_CONTAINER:-0}" = "1" ]; then
        run_suite
        exit 0
fi

case "${1:-}" in
        ""|--docker) ;;
        --help|-h) usage; exit 0 ;;
        *)
                echo "error: unknown option: $1" >&2
                usage >&2
                exit 2
                ;;
esac
if [ "$#" -gt 1 ]; then
        echo "error: too many arguments" >&2
        usage >&2
        exit 2
fi

run_docker
