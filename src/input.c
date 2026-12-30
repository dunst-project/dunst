/* SPDX-License-Identifier: BSD-3-Clause */
/**
 * @file
 * @copyright Copyright 2020-2026 Dunst contributors
 * @license BSD-3-Clause
 */

#include <stddef.h>
#if defined(__linux__) || defined(__FreeBSD__)
#include <linux/input-event-codes.h>
#else
#define BTN_LEFT	(0x110)
#define BTN_RIGHT	(0x111)
#define BTN_MIDDLE	(0x112)
#define BTN_TOUCH	(0x14a)
#endif

#ifdef ENABLE_WAYLAND
#include <xkbcommon/xkbcommon-keysyms.h>
#define DUNST_KEY_LEFT XKB_KEY_Left
#define DUNST_KEY_RIGHT XKB_KEY_Right
#define DUNST_KEY_UP XKB_KEY_Up
#define DUNST_KEY_DOWN XKB_KEY_Down
#define DUNST_KEY_RETURN XKB_KEY_Return
#define DUNST_KEY_KP_ENTER XKB_KEY_KP_Enter
#else
/* X11 keysyms have the same values as their xkbcommon counterparts. */
#define DUNST_KEY_LEFT 0xff51
#define DUNST_KEY_RIGHT 0xff53
#define DUNST_KEY_UP 0xff52
#define DUNST_KEY_DOWN 0xff54
#define DUNST_KEY_RETURN 0xff0d
#define DUNST_KEY_KP_ENTER 0xff8d
#endif

#include "input.h"
#include "dbus.h"
#include "dmenu.h"
#include "log.h"
#include "menu.h"
#include "queues.h"
#include "settings.h"

int get_notification_clickable_height(struct notification *n, bool first, bool last)
{
        int notification_size = n->displayed_height;
        if (settings.gap_size) {
                notification_size += settings.frame_width * 2;
        } else {
                double half_separator = settings.separator_height / 2.0;
                notification_size += settings.separator_height;
                if(first)
                    notification_size += (settings.frame_width - half_separator);
                if(last)
                    notification_size += (settings.frame_width - half_separator);
        }
        return notification_size;
}

struct notification *get_notification_at(const int y)
{
        int curr_y = 0;
        bool first = true;
        bool last;
        for (const GList *iter = queues_get_displayed(); iter;
                        iter = iter->next) {
                struct notification *current = iter->data;
                struct notification *next = iter->next ? iter->next->data : NULL;

                last = !next;
                int notification_size = get_notification_clickable_height(current, first, last);

                if (y >= curr_y && y < curr_y + notification_size) {
                        return current;
                }

                curr_y += notification_size;
                if (settings.gap_size)
                        curr_y += settings.gap_size;

                first = false;
        }
        // no matching notification was found
        return NULL;
}

static bool handle_built_in_menu_click(int x, int y)
{
        if (!settings.enable_menu)
                return false;

        struct notification *n = get_notification_at(y);
        if (!n)
                return false;

        struct menu_item *item = menu_get_at(n, x, y);
        if (!item)
                return false;

        menu_set_selected(n, item);
        signal_action_invoked(n, item->key);
        return true;
}

void input_handle_click(unsigned int button, bool button_down, int mouse_x, int mouse_y)
{
        LOG_I("Pointer handle button %i: %i", button, button_down);

        if (button_down) {
                // make sure it only reacts on button release
                return;
        }

        if ((button == BTN_LEFT || button == BTN_TOUCH) && settings.enable_menu) {
                if (handle_built_in_menu_click(mouse_x, mouse_y)) {
                        wake_up();
                        return;
                }
        }

        enum mouse_action *acts;

        switch (button) {
                case BTN_LEFT:
                        acts = settings.mouse_left_click;
                        break;
                case BTN_MIDDLE:
                        acts = settings.mouse_middle_click;
                        break;
                case BTN_RIGHT:
                        acts = settings.mouse_right_click;
                        break;
                case BTN_TOUCH:
                        // TODO Add separate action for touch
                        acts = settings.mouse_left_click;
                        break;
                default:
                        LOG_W("Unsupported mouse button: '%d'", button);
                        return;
        }

        // if other list types are added, make sure they have the same end value
        for (int i = 0; acts[i] != MOUSE_ACTION_END; i++) {
                enum mouse_action act = acts[i];
                if (act == MOUSE_CLOSE_ALL) {
                        queues_history_push_all();
                        continue;
                }

                if (act == MOUSE_CONTEXT_ALL) {
                        dmenu_context_menu();
                        continue;
                }

                if (act == MOUSE_DO_ACTION || act == MOUSE_CLOSE_CURRENT || act == MOUSE_REMOVE_CURRENT || act == MOUSE_CONTEXT || act == MOUSE_OPEN_URL) {
                        struct notification *n = get_notification_at(mouse_y);

                        if (n) {
                                if (act == MOUSE_CLOSE_CURRENT) {
                                        n->marked_for_closure = REASON_USER;
                                } else if (act == MOUSE_DO_ACTION) {
                                        notification_do_action(n);
                                } else if (act == MOUSE_OPEN_URL) {
                                        notification_open_url(n);
                                } else if (act == MOUSE_REMOVE_CURRENT) {
                                        n->marked_for_removal = REASON_USER;
                                } else {
                                        notification_open_context_menu(n);
                                }
                        }
                }
        }

        wake_up();
}

struct notification *input_get_menu_notification(void)
{
        for (const GList *iter = queues_get_displayed(); iter; iter = iter->next) {
                struct notification *n = iter->data;
                if (n && n->menu_per_row > 0 && menu_get_count(n) > 0)
                        return n;
        }
        return NULL;
}

bool input_menu_visible(void)
{
        return input_get_menu_notification() != NULL;
}

void input_handle_key(unsigned int keysym, bool pressed)
{
        if (!pressed || !settings.enable_menu || !settings.menu_key_navigation)
                return;

        struct notification *n = input_get_menu_notification();
        if (!n)
                return;

        bool changed = false;

        switch (keysym) {
                case DUNST_KEY_LEFT:
                        changed = menu_move_selection(n, MENU_DIRECTION_LEFT);
                        break;
                case DUNST_KEY_RIGHT:
                        changed = menu_move_selection(n, MENU_DIRECTION_RIGHT);
                        break;
                case DUNST_KEY_UP:
                        changed = menu_move_selection(n, MENU_DIRECTION_UP);
                        break;
                case DUNST_KEY_DOWN:
                        changed = menu_move_selection(n, MENU_DIRECTION_DOWN);
                        break;
                case DUNST_KEY_RETURN:
                case DUNST_KEY_KP_ENTER: {
                        struct menu_item *item = menu_get_selected(n);
                        if (item) {
                                signal_action_invoked(n, item->key);
                                changed = true;
                        }
                        break;
                }
                default:
                        return;
        }

        if (changed)
                wake_up();
}
