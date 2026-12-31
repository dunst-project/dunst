#include "../src/menu.c"

#include "greatest.h"
#include "helpers.h"

#include <glib.h>
#include <string.h>

static void add_action(struct notification *n, const char *key, const char *label)
{
        g_hash_table_insert(n->actions, g_strdup(key), g_strdup(label));
        g_ptr_array_add(n->action_order, g_strdup(key));
}

TEST test_menu_init_empty(void)
{
        struct notification *n = test_notification("test", 10);

        ASSERT_FALSE(menu_init(n));
        ASSERT_EQ(0, menu_get_count(n));
        ASSERT_EQ_FMT(NULL, (void*)menu_get_label(n, 0), "%p");

        menu_free(n);
        notification_unref(n);
        PASS();
}

TEST test_menu_init_and_lookup(void)
{
        struct notification *n = test_notification("test", 10);
        add_action(n, "key1", "First");
        add_action(n, "key2", "Second");

        ASSERT(menu_init(n));
        ASSERT_EQ(2, menu_get_count(n));

        bool found_first = false;
        bool found_second = false;
        for (int i = 0; i < menu_get_count(n); i++) {
                const char *label = menu_get_label(n, i);
                ASSERT(label != NULL);
                if (strcmp(label, "First") == 0)
                        found_first = true;
                if (strcmp(label, "Second") == 0)
                        found_second = true;
        }
        ASSERT(found_first);
        ASSERT(found_second);
        ASSERT_EQ_FMT(NULL, (void*)menu_get_label(n, -1), "%p");
        ASSERT_EQ_FMT(NULL, (void*)menu_get_label(n, 2), "%p");

        // Calling menu_init again replaces the previous items.
        ASSERT(menu_init(n));
        ASSERT_EQ(2, menu_get_count(n));

        menu_free(n);
        ASSERT_EQ(0, menu_get_count(n));
        ASSERT_EQ_FMT(NULL, (void*)menu_get_label(n, 0), "%p");

        notification_unref(n);
        PASS();
}

TEST test_menu_hit_testing(void)
{
        struct notification *n = test_notification("test", 10);
        add_action(n, "key1", "First");

        ASSERT(menu_init(n));
        menu_set_position(n, 0, 10, 20, 100, 30);

        struct menu_item *item = menu_get_at(n, 10, 20);
        ASSERT(item != NULL);
        ASSERT_STR_EQ("key1", item->key);
        ASSERT_STR_EQ("First", item->label);

        ASSERT(menu_get_at(n, 50, 30) != NULL);
        ASSERT(menu_get_at(n, 109, 49) != NULL);
        ASSERT_EQ_FMT(NULL, (void*)menu_get_at(n, 5, 20), "%p");
        ASSERT_EQ_FMT(NULL, (void*)menu_get_at(n, 110, 20), "%p");
        ASSERT_EQ_FMT(NULL, (void*)menu_get_at(n, 10, 50), "%p");

        menu_free(n);
        ASSERT_EQ_FMT(NULL, (void*)menu_get_at(n, 10, 20), "%p");

        notification_unref(n);
        PASS();
}

TEST test_menu_preserves_action_order(void)
{
        struct notification *n = test_notification("test", 10);
        add_action(n, "key1", "First");
        add_action(n, "key2", "Second");
        add_action(n, "key3", "Third");
        g_ptr_array_set_size(n->action_order, 0);
        g_ptr_array_add(n->action_order, g_strdup("key3"));
        g_ptr_array_add(n->action_order, g_strdup("key1"));
        g_ptr_array_add(n->action_order, g_strdup("missing"));
        g_ptr_array_add(n->action_order, g_strdup("key2"));

        ASSERT(menu_init(n));
        ASSERT_EQ(3, menu_get_count(n));
        ASSERT_STR_EQ("Third", menu_get_label(n, 0));
        ASSERT_STR_EQ("First", menu_get_label(n, 1));
        ASSERT_STR_EQ("Second", menu_get_label(n, 2));

        menu_free(n);
        notification_unref(n);
        PASS();
}

