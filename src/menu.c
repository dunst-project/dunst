/* SPDX-License-Identifier: BSD-3-Clause */
/**
 * @file
 * @ingroup input
 * @brief Built-in notification action menu
 * @copyright Copyright 2014-2026 Dunst contributors
 * @license BSD-3-Clause
 */

#include "menu.h"

#include <glib.h>

#include "notification.h"

static void menu_add_item(struct notification *n, const char *key, const char *label)
{
        struct menu_item item = {
                .key = g_strdup(key),
                .label = g_strdup(label),
                .x = 0,
                .y = 0,
                .width = 0,
                .height = 0,
        };

        g_array_append_val(n->menu_items, item);
}

bool menu_init(struct notification *n)
{
        if (!n)
                return false;

        menu_free(n);

        if (!n->actions || g_hash_table_size(n->actions) == 0)
                return false;

        n->menu_items = g_array_sized_new(FALSE, FALSE, sizeof(struct menu_item),
                                          g_hash_table_size(n->actions));

        if (n->action_order && n->action_order->len > 0) {
                for (guint i = 0; i < n->action_order->len; i++) {
                        const char *key = g_ptr_array_index(n->action_order, i);
                        const char *label = g_hash_table_lookup(n->actions, key);
                        if (label)
                                menu_add_item(n, key, label);
                }
        } else {
                GHashTableIter iter;
                gpointer key;
                gpointer label;

                g_hash_table_iter_init(&iter, n->actions);
                while (g_hash_table_iter_next(&iter, &key, &label))
                        menu_add_item(n, key, label);
        }

        if (n->selected_menu < 0 || (guint)n->selected_menu >= n->menu_items->len)
                n->selected_menu = 0;
        n->menu_per_row = 0;
        return true;
}

int menu_get_count(struct notification *n)
{
        if (!n || !n->menu_items)
                return 0;
        return (int)n->menu_items->len;
}

const char *menu_get_label(struct notification *n, int index)
{
        if (!n || !n->menu_items || index < 0 ||
            (guint)index >= n->menu_items->len)
                return NULL;

        struct menu_item *item = &g_array_index(n->menu_items, struct menu_item, index);
        return item->label;
}

void menu_set_position(struct notification *n, int index, int x, int y,
                       int width, int height)
{
        if (!n || !n->menu_items || index < 0 ||
            (guint)index >= n->menu_items->len)
                return;

        struct menu_item *item = &g_array_index(n->menu_items, struct menu_item, index);
        item->x = x;
        item->y = y;
        item->width = width;
        item->height = height;
}

void menu_free(struct notification *n)
{
        if (!n || !n->menu_items)
                return;

        for (guint i = 0; i < n->menu_items->len; i++) {
                struct menu_item *item = &g_array_index(n->menu_items, struct menu_item, i);
                g_free(item->key);
                g_free(item->label);
        }
        g_array_free(n->menu_items, TRUE);
        n->menu_items = NULL;
}

struct menu_item *menu_get_at(struct notification *n, int x, int y)
{
        if (!n || !n->menu_items)
                return NULL;

        for (guint i = 0; i < n->menu_items->len; i++) {
                struct menu_item *item = &g_array_index(n->menu_items, struct menu_item, i);
                if (item->width > 0 && item->height > 0 &&
                    x >= item->x && x < item->x + item->width &&
                    y >= item->y && y < item->y + item->height) {
                        return item;
                }
        }
        return NULL;
}

struct menu_item *menu_get_selected(struct notification *n)
{
        int count = menu_get_count(n);
        if (count <= 0)
                return NULL;

        int index = CLAMP(n->selected_menu, 0, count - 1);
        return &g_array_index(n->menu_items, struct menu_item, index);
}

bool menu_set_selected(struct notification *n, struct menu_item *item)
{
        if (!n || !n->menu_items || !item)
                return false;

        for (guint i = 0; i < n->menu_items->len; i++) {
                if (&g_array_index(n->menu_items, struct menu_item, i) == item) {
                        n->selected_menu = (int)i;
                        return true;
                }
        }
        return false;
}

bool menu_move_selection(struct notification *n, enum menu_direction direction)
{
        int count = menu_get_count(n);
        if (count <= 1)
                return false;

        int current = CLAMP(n->selected_menu, 0, count - 1);
        int per_row = MAX(n->menu_per_row, 1);
        int next = current;

        switch (direction) {
                case MENU_DIRECTION_LEFT:
                        next = (current - 1 + count) % count;
                        break;
                case MENU_DIRECTION_RIGHT:
                        next = (current + 1) % count;
                        break;
                case MENU_DIRECTION_UP:
                        next = current - per_row;
                        if (next < 0) {
                                int rows = (count + per_row - 1) / per_row;
                                int col = current % per_row;
                                int last_row_start = (rows - 1) * per_row;
                                int last_row_items = count - last_row_start;

                                if (col >= last_row_items)
                                        col = last_row_items - 1;
                                next = last_row_start + col;
                        }
                        break;
                case MENU_DIRECTION_DOWN:
                        next = current + per_row;
                        if (next >= count) {
                                int rows = (count + per_row - 1) / per_row;
                                int last_row_start = (rows - 1) * per_row;
                                int last_row_items = count - last_row_start;

                                if (current < last_row_start) {
                                        int col = current % per_row;
                                        if (col >= last_row_items)
                                                col = last_row_items - 1;
                                        next = last_row_start + col;
                                } else {
                                        next = current % per_row;
                                }
                        }
                        break;
        }

        if (next == current)
                return false;

        n->selected_menu = next;
        return true;
}

/* vim: set ft=c tabstop=8 shiftwidth=8 expandtab textwidth=0: */
