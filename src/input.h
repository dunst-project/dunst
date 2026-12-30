/* SPDX-License-Identifier: BSD-3-Clause */
/**
 * @file
 * @ingroup input
 * @brief Input handling for mouse events
 * @copyright Copyright 2020-2026 Dunst contributors
 * @license BSD-3-Clause
 */

#ifndef DUNST_INPUT_H
#define DUNST_INPUT_H

#include <stdbool.h>

struct notification;

/**
 * Get the displayed notification that currently owns built-in menu keyboard
 * focus. This is the first displayed notification with a visible menu.
 */
struct notification *input_get_menu_notification(void);

/**
 * Handle incoming mouse click events
 *
 * @param button code, A linux input event code
 * @param button_down State of the button
 * @param mouse_x X-position of the mouse, relative to the window
 * @param mouse_y Y-position of the mouse, relative to the window
 *
 */
void input_handle_click(unsigned int button, bool button_down, int mouse_x, int mouse_y);

/**
 * Check whether any displayed notification currently has a visible built-in
 * action menu.
 */
bool input_menu_visible(void);

/**
 * Handle incoming keyboard events for the built-in action menu
 *
 * @param keysym The keysym of the key (XKB/X11 keysym value)
 * @param pressed True if the key was pressed, false if it was released
 */
void input_handle_key(unsigned int keysym, bool pressed);

#endif
