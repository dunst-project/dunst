#include "../src/input.c"
#include "queues.h"
#include "greatest.h"
#include "helpers.h"
#include "../src/utils.h"

TEST test_get_notification_clickable_height_first(void)
{
        bool orginal_gap_size = settings.gap_size;
        settings.gap_size = 0;

        struct notification *n = test_notification("test", 10);
        n->displayed_height = 12;

        int expected_size = n->displayed_height + settings.frame_width;
        expected_size += (settings.separator_height / 2.0);
        int result = get_notification_clickable_height(n, true, false);

        ASSERT(result == expected_size);

        settings.gap_size = orginal_gap_size;
        notification_unref(n);
        PASS();
}

TEST test_get_notification_clickable_height_middle(void)
{
        bool orginal_gap_size = settings.gap_size;
        settings.gap_size = 0;

        struct notification *n = test_notification("test", 10);
        n->displayed_height = 12;

        int expected_size = n->displayed_height + settings.separator_height;
        int result = get_notification_clickable_height(n, false, false);

        ASSERT(result == expected_size);

        settings.gap_size = orginal_gap_size;
        notification_unref(n);
        PASS();
}

TEST test_get_notification_clickable_height_last(void)
{
        bool orginal_gap_size = settings.gap_size;
        settings.gap_size = 0;

        struct notification *n = test_notification("test", 10);
        n->displayed_height = 12;

        int expected_size = n->displayed_height + settings.frame_width;
        expected_size += (settings.separator_height / 2.0);
        int result = get_notification_clickable_height(n, false, true);

        ASSERT(result == expected_size);

        settings.gap_size = orginal_gap_size;
        notification_unref(n);
        PASS();
}

TEST test_get_notification_clickable_height_gaps(void)
{
        bool orginal_gap_size = settings.gap_size;
        settings.gap_size = 7;

        struct notification *n = test_notification("test", 10);
        n->displayed_height = 12;

        int expected_size = n->displayed_height + (settings.frame_width * 2);

        int result_first = get_notification_clickable_height(n, true, false);
        ASSERT(result_first == expected_size);

        int result_middle = get_notification_clickable_height(n, false, false);
        ASSERT(result_middle == expected_size);

        int result_last = get_notification_clickable_height(n, false, true);
        ASSERT(result_last == expected_size);

        settings.gap_size = orginal_gap_size;
        notification_unref(n);
        PASS();
}

TEST test_notification_at(void)
{
        int total_notifications = 3;
        GSList *notifications = get_dummy_notifications(total_notifications);

        queues_init();

        int display_height = 12;
        struct notification *n;
        for (GSList *iter = notifications; iter; iter = iter->next) {
                n = iter->data;
                n->displayed_height = display_height;
                queues_notification_insert(n, STATUS_NORMAL);
        }

        queues_update(STATUS_NORMAL, time_monotonic_now());

        struct notification *top_notification = g_slist_nth_data(notifications, 0);
        int top_notification_height = get_notification_clickable_height(top_notification, true, false);

        struct notification *middle_notification = g_slist_nth_data(notifications, 1);
        int middle_notification_height = get_notification_clickable_height(middle_notification, false, false);

        struct notification *bottom_notification = g_slist_nth_data(notifications, 2);
        int bottom_notification_height = get_notification_clickable_height(bottom_notification, false, true);

        struct notification *result;

        int top_y_coord;
        top_y_coord = 0;
        result = get_notification_at(top_y_coord);
        ASSERT(result != NULL);
        ASSERT(result == top_notification);

        top_y_coord = top_notification_height - 1;
        result = get_notification_at(top_y_coord);
        ASSERT(result != NULL);
        ASSERT(result == top_notification);

        int middle_y_coord;
        middle_y_coord = top_notification_height;
        result = get_notification_at(middle_y_coord);
        ASSERT(result != NULL);
        ASSERT(result == middle_notification);

        middle_y_coord = top_notification_height;
        result = get_notification_at(middle_y_coord);
        ASSERT(result != NULL);
        ASSERT(result == middle_notification);

        int bottom_y_coord;
        bottom_y_coord = top_notification_height + middle_notification_height;
        result = get_notification_at(bottom_y_coord);
        ASSERT(result != NULL);
        ASSERT(result == bottom_notification);

        bottom_y_coord = top_notification_height + middle_notification_height + bottom_notification_height - 1;
        result = get_notification_at(bottom_y_coord);
        ASSERT(result != NULL);
        ASSERT(result == bottom_notification);

        queues_teardown();
        g_slist_free(notifications);
        PASS();
}

TEST test_menu_notification_skips_head_without_menu(void)
{
        queues_init();

        struct notification *plain = test_notification("plain", 10);
        struct notification *menu1 = test_notification("menu1", 10);
        struct notification *menu2 = test_notification("menu2", 10);
        g_hash_table_insert(menu1->actions, g_strdup("key1"), g_strdup("Label 1"));
        g_hash_table_insert(menu2->actions, g_strdup("key2"), g_strdup("Label 2"));
        ASSERT(menu_init(menu1));
        ASSERT(menu_init(menu2));
        menu1->menu_per_row = 1;
        menu2->menu_per_row = 1;

        queues_notification_insert(plain, STATUS_NORMAL);
        queues_notification_insert(menu1, STATUS_NORMAL);
        queues_notification_insert(menu2, STATUS_NORMAL);
        queues_update(STATUS_NORMAL, time_monotonic_now());

        ASSERT(input_get_menu_notification() == menu1);
#ifdef ENABLE_WAYLAND
        ASSERT(input_menu_visible());
#endif

        queues_teardown();
        PASS();
}


