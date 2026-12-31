#!/usr/bin/env python3
"""Calculate the window-relative coordinates of a built-in menu button.

Usage: calc_click_coords.py X Y CONTENT_HEIGHT COUNT COL ROW SCALE

The layout parameters are read from configs/base.dunstrc.
"""

import math
import sys

from menu_geometry import load_layout


def main():
    if len(sys.argv) != 8:
        print(
            "usage: calc_click_coords.py X Y CONTENT_HEIGHT COUNT COL ROW SCALE",
            file=sys.stderr,
        )
        return 2
    try:
        x, y, content_height, count, col, row = map(int, sys.argv[1:7])
        scale = float(sys.argv[7])
    except ValueError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2

    layout = load_layout()
    frame_width = layout["frame_width"]
    h_padding = layout["horizontal_padding"]
    max_button_width = layout["menu_max_width"]
    menu_height = layout["menu_height"]
    menu_padding = layout["padding"]
    max_per_row = layout["menu_max_per_row"]
    notification_width = layout["width"]

    per_row = min(
        max_per_row,
        max(
            1,
            (notification_width - h_padding) // (max_button_width + h_padding),
        ),
    )
    rows = math.ceil(count / per_row)
    columns = min(count, per_row)
    available = (notification_width - h_padding * (columns + 1)) // columns
    button_width = min(max_button_width, available)

    buttons_in_row = min(count - row * per_row, per_row)
    row_width = buttons_in_row * button_width + (buttons_in_row + 1) * h_padding
    row_x = max(0, (notification_width - row_width) // 2)

    button_center_x = (
        row_x + h_padding + col * (button_width + h_padding) + button_width // 2
    )
    menu_y = content_height - rows * (menu_height + menu_padding)
    button_center_y = menu_y + row * (menu_height + menu_padding) + menu_height // 2

    click_x = x + round(frame_width * scale) + round(button_center_x * scale)
    click_y = y + round(frame_width * scale) + round(button_center_y * scale)
    print(click_x, click_y)
    return 0


if __name__ == "__main__":
    sys.exit(main())
