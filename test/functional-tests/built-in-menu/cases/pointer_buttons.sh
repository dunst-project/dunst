#!/bin/bash
# shellcheck disable=SC1091,SC2016
# Verify right/middle mouse buttons do not invoke menu actions and keep their
# configured mouse actions working.
set -euo pipefail
source "$(dirname "$0")/../lib/common.sh"

RESULT="$LOGDIR/pointer_button_tests.txt"
export RESULT
: > "$RESULT"

stop_dunst
start_xvfb 96
trap 'stop_dunst; stop_xvfb' EXIT

run_close_case() { # name button middle_action right_action
        local name="$1"
        local button="$2"
        local middle_action="$3"
        local right_action="$4"

        stop_dunst
        make_config "$WORKDIR/config.pointer" \
                "mouse_left_click=none" \
                "mouse_middle_click=$middle_action" \
                "mouse_right_click=$right_action"

        dbus-run-session -- bash -c '
                set -euo pipefail
                "$DUNST" -conf "$WORKDIR/config.pointer" -verbosity debug \
                        > "$WORKDIR/pointer_dunst.log" 2>&1 &
                DPID=$!
                sleep 0.8
                "$DUNSTIFY" -t 0 -A "act0,First action" \
                        -A "act1,Second action" \
                        "Pointer test" "Button behavior" \
                        > "$WORKDIR/pointer_dunstify.log" 2>&1 &
                UPID=$!
                sleep 1.2
                eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
                H=$(grep "Notification dimensions" "$WORKDIR/pointer_dunst.log" \
                        | tail -1 | sed -E "s/.*Notification dimensions ([0-9]+)x([0-9]+).*/\2/")
                read -r CX CY <<< "$(python3 "$LIB_DIR/calc_click_coords.py" \
                        "$X" "$Y" "$H" 2 0 0 1)"
                xdotool mousemove "$CX" "$CY" click "$1"
                sleep 0.8
                OUTPUT=$(cat "$WORKDIR/pointer_dunstify.log")
                VISIBLE=$(xdotool search --onlyvisible --name "^Dunst$" 2>/dev/null || true)
                if [[ "$OUTPUT" != act* ]] && [ -z "$VISIBLE" ]; then
                        verdict=PASS
                else
                        verdict=FAIL
                fi
                printf "%s\t%s\tbutton=%s click=(%s,%s) output=[%s] visible=[%s]\n" \
                        "$verdict" "$2" "$1" "$CX" "$CY" "$OUTPUT" "$VISIBLE" \
                        >> "$RESULT"
                kill "$UPID" "$DPID" 2>/dev/null || true
                wait "$UPID" "$DPID" 2>/dev/null || true
        ' _ "$button" "$name"
}

run_close_case right_click_follows_config 3 none close_current
run_close_case middle_click_follows_config 2 close_current none

# Middle and right clicks with action none keep the notification open; a
# following left click still invokes the menu button under the cursor.
stop_dunst
make_config "$WORKDIR/config.pointer" \
        "mouse_left_click=none" \
        "mouse_middle_click=none" \
        "mouse_right_click=none"

dbus-run-session -- bash -c '
        set -euo pipefail
        "$DUNST" -conf "$WORKDIR/config.pointer" -verbosity debug \
                > "$WORKDIR/pointer_dunst.log" 2>&1 &
        DPID=$!
        sleep 0.8
        "$DUNSTIFY" -t 0 -A "act0,First action" -A "act1,Second action" \
                "Pointer test" "Button behavior" \
                > "$WORKDIR/pointer_dunstify.log" 2>&1 &
        UPID=$!
        sleep 1.2
        eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
        H=$(grep "Notification dimensions" "$WORKDIR/pointer_dunst.log" \
                | tail -1 | sed -E "s/.*Notification dimensions ([0-9]+)x([0-9]+).*/\2/")
        read -r CX0 CY0 <<< "$(python3 "$LIB_DIR/calc_click_coords.py" \
                "$X" "$Y" "$H" 2 0 0 1)"
        read -r CX1 CY1 <<< "$(python3 "$LIB_DIR/calc_click_coords.py" \
                "$X" "$Y" "$H" 2 1 0 1)"

        xdotool mousemove "$CX0" "$CY0" click 2
        sleep 0.6
        OUT_MIDDLE=$(cat "$WORKDIR/pointer_dunstify.log")
        VIS_MIDDLE=$(xdotool search --onlyvisible --name "^Dunst$" 2>/dev/null || true)

        xdotool mousemove "$CX0" "$CY0" click 3
        sleep 0.6
        OUT_RIGHT=$(cat "$WORKDIR/pointer_dunstify.log")
        VIS_RIGHT=$(xdotool search --onlyvisible --name "^Dunst$" 2>/dev/null || true)

        xdotool mousemove "$CX1" "$CY1" click 1
        sleep 0.8
        OUT_LEFT=$(cat "$WORKDIR/pointer_dunstify.log")

        if [ -z "$OUT_MIDDLE" ] && [ -n "$VIS_MIDDLE" ] &&
           [ -z "$OUT_RIGHT" ] && [ -n "$VIS_RIGHT" ] &&
           [ "$OUT_LEFT" = "act1" ]; then
                verdict=PASS
        else
                verdict=FAIL
        fi
        printf "%s\tbar_buttons_keep_notification\tmiddle=[%s] right=[%s] left=[%s]\n" \
                "$verdict" "$OUT_MIDDLE" "$OUT_RIGHT" "$OUT_LEFT" >> "$RESULT"
        kill "$UPID" "$DPID" 2>/dev/null || true
        wait "$UPID" "$DPID" 2>/dev/null || true
'