TEST test_menu_keyboard_selection(void)
{
        struct notification *n = test_notification("test", 10);
        add_action(n, "key1", "First");
        add_action(n, "key2", "Second");
        add_action(n, "key3", "Third");
        add_action(n, "key4", "Fourth");

        ASSERT(menu_init(n));
        n->menu_per_row = 2;
        ASSERT_EQ(0, n->selected_menu);

        ASSERT(menu_move_selection(n, MENU_DIRECTION_RIGHT));
        ASSERT_EQ(1, n->selected_menu);
        ASSERT(menu_move_selection(n, MENU_DIRECTION_DOWN));
        ASSERT_EQ(3, n->selected_menu);
        ASSERT(menu_move_selection(n, MENU_DIRECTION_UP));
        ASSERT_EQ(1, n->selected_menu);
        ASSERT(menu_move_selection(n, MENU_DIRECTION_LEFT));
        ASSERT_EQ(0, n->selected_menu);
        ASSERT(menu_move_selection(n, MENU_DIRECTION_LEFT));
        ASSERT_EQ(3, n->selected_menu);

        struct menu_item *selected = menu_get_selected(n);
        ASSERT(selected != NULL);
        ASSERT_STR_EQ("key4", selected->key);

        // Selection survives menu reinitialization.
        ASSERT(menu_init(n));
        ASSERT_EQ(3, n->selected_menu);
        ASSERT_STR_EQ("key4", menu_get_selected(n)->key);

        // Clicking an item moves the selection to it.
        ASSERT_EQ_FMT(NULL, (void*)menu_get_at(n, 0, 0), "%p");
        menu_set_position(n, 1, 0, 0, 10, 10);
        ASSERT(menu_set_selected(n, menu_get_at(n, 5, 5)));
        ASSERT_EQ(1, n->selected_menu);
        struct menu_item foreign = { 0 };
        ASSERT_FALSE(menu_set_selected(n, &foreign));

        menu_free(n);
        notification_unref(n);
        PASS();
}

TEST test_menu_keyboard_incomplete_last_row(void)
{
        struct notification *n = test_notification("test", 10);
        for (int i = 0; i < 5; i++) {
                char *key = g_strdup_printf("key%d", i);
                char *label = g_strdup_printf("Label %d", i);
                add_action(n, key, label);
                g_free(key);
                g_free(label);
        }

        ASSERT(menu_init(n));
        n->menu_per_row = 4;

        // No button below column 1 in the last row: clamp to the nearest
        // existing button in that row instead of ignoring the key press.
        n->selected_menu = 1;
        ASSERT(menu_move_selection(n, MENU_DIRECTION_DOWN));
        ASSERT_EQ(4, n->selected_menu);

        // Moving down from the last row wraps back to the first row.
        ASSERT(menu_move_selection(n, MENU_DIRECTION_DOWN));
        ASSERT_EQ(0, n->selected_menu);

        menu_free(n);
        notification_unref(n);
        PASS();
}

TEST test_menu_single_item_does_not_move(void)
{
        struct notification *n = test_notification("test", 10);
        add_action(n, "key1", "First");

        ASSERT(menu_init(n));
        n->menu_per_row = 1;
        ASSERT_FALSE(menu_move_selection(n, MENU_DIRECTION_RIGHT));
        ASSERT_FALSE(menu_move_selection(n, MENU_DIRECTION_DOWN));
        ASSERT_EQ(0, n->selected_menu);

        menu_free(n);
        notification_unref(n);
        PASS();
}

TEST test_menu_invalidated_with_actions(void)
{
        struct notification *n = test_notification("test", 10);
        add_action(n, "key1", "First");
        ASSERT(menu_init(n));
        ASSERT_EQ(1, menu_get_count(n));

        notification_invalidate_actions(n);
        ASSERT_EQ(0, menu_get_count(n));
        ASSERT_EQ_FMT(NULL, (void*)n->menu_items, "%p");

        notification_unref(n);
        PASS();
}

SUITE(suite_menu)
{
        RUN_TEST(test_menu_init_empty);
        RUN_TEST(test_menu_init_and_lookup);
        RUN_TEST(test_menu_hit_testing);
        RUN_TEST(test_menu_preserves_action_order);
        RUN_TEST(test_menu_keyboard_selection);
        RUN_TEST(test_menu_keyboard_incomplete_last_row);
        RUN_TEST(test_menu_single_item_does_not_move);
        RUN_TEST(test_menu_invalidated_with_actions);
}
