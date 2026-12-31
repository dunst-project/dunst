#!/bin/bash
# shellcheck disable=SC1091,SC2016
# Capture a screenshot of the built-in action menu at scale=2 (HiDPI).
# Usage: hidpi_screenshot.sh [x11|wayland]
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
        start_sway 2
        trap 'stop_dunst; stop_sway' EXIT
else
        require_cmd xdotool
        require_cmd import
        start_xvfb 192
        trap 'stop_dunst; stop_xvfb' EXIT
fi

make_config "$WORKDIR/config15.run" "scale=2"
dbus-run-session -- bash -c '
        set -euo pipefail
        outfile="$OUT/15_scale_2_hidpi_${BACKEND}.png"
        "$DUNST" -conf "$WORKDIR/config15.run" -verbosity warn > "$WORKDIR/dunst.log" 2>&1 &
        DPID=$!
        sleep 1
        "$DUNSTIFY" -t 0 -A "act1,First action" -A "act2,Second action" \
                -A "act3,Third action" "HiDPI test" "scale = 2" \
                > "$WORKDIR/dunstify.log" 2>&1 &
        UPID=$!
        sleep 1.5
        if [ "$BACKEND" = "wayland" ]; then
                grim "$WORKDIR/grim_full.png"
                convert "$WORKDIR/grim_full.png" -fuzz 2% -trim +repage "$outfile"
                rm -f "$WORKDIR/grim_full.png"
                read -r W H <<< "$(identify -format "%w %h" "$outfile")"
                printf "15_scale_2_hidpi\twayland\t0\t0\t%s\t%s\n" "$W" "$H" >> "$LOG"
        else
                eval $(xdotool search --name "^Dunst$" getwindowgeometry --shell)
                printf "15_scale_2_hidpi\tx11\t%s\t%s\t%s\t%s\n" \
                        "$X" "$Y" "$WIDTH" "$HEIGHT" >> "$LOG"
                import -window root -crop "${WIDTH}x${HEIGHT}+${X}+${Y}" +repage "$outfile"
        fi
        kill $UPID $DPID 2>/dev/null || true
        wait 2>/dev/null || true
'
