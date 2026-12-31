#!/bin/bash
# shellcheck disable=SC1091,SC2016
# Capture screenshots for the built-in action menu test scenarios.
# Usage: layout_screenshots.sh [x11|wayland]
set -euo pipefail
source "$(dirname "$0")/../lib/common.sh"

BACKEND="${1:-x11}"
case "$BACKEND" in
        x11|wayland) ;;
        *)
                echo "error: unsupported backend: $BACKEND" >&2
                exit 2
                ;;
esac
export BACKEND

reset_geometry
stop_dunst
if [ "$BACKEND" = "wayland" ]; then
        require_cmd sway
        require_cmd grim
        require_cmd convert
        require_cmd identify
        start_sway
        trap 'stop_dunst; stop_sway' EXIT
else
        require_cmd xdotool
        require_cmd import
        start_xvfb 96
        trap 'stop_dunst; stop_xvfb' EXIT
fi

run_scenario() { # name overrides... -- dunstify args...
        local name="$1"
        shift
        local overrides=()
        while [ "$#" -gt 0 ] && [ "$1" != "--" ]; do
                overrides+=("$1")
                shift
        done
        if [ "$#" -gt 0 ]; then
                shift
        fi
        local nfy=("$@")

        make_config "$WORKDIR/config.run" "${overrides[@]}"
        dbus-run-session -- bash -c '
                set -euo pipefail
                name="$1"
                shift
                outfile="$OUT/${name}_${BACKEND}.png"
                "$DUNST" -conf "$WORKDIR/config.run" -verbosity warn > "$WORKDIR/dunst.log" 2>&1 &
                DPID=$!
                sleep 0.8
                "$DUNSTIFY" "$@" > "$WORKDIR/dunstify.log" 2>&1 &
                UPID=$!
                sleep 1.5
                if [ "$BACKEND" = "wayland" ]; then
                        grim "$WORKDIR/grim_full.png"
                        convert "$WORKDIR/grim_full.png" -fuzz 2% -trim +repage "$outfile"
                        rm -f "$WORKDIR/grim_full.png"
                        read -r W H <<< "$(identify -format "%w %h" "$outfile")"
                        printf "%s\twayland\t0\t0\t%s\t%s\n" "$name" "$W" "$H" >> "$LOG"
                else
                        eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
                        printf "%s\tx11\t%s\t%s\t%s\t%s\n" "$name" "$X" "$Y" "$WIDTH" "$HEIGHT" >> "$LOG"
                        import -window root -crop "${WIDTH}x${HEIGHT}+${X}+${Y}" +repage "$outfile"
                fi
                kill $UPID $DPID 2>/dev/null || true
                wait 2>/dev/null || true
        ' _ "$name" "${nfy[@]}"
}

# 01: enable_menu=false (default/upstream behavior)
run_scenario 01_enable_menu_false "enable_menu=false" -- -t 0 \
        -A "act1,First action" -A "act2,Second action" -A "act3,Third action" \
        "Test Summary" "Body text"

# 02: two short action buttons
run_scenario 02_two_actions -- -t 0 \
        -A "ok,OK" -A "cancel,Cancel" "Confirm" "Apply changes?"

# 03: long action labels are ellipsized
run_scenario 03_three_actions_long_ellipsis -- -t 0 \
        -A "act1,First action" -A "act2,Second action" \
        -A "act3,Very long action label that should be ellipsized" \
        "Test Summary" "Body text"

# 04: five actions wrap into two rows
run_scenario 04_five_actions_two_rows -- -t 0 \
        -A "a1,Action one" -A "a2,Action two" -A "a3,Action three" \
        -A "a4,Action four" -A "a5,Action five" "Five actions" "Two rows"

# 05: fifteen actions reach the five-row limit
ARGS=(-t 0)
for i in $(seq 1 15); do ARGS+=(-A "act$i,Action number $i"); done
ARGS+=("Fifteen actions" "Maximum rows")
run_scenario 05_fifteen_actions_five_rows -- "${ARGS[@]}"

# 06: sixteen actions exceed menu_max_rows and fall back
ARGS=(-t 0)
for i in $(seq 1 16); do ARGS+=(-A "act$i,Action number $i"); done
ARGS+=("Sixteen actions" "Exceeds menu_max_rows")
run_scenario 06_sixteen_actions_fallback -- "${ARGS[@]}"

