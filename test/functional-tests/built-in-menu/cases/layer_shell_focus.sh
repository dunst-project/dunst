#!/bin/bash
# shellcheck disable=SC1091,SC2016
# Verify keyboard navigation on a layer-shell Wayland compositor (headless sway).
set -euo pipefail
source "$(dirname "$0")/../lib/common.sh"

RESULT="$LOGDIR/layer_shell_tests.txt"
export RESULT

REQUIRED=(sway wtype wlrctl grim convert compare dbus-run-session)
for tool in "${REQUIRED[@]}"; do
        if ! command -v "$tool" >/dev/null 2>&1; then
                if [ "${REQUIRE_LAYER_SHELL:-0}" = "1" ]; then
                        printf 'FAIL\tmissing %s\n' "$tool" > "$RESULT"
                        echo "FAILED layer-shell test: missing $tool" >&2
                        exit 1
                fi
                printf 'SKIP\tmissing %s\n' "$tool" > "$RESULT"
                echo "SKIP layer-shell test: missing $tool" >&2
                exit 0
        fi
done

: > "$RESULT"
stop_dunst
rm -f "$WORKDIR/sway.pid"

cat > "$WORKDIR/layer.dunstrc" <<'CONFIG'
[global]
enable_menu = true
menu_key_navigation = true
mouse_left_click = none
font = Monospace 10
width = (400, 400)
height = (0, 300)
origin = top-right
frame_width = 3
corner_radius = 6
menu_frame_width = 1
menu_frame_color = "#e95420"
menu_bg_color = "#e9542026"
menu_fg_color = foreground

[urgency_normal]
background = "#2c001e"
foreground = "#f7f2ec"
frame_color = "#e95420"
timeout = 0
CONFIG

cat > "$WORKDIR/sway.conf" <<'CONFIG'
output * bg #224466 solid_color
CONFIG

export XDG_RUNTIME_DIR="$WORKDIR/wayland-xdg"
rm -rf "$XDG_RUNTIME_DIR"
mkdir -p "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
export WLR_BACKENDS=headless
export WLR_LIBINPUT_NO_DEVICES=1
export WLR_RENDERER=pixman
export WLR_HEADLESS_OUTPUTS=1

cleanup() {
        if [ -f "$WORKDIR/sway.pid" ]; then
                kill "$(cat "$WORKDIR/sway.pid")" 2>/dev/null || true
                rm -f "$WORKDIR/sway.pid"
        fi
        stop_dunst
        rm -rf "$XDG_RUNTIME_DIR"
}
trap cleanup EXIT

