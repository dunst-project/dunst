/* SPDX-License-Identifier: BSD-3-Clause */
/**
 * @file
 * @ingroup input
 * @brief Built-in notification action menu
 * @copyright Copyright 2014-2026 Dunst contributors
 * @license BSD-3-Clause
 */

#ifndef DUNST_MENU_H
#define DUNST_MENU_H

#include <glib.h>
#include <stdbool.h>

struct notification;

/**
 * Direction for keyboard navigation between menu buttons.
 */
enum menu_direction {
        MENU_DIRECTION_LEFT,
        MENU_DIRECTION_RIGHT,
        MENU_DIRECTION_UP,
        MENU_DIRECTION_DOWN,
};

/**
 * A clickable button of the built-in notification action menu.
 */
struct menu_item {
        char *key;      /**< D-Bus action key */
        char *label;    /**< human readable action label */
        int x;          /**< absolute x position in the notification window */
        int y;          /**< absolute y position in the notification window */
        int width;      /**< width of the button */
        int height;     /**< height of the button */
};

/**
 * (Re)initialize the menu items of a notification from its actions.
 * Any previously allocated menu items are freed first.
 *
 * @param n The notification for which to initialize the menu
 * @return true if menu items were created, false otherwise
 */
bool menu_init(struct notification *n);

/**
 * Get the number of menu items for a given notification.
 * @param n The notification containing the menu
 * @return The number of menu items
 */
int menu_get_count(struct notification *n);

/**
 * Get the label (display text) for a menu item at a specific index.
 * @param n The notification containing the menu
 * @param index The index of the menu item
 * @return The label of the menu item at the specified index, or NULL
 */
const char *menu_get_label(struct notification *n, int index);

/**
 * Set the absolute position and size of a menu item for a given notification.
 * @param n The notification containing the menu
 * @param index The index of the menu item to update
 * @param x The absolute x-coordinate of the menu item in the window
 * @param y The absolute y-coordinate of the menu item in the window
 * @param width The width of the menu item
 * @param height The height of the menu item
 */
void menu_set_position(struct notification *n, int index, int x, int y,
                       int width, int height);

/**
 * Get the menu item at a specific absolute window coordinate.
 * @param n The notification containing the menu
 * @param x The absolute x-coordinate to check
 * @param y The absolute y-coordinate to check
 * @return A pointer to the menu item at the specified coordinates,
 * or NULL if not found.
 */
struct menu_item *menu_get_at(struct notification *n, int x, int y);

/**
 * Get the currently focused menu item.
 * @param n The notification containing the menu
 * @return The focused menu item, or NULL if there is none
 */
struct menu_item *menu_get_selected(struct notification *n);

/**
 * Focus a specific menu item.
 * @param n The notification containing the menu
 * @param item The menu item to focus
 * @return true if the item belongs to the notification's menu
 */
bool menu_set_selected(struct notification *n, struct menu_item *item);

/**
 * Move the focus to another menu item.
 * @param n The notification containing the menu
 * @param direction Direction to move the focus in
 * @return true if the selection changed, false otherwise
 */
bool menu_move_selection(struct notification *n, enum menu_direction direction);

/**
 * Free the memory allocated for the menu items of a notification.
 * @param n The notification containing the menu array to be freed.
 */
void menu_free(struct notification *n);

#endif
/* vim: set ft=c tabstop=8 shiftwidth=8 expandtab textwidth=0: */
