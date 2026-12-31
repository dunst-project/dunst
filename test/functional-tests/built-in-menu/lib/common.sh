#!/bin/bash
# Shared environment setup for the built-in action menu functional tests.

LIB_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
TEST_DIR="$(cd "$LIB_DIR/.." && pwd)"
REPO_ROOT="$(cd "$TEST_DIR/../../.." && pwd)"
BASE_CONFIG="$TEST_DIR/configs/base.dunstrc"

DUNST="${DUNST:-$REPO_ROOT/dunst}"
DUNSTIFY="${DUNSTIFY:-$REPO_ROOT/dunstify}"
RESULTS_DIR="${RESULTS_DIR:-$REPO_ROOT/test-results/built-in-menu}"
WORKDIR="${WORKDIR:-$RESULTS_DIR/work}"
OUT="${OUT:-$RESULTS_DIR/screenshots}"
LOGDIR="${LOGDIR:-$RESULTS_DIR/logs}"
LOG="${LOG:-$LOGDIR/geometry.tsv}"

export DISPLAY="${DISPLAY:-:99}"
export LANG=C.UTF-8
export LC_ALL=C.UTF-8
export DUNST DUNSTIFY WORKDIR OUT LOGDIR LOG LIB_DIR TEST_DIR REPO_ROOT BASE_CONFIG
export PYTHONDONTWRITEBYTECODE=1

mkdir -p "$WORKDIR" "$OUT" "$LOGDIR"

if [ ! -x "$DUNST" ]; then
        echo "error: dunst binary not found at $DUNST (build it first or set DUNST)" >&2
        exit 1
fi
if [ ! -x "$DUNSTIFY" ]; then
        echo "error: dunstify binary not found at $DUNSTIFY (build it first or set DUNSTIFY)" >&2
        exit 1
fi

require_cmd() {
        if ! command -v "$1" >/dev/null 2>&1; then
                echo "error: required command not found: $1" >&2
                exit 1
        fi
}

for required_cmd in Xvfb dbus-run-session xdotool import python3; do
        require_cmd "$required_cmd"
done

make_config() {
        local out="$1"
        shift
        python3 "$LIB_DIR/make_config.py" "$BASE_CONFIG" "$out" "$@"
}

start_xvfb() {
        local dpi="${1:-96}"
        pkill -f "Xvfb $DISPLAY" 2>/dev/null || true
        sleep 0.3
        Xvfb "$DISPLAY" -screen 0 1920x1080x24 -dpi "$dpi" >"$WORKDIR/xvfb.log" 2>&1 &
        for _ in $(seq 1 50); do
                if xdotool getdisplaygeometry >/dev/null 2>&1; then
                        return 0
                fi
                sleep 0.1
        done
        echo "error: Xvfb did not start on $DISPLAY" >&2
        return 1
}

stop_xvfb() {
        pkill -f "Xvfb $DISPLAY" 2>/dev/null || true
}

stop_dunst() {
        pkill -f "$DUNST" 2>/dev/null || true
}

reset_geometry() {
        printf "name\tkind\tX\tY\tW\tH\n" > "$LOG"
}

ensure_geometry() {
        [ -f "$LOG" ] || reset_geometry
}

SWAY_PID=""

start_sway() {
        local scale="${1:-1}"
        export XDG_RUNTIME_DIR="$WORKDIR/wayland-xdg"
        rm -rf "$XDG_RUNTIME_DIR"
        mkdir -p "$XDG_RUNTIME_DIR"
        chmod 700 "$XDG_RUNTIME_DIR"
        export WLR_BACKENDS=headless
        export WLR_LIBINPUT_NO_DEVICES=1
        export WLR_RENDERER=pixman
        export WLR_HEADLESS_OUTPUTS=1
        {
                printf 'output * bg #224466 solid_color\n'
                if [ "$scale" != "1" ]; then
                        printf 'output HEADLESS-1 scale %s\n' "$scale"
                fi
        } > "$WORKDIR/sway-layout.conf"
        sway --unsupported-gpu -c "$WORKDIR/sway-layout.conf" \
                > "$WORKDIR/sway.log" 2>&1 &
        SWAY_PID=$!
        printf '%s\n' "$SWAY_PID" > "$WORKDIR/sway.pid"
        export WAYLAND_DISPLAY=wayland-1
        for _ in $(seq 1 50); do
                if [ -S "$XDG_RUNTIME_DIR/wayland-1" ]; then
                        break
                fi
                sleep 0.1
        done
        if [ ! -S "$XDG_RUNTIME_DIR/wayland-1" ]; then
                echo "error: sway did not start" >&2
                return 1
        fi
        sleep 1
}

stop_sway() {
        if [ -n "${SWAY_PID:-}" ]; then
                kill "$SWAY_PID" 2>/dev/null || true
                wait "$SWAY_PID" 2>/dev/null || true
                SWAY_PID=""
        fi
        rm -f "$WORKDIR/sway.pid"
        rm -rf "$WORKDIR/wayland-xdg"
}

capture_wayland_screenshot() {
        local outfile="$1"
        local raw="$WORKDIR/grim_full.png"
        grim "$raw"
        convert "$raw" -fuzz 2% -trim +repage "$outfile"
        rm -f "$raw"
}
