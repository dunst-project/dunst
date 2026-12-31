#!/bin/bash
# shellcheck disable=SC1091,SC2016
# Verify built-in menu keyboard navigation on X11 after focusing the window.
set -euo pipefail
source "$(dirname "$0")/../lib/common.sh"

RESULT="$LOGDIR/x11_keyboard_tests.txt"
export RESULT
: > "$RESULT"

stop_dunst
start_xvfb 96
trap 'stop_dunst; stop_xvfb' EXIT

make_config "$WORKDIR/config.x11key" \
        "mouse_left_click=none" "menu_key_navigation=true" \
        "menu_max_per_row=3"

dbus-run-session -- bash -c '
        set -euo pipefail

        wait_for_output() {
                local file="$1"
                for _ in $(seq 1 25); do
                        if [ -s "$file" ]; then return 0; fi
                        sleep 0.1
                done
                return 0
        }
        send_keys() {
                local key
                for key in "$@"; do
                        xdotool key --clearmodifiers "$key"
                        sleep 0.2
                done
        }
        click_body_for_focus() {
                eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
                xdotool mousemove $((X + WIDTH / 2)) $((Y + 25)) click 1
                sleep 0.5
        }
        start_dunst() {
                "$DUNST" -conf "$WORKDIR/config.x11key" -verbosity debug \
                        > "$WORKDIR/x11key_dunst.log" 2>&1 &
                DPID=$!
                sleep 0.8
        }
        stop_inner_dunst() {
                kill "$UPID" "$DPID" 2>/dev/null || true
                wait "$UPID" "$DPID" 2>/dev/null || true
                sleep 0.4
        }

        # Arrow keys in all four directions plus KP_Enter: starting at action 0,
        # Right/Down/Left/Up returns to action 0 before KP_Enter activates it.
        start_dunst
        "$DUNSTIFY" -t 0 \
                -A "a0,Action zero" -A "a1,Action one" -A "a2,Action two" \
                -A "a3,Action three" -A "a4,Action four" -A "a5,Action five" \
                "X11 arrows" "Keyboard navigation test" \
                > "$WORKDIR/x11key_arrows.log" 2>&1 &
        UPID=$!
        sleep 1.2
        click_body_for_focus
        send_keys Right Down Left Up KP_Enter
        wait_for_output "$WORKDIR/x11key_arrows.log"
        OUTPUT=$(cat "$WORKDIR/x11key_arrows.log")
        if [ "$OUTPUT" = "a0" ]; then verdict=PASS; else verdict=FAIL; fi
        printf "%s\tx11_arrows_kp_enter\tRight+Down+Left+Up+KP_Enter output=[%s]\n" \
                "$verdict" "$OUTPUT" >> "$RESULT"
        stop_inner_dunst

        # Return activates the focused action.
        start_dunst
        "$DUNSTIFY" -t 0 -A "ok,OK" -A "cancel,Cancel" \
                "Keyboard focus" "Focus test" \
                > "$WORKDIR/x11key_return.log" 2>&1 &
        UPID=$!
        sleep 1.2
        eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
        import -window root -crop "${WIDTH}x${HEIGHT}+${X}+${Y}" +repage \
                "$OUT/24_keyboard_focus_before_x11.png"
        xdotool mousemove $((X + WIDTH / 2)) $((Y + 25)) click 1
        sleep 0.5
        send_keys Right
        sleep 0.3
        import -window root -crop "${WIDTH}x${HEIGHT}+${X}+${Y}" +repage \
                "$OUT/25_keyboard_focus_after_right_x11.png"
        send_keys Return
        wait_for_output "$WORKDIR/x11key_return.log"
        OUTPUT=$(cat "$WORKDIR/x11key_return.log")
        if [ "$OUTPUT" = "cancel" ]; then verdict=PASS; else verdict=FAIL; fi
        printf "%s\tx11_return_key\tRight+Return output=[%s]\n" \
                "$verdict" "$OUTPUT" >> "$RESULT"
        stop_inner_dunst

        # With two notifications, only the first notification menu owns focus.
        start_dunst
        "$DUNSTIFY" -t 0 -A "a1,Action one" -A "a2,Action two" \
                "First notification" "Body one" \
                > "$WORKDIR/x11key_n1.log" 2>&1 &
        U1=$!
        sleep 0.5
        "$DUNSTIFY" -t 0 -A "b1,Action B1" -A "b2,Action B2" \
                "Second notification" "Body two" \
                > "$WORKDIR/x11key_n2.log" 2>&1 &
        U2=$!
        sleep 1.2
        eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
        import -window root -crop "${WIDTH}x${HEIGHT}+${X}+${Y}" +repage \
                "$OUT/26_keyboard_focus_two_notifications_before_x11.png"
        xdotool mousemove $((X + WIDTH / 2)) $((Y + 25)) click 1
        sleep 0.5
        send_keys Right
        sleep 0.3
        import -window root -crop "${WIDTH}x${HEIGHT}+${X}+${Y}" +repage \
                "$OUT/27_keyboard_focus_two_notifications_after_right_x11.png"
        send_keys Return
        wait_for_output "$WORKDIR/x11key_n1.log"
        O1=$(cat "$WORKDIR/x11key_n1.log")
        O2=$(cat "$WORKDIR/x11key_n2.log")
        if [ "$O1" = "a2" ] && [ -z "$O2" ]; then verdict=PASS; else verdict=FAIL; fi
        printf "%s\tx11_multi_notification\tfirst=[%s] second=[%s]\n" \
                "$verdict" "$O1" "$O2" >> "$RESULT"
        kill "$U1" "$U2" "$DPID" 2>/dev/null || true
        wait "$U1" "$U2" "$DPID" 2>/dev/null || true
'