timeout 75 dbus-run-session -- bash -c '
        set -euo pipefail
        crop_trim() {
                local f="$1"
                convert "$f" -fuzz 2% -trim +repage "${f}.tmp.png" && mv "${f}.tmp.png" "$f"
        }
        focus_surface() {
                wlrctl pointer move -10000 -10000 || true
                sleep 0.2
                wlrctl pointer move 1100 70 || true
                sleep 0.2
                wlrctl pointer click left || true
                sleep 1.0
        }
        press_enter_until_output() {
                local file="$1"
                for _attempt in 1 2; do
                        wtype -k Return || true
                        for _ in $(seq 1 15); do
                                if [ -s "$file" ]; then return 0; fi
                                sleep 0.1
                        done
                        sleep 0.2
                done
                return 0
        }
        press_right_and_capture() {
                local before="$1" after="$2"
                local tmp="$WORKDIR/after_right_tmp.png"
                for _attempt in 1 2 3; do
                        wtype -k Right || true
                        sleep 0.5
                        grim "$tmp" 2>> "$WORKDIR/grim.log" || true
                        crop_trim "$tmp" 2>> "$WORKDIR/grim.log" || true
                        local diff
                        diff=$(compare -metric AE "$before" "$tmp" null: 2>&1 || true)
                        if [ "$diff" != "0" ]; then
                                mv "$tmp" "$after"
                                return 0
                        fi
                done
                cp "$tmp" "$after"
                return 0
        }

        sway --unsupported-gpu -c "$WORKDIR/sway.conf" > "$WORKDIR/sway.log" 2>&1 &
        SPID=$!
        printf "%s\n" "$SPID" > "$WORKDIR/sway.pid"
        sleep 2
        if ! kill -0 "$SPID" 2>/dev/null; then
                cat "$WORKDIR/sway.log" >&2
                exit 1
        fi
        export WAYLAND_DISPLAY=wayland-1

        # Single notification: click-to-focus, Right + Enter activates the second button.
        "$DUNST" -conf "$WORKDIR/layer.dunstrc" -verbosity debug \
                > "$WORKDIR/layer-dunst.log" 2>&1 &
        DPID=$!
        sleep 1
        "$DUNSTIFY" -t 0 -A "ok,OK" -A "cancel,Cancel" \
                "Keyboard focus" "Focus test" \
                > "$WORKDIR/layer-dunstify.log" 2>&1 &
        UPID=$!
        sleep 2
        grim "$OUT/24_keyboard_focus_before_wayland.png" 2> "$WORKDIR/grim.log" || true
        crop_trim "$OUT/24_keyboard_focus_before_wayland.png" 2>> "$WORKDIR/grim.log" || true

        focus_surface
        press_right_and_capture "$OUT/24_keyboard_focus_before_wayland.png" \
                "$OUT/25_keyboard_focus_after_right_wayland.png"
        press_enter_until_output "$WORKDIR/layer-dunstify.log"

        OUTPUT=$(cat "$WORKDIR/layer-dunstify.log")
        if [ "$OUTPUT" = "cancel" ]; then verdict=PASS; else verdict=FAIL; fi
        printf "%s\tlayer_shell_keyboard_focus\tRight+Return output=[%s]\n" \
                "$verdict" "$OUTPUT" >> "$RESULT"
        kill "$UPID" "$DPID" 2>/dev/null || true
        wait "$UPID" "$DPID" 2>/dev/null || true
        sleep 0.5

        # Two notifications: only the first notification owns menu keyboard focus.
        "$DUNST" -conf "$WORKDIR/layer.dunstrc" -verbosity debug \
                > "$WORKDIR/layer-multi-dunst.log" 2>&1 &
        DPID=$!
        sleep 1
        "$DUNSTIFY" -t 0 -A "a1,Action one" -A "a2,Action two" \
                "First notification" "Body one" \
                > "$WORKDIR/layer-n1.log" 2>&1 &
        U1=$!
        sleep 0.6
        "$DUNSTIFY" -t 0 -A "b1,Action B1" -A "b2,Action B2" \
                "Second notification" "Body two" \
                > "$WORKDIR/layer-n2.log" 2>&1 &
        U2=$!
        sleep 2
        grim "$OUT/26_keyboard_focus_two_notifications_before_wayland.png" \
                2>> "$WORKDIR/grim.log" || true
        crop_trim "$OUT/26_keyboard_focus_two_notifications_before_wayland.png" \
                2>> "$WORKDIR/grim.log" || true

        focus_surface
        press_right_and_capture "$OUT/26_keyboard_focus_two_notifications_before_wayland.png" \
                "$OUT/27_keyboard_focus_two_notifications_after_right_wayland.png"
        press_enter_until_output "$WORKDIR/layer-n1.log"

        O1=$(cat "$WORKDIR/layer-n1.log")
        O2=$(cat "$WORKDIR/layer-n2.log")
        if [ "$O1" = "a2" ] && [ -z "$O2" ]; then verdict=PASS; else verdict=FAIL; fi
        printf "%s\tlayer_shell_multi_notification\tfirst=[%s] second=[%s]\n" \
                "$verdict" "$O1" "$O2" >> "$RESULT"

        kill "$U1" "$U2" "$DPID" "$SPID" 2>/dev/null || true
        wait "$U1" "$U2" "$DPID" "$SPID" 2>/dev/null || true
'
