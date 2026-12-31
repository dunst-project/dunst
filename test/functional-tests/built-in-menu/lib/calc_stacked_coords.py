#!/usr/bin/env python3
"""Calculate click coordinates for the second stacked notification's button.

Usage: calc_stacked_coords.py X Y H1 H2

The layout parameters are read from configs/base.dunstrc.
"""

import sys

from menu_geometry import load_layout


def main():
    if len(sys.argv) != 5:
        print("usage: calc_stacked_coords.py X Y H1 H2", file=sys.stderr)
        return 2
    try:
        x, y, h1, h2 = map(int, sys.argv[1:5])
    except ValueError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2

    layout = load_layout()
    frame_width = layout["frame_width"]
    separator_height = layout["separator_height"]
    h_padding = layout["horizontal_padding"]
    button_width = layout["menu_max_width"]
    notification_width = layout["width"]
    menu_height = layout["menu_height"]
    menu_padding = layout["padding"]
    menu_block_height = menu_height + menu_padding

    second_content_top = frame_width + h1 + separator_height
    row_width = button_width + 2 * h_padding
    row_x = (notification_width - row_width) // 2
    button_center_x = row_x + h_padding + button_width // 2
    button_center_y = (
        second_content_top + (h2 - menu_block_height) + menu_height // 2
    )

    print(x + frame_width + button_center_x, y + button_center_y)
    return 0


if __name__ == "__main__":
    sys.exit(main())
