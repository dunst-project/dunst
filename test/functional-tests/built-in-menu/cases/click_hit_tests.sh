#!/bin/bash
# shellcheck disable=SC1091,SC2016
# Verify that clicking built-in action menu buttons invokes the right action.
set -euo pipefail
source "$(dirname "$0")/../lib/common.sh"

RESULT="$LOGDIR/click_tests.txt"
export RESULT
: > "$RESULT"

stop_dunst
trap 'stop_dunst; stop_xvfb' EXIT

click_case() { # name N col row scale expect_action body_click
        local name="$1"
        local N="$2"
        local col="$3"
        local row="$4"
        local scale="$5"
        local expect_action="$6"
        local body_click="${7:-0}"
        local dpi
        dpi=$(python3 -c "print(round(96 * $scale))")

        stop_dunst
        start_xvfb "$dpi"

        local overrides=()
        if [ "$scale" != "1" ]; then
                overrides+=("scale=$scale")
        fi
        make_config "$WORKDIR/config.click" "${overrides[@]}"

        dbus-run-session -- bash -c '
        set -euo pipefail
                name="$1"; N="$2"; col="$3"; row="$4"; scale="$5"
                expect_action="$6"; body_click="$7"
                "$DUNST" -conf "$WORKDIR/config.click" -verbosity debug \
                        > "$WORKDIR/dunst_click.log" 2>&1 &
                DPID=$!
                sleep 0.8
                ARGS=(-t 0)
                for ((i = 0; i < N; i++)); do
                        ARGS+=(-A "act$i,Long action label number $i")
                done
                ARGS+=("Click test" "Body text")
                "$DUNSTIFY" "${ARGS[@]}" > "$WORKDIR/dunstify_click.log" 2>&1 &
                UPID=$!
                sleep 1.3
                eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
                H=$(grep "Notification dimensions" "$WORKDIR/dunst_click.log" \
                        | tail -1 | sed -E "s/.*Notification dimensions ([0-9]+)x([0-9]+).*/\2/")
                if [ "$body_click" = "1" ]; then
                        CX=$((X + WIDTH / 2))
                        CY=$((Y + 25))
                else
                        read -r CX CY <<< "$(python3 "$LIB_DIR/calc_click_coords.py" \
                                "$X" "$Y" "$H" "$N" "$col" "$row" "$scale")"
                fi
                xdotool mousemove "$CX" "$CY" click 1
                sleep 0.8
                OUTPUT=$(cat "$WORKDIR/dunstify_click.log")
                if [ "$expect_action" = "1" ]; then
                        if [[ "$OUTPUT" == act* ]]; then verdict=PASS; else verdict=FAIL; fi
                else
                        if [ -z "$OUTPUT" ] || [[ "$OUTPUT" =~ ^[0-9]+$ ]]; then
                                verdict=PASS
                        else
                                verdict=FAIL
                        fi
                fi
                printf "%s\t%s\tN=%s col=%s row=%s scale=%s click=(%s,%s) output=[%s]\n" \
                        "$verdict" "$name" "$N" "$col" "$row" "$scale" "$CX" "$CY" "$OUTPUT" \
                        >> "$RESULT"
                kill $UPID $DPID 2>/dev/null || true
                wait 2>/dev/null || true
        ' _ "$name" "$N" "$col" "$row" "$scale" "$expect_action" "$body_click"
}

click_case basic_2_actions_scale_1 2 1 0 1 1
click_case basic_3_actions_scale_1_5 3 2 0 1.5 1
click_case basic_3_actions_scale_2 3 0 0 2 1
click_case multirow_6_actions_second_row 6 2 1 1 1
click_case multirow_15_actions_last_row 15 2 4 1 1
click_case overflow_16_actions_no_button 16 0 0 1 0
click_case body_click_closes_notification 2 0 0 1 0 1

# Stacked notifications: clicking the second notification's button invokes actB.
stop_dunst
start_xvfb 96
make_config "$WORKDIR/config.click"
dbus-run-session -- bash -c '
        set -euo pipefail
        "$DUNST" -conf "$WORKDIR/config.click" -verbosity debug \
                > "$WORKDIR/dunst_click.log" 2>&1 &
        DPID=$!
        sleep 0.8
        "$DUNSTIFY" -t 0 -A "actA,Long action label A" \
                "First" "Body text" > "$WORKDIR/dunstifyA.log" 2>&1 &
        UA=$!
        sleep 0.5
        "$DUNSTIFY" -t 0 -A "actB,Long action label B" \
                "Second" "Body text" > "$WORKDIR/dunstifyB.log" 2>&1 &
        UB=$!
        sleep 1.3
        eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
        H1=$(grep "Notification dimensions" "$WORKDIR/dunst_click.log" \
                | sed -n "1p" | sed -E "s/.*([0-9]+)x([0-9]+).*/\2/")
        H2=$(grep "Notification dimensions" "$WORKDIR/dunst_click.log" \
                | sed -n "2p" | sed -E "s/.*([0-9]+)x([0-9]+).*/\2/")
        read -r CX CY <<< "$(python3 "$LIB_DIR/calc_stacked_coords.py" "$X" "$Y" "$H1" "$H2")"
        xdotool mousemove "$CX" "$CY" click 1
        sleep 0.8
        A=$(cat "$WORKDIR/dunstifyA.log")
        B=$(cat "$WORKDIR/dunstifyB.log")
        if [ -z "$A" ] && [[ "$B" == act* ]]; then V=PASS; else V=FAIL; fi
        printf "%s\tstacked_second_notification\tN=2 scale=1 click=(%s,%s) A=[%s] B=[%s]\n" \
                "$V" "$CX" "$CY" "$A" "$B" >> "$RESULT"
        kill $UA $UB $DPID 2>/dev/null || true
        wait 2>/dev/null || true
'