static struct notification *make_menu_test_notification(int count, int per_row)
{
        struct notification *n = test_notification("menu test", 10);

        for (int i = 0; i < count; i++) {
                char *key = g_strdup_printf("key%d", i);
                char *label = g_strdup_printf("Label %d", i);
                g_hash_table_insert(n->actions, g_strdup(key), label);
                g_ptr_array_add(n->action_order, key);
        }

        menu_init(n);
        n->menu_per_row = per_row;
        n->displayed_height = 100;
        return n;
}

TEST test_menu_keyboard_keysyms(void)
{
        bool old_enable_menu = settings.enable_menu;
        bool old_key_navigation = settings.menu_key_navigation;

        settings.enable_menu = true;
        settings.menu_key_navigation = true;

        queues_init();
        struct notification *n = make_menu_test_notification(6, 3);
        queues_notification_insert(n, STATUS_NORMAL);
        queues_update(STATUS_NORMAL, time_monotonic_now());

        ASSERT(input_menu_visible());
        ASSERT_EQ(0, n->selected_menu);

        input_handle_key(0xff53, true); /* Right */
        ASSERT_EQ(1, n->selected_menu);
        input_handle_key(0xff54, true); /* Down */
        ASSERT_EQ(4, n->selected_menu);
        input_handle_key(0xff51, true); /* Left */
        ASSERT_EQ(3, n->selected_menu);
        input_handle_key(0xff52, true); /* Up */
        ASSERT_EQ(0, n->selected_menu);

        input_handle_key(0xff53, false); /* Key release is ignored */
        ASSERT_EQ(0, n->selected_menu);

        input_handle_key(0xff53, true); /* Right */
        ASSERT_EQ(1, n->selected_menu);
        input_handle_key(0xff0d, true); /* Return */
        input_handle_key(0xff8d, true); /* KP_Enter */
        ASSERT_EQ(1, n->selected_menu);

        settings.menu_key_navigation = false;
        input_handle_key(0xff53, true);
        ASSERT_EQ(1, n->selected_menu);

        settings.enable_menu = old_enable_menu;
        settings.menu_key_navigation = old_key_navigation;
        queues_teardown();
        PASS();
}

TEST test_menu_touch_and_mouse_buttons(void)
{
        static enum mouse_action no_action[] = { MOUSE_ACTION_END };
        static enum mouse_action close_action[] = {
                MOUSE_CLOSE_CURRENT, MOUSE_ACTION_END
        };

        bool old_enable_menu = settings.enable_menu;
        enum mouse_action *old_left = settings.mouse_left_click;
        enum mouse_action *old_middle = settings.mouse_middle_click;
        enum mouse_action *old_right = settings.mouse_right_click;

        settings.enable_menu = true;
        settings.mouse_left_click = no_action;
        settings.mouse_middle_click = no_action;
        settings.mouse_right_click = close_action;

        queues_init();
        struct notification *n = make_menu_test_notification(2, 2);
        menu_set_position(n, 0, 10, 10, 100, 30);
        menu_set_position(n, 1, 110, 10, 100, 30);
        queues_notification_insert(n, STATUS_NORMAL);
        queues_update(STATUS_NORMAL, time_monotonic_now());

        input_handle_click(BTN_TOUCH, true, 120, 15);
        ASSERT_EQ(0, n->selected_menu);

        input_handle_click(BTN_TOUCH, false, 120, 15);
        ASSERT_EQ(1, n->selected_menu);

        input_handle_click(BTN_LEFT, false, 20, 15);
        ASSERT_EQ(0, n->selected_menu);

        input_handle_click(BTN_MIDDLE, false, 120, 15);
        ASSERT_EQ(0, n->selected_menu);

        input_handle_click(BTN_RIGHT, false, 120, 15);
        ASSERT_EQ(0, n->selected_menu);
        ASSERT(n->marked_for_closure == REASON_USER);

        settings.enable_menu = old_enable_menu;
        settings.mouse_left_click = old_left;
        settings.mouse_middle_click = old_middle;
        settings.mouse_right_click = old_right;
        queues_teardown();
        PASS();
}

SUITE(suite_input)
{
        SHUFFLE_TESTS(time(NULL), {
                        RUN_TEST(test_get_notification_clickable_height_first);
                        RUN_TEST(test_get_notification_clickable_height_middle);
                        RUN_TEST(test_get_notification_clickable_height_last);
                        RUN_TEST(test_get_notification_clickable_height_gaps);
                        RUN_TEST(test_notification_at);
                        RUN_TEST(test_menu_notification_skips_head_without_menu);
                        RUN_TEST(test_menu_keyboard_keysyms);
                        RUN_TEST(test_menu_touch_and_mouse_buttons);
        });
}
