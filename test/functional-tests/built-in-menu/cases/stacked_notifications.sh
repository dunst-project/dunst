#!/bin/bash
# shellcheck disable=SC1091,SC2016
# Capture a screenshot of two stacked notifications with action menus.
# Usage: stacked_notifications.sh [x11|wayland]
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

ensure_geometry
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

make_config "$WORKDIR/config.run"
dbus-run-session -- bash -c '
        set -euo pipefail
        outfile="$OUT/10_stacked_notifications_${BACKEND}.png"
        "$DUNST" -conf "$WORKDIR/config.run" -verbosity warn > "$WORKDIR/dunst.log" 2>&1 &
        DPID=$!
        sleep 0.8
        "$DUNSTIFY" -t 0 -A "actA,Action for first" \
                "First notification" "Body text" > "$WORKDIR/dunstify.log" 2>&1 &
        UA=$!
        sleep 0.5
        "$DUNSTIFY" -t 0 -A "actB,Action for second" \
                "Second notification" "Body text" > "$WORKDIR/dunstify2.log" 2>&1 &
        UB=$!
        sleep 1.5
        if [ "$BACKEND" = "wayland" ]; then
                grim "$WORKDIR/grim_full.png"
                convert "$WORKDIR/grim_full.png" -fuzz 2% -trim +repage "$outfile"
                rm -f "$WORKDIR/grim_full.png"
                read -r W H <<< "$(identify -format "%w %h" "$outfile")"
                printf "10_stacked_notifications\twayland\t0\t0\t%s\t%s\n" "$W" "$H" >> "$LOG"
        else
                eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
                printf "10_stacked_notifications\tx11\t%s\t%s\t%s\t%s\n" \
                        "$X" "$Y" "$WIDTH" "$HEIGHT" >> "$LOG"
                import -window root -crop "${WIDTH}x${HEIGHT}+${X}+${Y}" +repage "$outfile"
        fi
        kill $UA $UB $DPID 2>/dev/null || true
        wait 2>/dev/null || true
'