# 07: progress bar and action buttons together
run_scenario 07_progress_bar_with_menu -- -t 0 -h "int:value:50" \
        -A "pause,Pause" -A "details,Show details" \
        "Downloading..." "Progress 50%"

# 08: icon on top with action menu
run_scenario 08_icon_top_with_menu "icon_position=top" \
        "min_icon_size=32" "max_icon_size=32" -- -t 0 \
        -I "$REPO_ROOT/test/data/adwaita-icon1.png" \
        -A "act1,Accept" -A "act2,Decline" "Incoming call" "From Alice"

# 09: icon on the left with action menu
run_scenario 09_icon_left_with_menu -- -t 0 \
        -I "$REPO_ROOT/test/data/adwaita-icon2.png" \
        -A "open,Open" -A "reply,Reply" -A "dismiss,Dismiss" \
        "Message" "Hello from Bob"

# 11: custom button background, text and frame colors
run_scenario 11_custom_colors \
        'menu_bg_color="#ff0000"' 'menu_fg_color="#00ff00"' \
        'menu_frame_color="#0000ff"' 'menu_frame_width=2' 'corner_radius=8' -- -t 0 \
        -A "act1,First action" -A "act2,Second action" \
        "Custom colors" "Red bg / green text / blue border"

# 12: enum color values for background and text
run_scenario 12_bg_foreground_fg_frame \
        'menu_bg_color=foreground' 'menu_fg_color=frame' \
        'menu_frame_color="#00ffff"' 'menu_frame_width=2' -- -t 0 \
        -A "act1,First action" -A "act2,Second action" \
        "Enum colors" "bg=foreground fg=frame"

# 13: rounded corners and thicker border
run_scenario 13_rounded_corners "corner_radius=10" "menu_frame_width=3" \
        'menu_frame_color="#ffffff"' -- -t 0 \
        -A "act1,First action" -A "act2,Second action" -A "act3,Third action" \
        "Rounded corners" "corner_radius=10"

# 14: proportional font and Unicode labels
run_scenario 14_proportional_font_unicode "font=Sans 10" -- -t 0 \
        -A "yes,确认 Confirmation" -A "no,取消 Cancel" \
        -A "more,这是一个很长的中文动作名称需要省略号" \
        "中文测试" "Proportional font + Unicode"

# 16: single action stretches to fill the row like the standard layout
run_scenario 16_single_action_full_width -- -t 0 \
        -A "only,Only action" "Single action" \
        "Button fills the row width"

# 17: no button frame
run_scenario 17_no_frame "menu_frame_width=0" -- -t 0 \
        -A "act1,First action" -A "act2,Second action" \
        "No frame" "menu_frame_width=0"

# 18: two columns
run_scenario 18_max_per_row_2 "menu_max_per_row=2" -- -t 0 \
        -A "a1,Action one" -A "a2,Action two" \
        -A "a3,Action three" -A "a4,Action four" \
        "Two columns" "menu_max_per_row=2"

# 19: notification without actions
run_scenario 19_no_actions -- -t 0 \
        "No actions" "This notification has no buttons"

# 20: low urgency colors
run_scenario 20_low_urgency -- -t 0 -u low \
        -A "act1,First action" -A "act2,Second action" \
        "Low urgency" "Uses low urgency frame/foreground colors"

# 21: menu is hidden when it does not fit into the maximum height
run_scenario 21_height_limit_fallback "height=(0, 60)" -- -t 0 \
        -A "act1,First action" -A "act2,Second action" \
        -A "act3,Third action" -A "act4,Fourth action" \
        -A "act5,Fifth action" \
        "Height limit" "Two menu rows exceed height.max"

# 22: large corner_radius is clamped to half the button height
run_scenario 22_corner_radius_clamped "corner_radius=30" -- -t 0 \
        -A "act1,First action" -A "act2,Second action" \
        "Clamped corners" "corner_radius=30 with menu_height=30"

# 23: transparent button background keeps outline-only style
run_scenario 23_transparent_bg 'menu_bg_color="#00000000"' 'menu_frame_width=1' \
        -- -t 0 -A "act1,First action" -A "act2,Second action" \
        "Transparent background" "Outline-only buttons"
