#include "../src/draw.c"
#include "greatest.h"
#include "helpers.h"
#include "queues.h"
#include <cairo.h>

#if WAYLAND_ONLY
#include "../src/wayland/wl.h"
#else
#include "../src/x11/x.h"
#endif

cairo_t *c;

static double dummy_scale = 1;
double get_dummy_scale(void) { return dummy_scale; }

const struct screen_info* noop_screen(void) {
        static struct screen_info i = { .w = 1920, .h = 1080, .dpi = 96 };
        i.dpi = 96 * dummy_scale;
        return &i;
}

const struct output dummy_output = {
#if !X11_SUPPORT
        wl_init,
        wl_deinit,

        wl_win_create,
        wl_win_destroy,

        wl_win_show,
        wl_win_hide,

        wl_display_surface,
        wl_win_get_context,

        noop_screen,

        wl_is_idle,
        wl_have_fullscreen_window,
#else
        x_setup,
        x_free,

        x_win_create,
        x_win_destroy,

        x_win_show,
        x_win_hide,

        x_display_surface,
        x_win_get_context,

        noop_screen,

        x_is_idle,
        have_fullscreen_window,
#endif

        get_dummy_scale,
};

GSList *get_dummy_layouts(GSList *notifications)
{
        GSList *layouts = NULL;

        for (GSList *iter = notifications; iter; iter = iter->next) {
                struct colored_layout *cl = layout_from_notification(c, iter->data);
                layouts = g_slist_append(layouts, cl);

        }
        return layouts;
}

struct length get_small_max_height(void)
{
        // to keep test calculations simpler, set max height small to
        // only test cases where height is not dynamically determined
        // by notification content
        // future tests targeting dynamic sizing logic could be added
        // to address this limitation
        struct length height = { 0, 10 };
        return height;
}

int get_expected_dimension_height(int layout_count, int height)
{
        // assumes height == notification height, see get_small_max_height
        int separator_height = (layout_count - 1) * settings.separator_height;
        int total_gap_size = (layout_count - 1) * settings.gap_size;
        height *= layout_count;
        int frame_width_total_height;
        int expected_height;
        if(settings.gap_size) {
                frame_width_total_height = layout_count * (2 * settings.frame_width);
                expected_height = height + frame_width_total_height + total_gap_size;
        } else {
                frame_width_total_height = 2 * settings.frame_width;
                expected_height = separator_height + height + frame_width_total_height;
        }
        return expected_height;
}

int get_expected_dimension_y_offset(int layout_count)
{
        // assumes settings.height == notification height, see get_small_max_height
        int expected_y = layout_count * settings.height.max;
        if(settings.gap_size) {
                expected_y += (layout_count * (2 * settings.frame_width));
                expected_y += (layout_count * settings.gap_size);
        } else {
                expected_y += (2 * settings.frame_width);
                expected_y += (layout_count * settings.separator_height);
        }
        return expected_y;
}

TEST test_layout_from_notification(void)
{
        struct notification *n = test_notification_with_icon("test", 10);
        n->icon_position = ICON_LEFT;
        ASSERT(n->icon);
        n->text_to_render = g_strdup("i");
        struct colored_layout *cl = layout_from_notification(c, n);
        ASSERT(cl->icon);
        free_colored_layout(cl);
        notification_unref(n);
        PASS();
}

TEST test_layout_from_notification_icon_off(void)
{
        struct notification *n = test_notification_with_icon("test", 10);
        n->icon_position = ICON_OFF;
        ASSERT(n->icon);
        n->text_to_render = g_strdup("");
        struct colored_layout *cl = layout_from_notification(c, n);
        ASSERT_FALSE(cl->icon);
        free_colored_layout(cl);
        notification_unref(n);
        PASS();
}

TEST test_layout_from_notification_no_icon(void)
{
        struct notification *n = test_notification("test", 10);
        n->icon_position = ICON_LEFT;
        ASSERT_FALSE(n->icon);
        n->text_to_render = g_strdup("");
        struct colored_layout *cl = layout_from_notification(c, n);
        ASSERT_FALSE(cl->icon);

        free_colored_layout(cl);
        notification_unref(n);
        PASS();
}

static const struct screen_info *wide_dummy_screen(void)
{
        static const struct screen_info screen = { .w = 1920, .dpi = 96 };
        return &screen;
}

TEST test_calculate_dimensions_width_adds_two_frames(void)
{
        const struct length original_width = settings.width;
        const int original_frame_width = settings.frame_width;
        const struct output *original_output = output;
        struct output wide_output = dummy_output;
        wide_output.get_active_screen = wide_dummy_screen;
        output = &wide_output;

        settings.width = (struct length){ 435, 435 };
        settings.frame_width = 2;
        struct notification *n = test_notification("test", 10);
        n->text_to_render = g_strdup("Fixed-width notification");
        struct colored_layout *cl = layout_from_notification(c, n);
        GSList *layouts = g_slist_prepend(NULL, cl);
        struct dimensions dim = calculate_dimensions(layouts);

        g_slist_free_full(layouts, free_colored_layout);
        notification_unref(n);
        settings.width = original_width;
        settings.frame_width = original_frame_width;
        output = original_output;

        ASSERT_EQ(439, dim.w);
        PASS();
}

TEST test_calculate_dimensions_height_no_gaps(void)
{
        struct length original_height = settings.height;
        bool orginal_gap_size = settings.gap_size;
        settings.height = get_small_max_height();
        settings.gap_size = 10;

        int layout_count;
        GSList *notifications;
        GSList *layouts;
        struct dimensions dim;
        int expected_height;

        layout_count = 1;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.max);
        ASSERT(dim.h == expected_height);
        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);

        layout_count = 2;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.max);
        ASSERT(dim.h == expected_height);
        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);

        layout_count = 3;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.max);
        ASSERT(dim.h == expected_height);
        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);

        settings.gap_size = orginal_gap_size;
        settings.height = original_height;

        PASS();
}

TEST test_calculate_dimensions_height_gaps(void)
{
        struct length original_height = settings.height;
        bool orginal_gap_size = settings.gap_size;
        settings.height = get_small_max_height();
        settings.gap_size = 10;

        int layout_count;
        GSList *notifications;
        GSList *layouts;
        struct dimensions dim;
        int expected_height;

        layout_count = 1;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.max);
        ASSERT(dim.h == expected_height);
        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);

        layout_count = 2;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.max);
        ASSERT(dim.h == expected_height);
        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);

        layout_count = 3;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.max);
        ASSERT(dim.h == expected_height);

        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);
        settings.gap_size = orginal_gap_size;
        settings.height = original_height;

        PASS();
}

TEST test_layout_render_no_gaps(void)
{
        struct length original_height = settings.height;
        bool orginal_gap_size = settings.gap_size;
        settings.height = get_small_max_height();
        settings.gap_size = 0;

        int layout_count;
        GSList *notifications;
        GSList *layouts;
        struct dimensions dim;
        cairo_surface_t *image_surface;
        int expected_y;

        layout_count = 3;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        image_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);

        enum corner_pos corners = C_TOP | _C_FIRST;
        for (GSList *iter = layouts; iter; iter = iter->next) {
                struct colored_layout *cl_this = iter->data;
                struct colored_layout *cl_next = iter->next ? iter->next->data : NULL;

                if (!cl_next)
                        corners |= C_BOT | _C_LAST;
                dim = layout_render(image_surface, cl_this, cl_next, dim, corners);

                corners &= ~(C_TOP | _C_FIRST);
        }

        expected_y = get_expected_dimension_y_offset(layout_count);
        ASSERT(dim.y == expected_y);

        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);
        cairo_surface_destroy(image_surface);
        settings.gap_size = orginal_gap_size;
        settings.height = original_height;

        PASS();
}

TEST test_calculate_dimensions_height_min(void)
{
        struct length original_height = settings.height;
        bool orginal_gap_size = settings.gap_size;
        // NOTE: Should be big enough to fit the notification nicely
        settings.height.min = 100;
        settings.height.max = 200;
        settings.gap_size = 0;

        int layout_count;
        GSList *notifications;
        GSList *layouts;
        struct dimensions dim;
        int expected_height;

        layout_count = 1;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.min);
        ASSERT(dim.h == expected_height);
        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);

        layout_count = 2;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.min);
        ASSERT(dim.h == expected_height);
        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);

        layout_count = 3;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        expected_height = get_expected_dimension_height(layout_count, settings.height.min);
        ASSERT(dim.h == expected_height);

        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);
        settings.gap_size = orginal_gap_size;
        settings.height = original_height;

        PASS();
}

TEST test_layout_render_gaps(void)
{
        struct length original_height = settings.height;
        bool orginal_gap_size = settings.gap_size;
        settings.height = get_small_max_height();
        settings.gap_size = 10;

        int layout_count;
        GSList *notifications;
        GSList *layouts;
        struct dimensions dim;
        cairo_surface_t *image_surface;
        int expected_y;

        layout_count = 3;
        notifications = get_dummy_notifications(layout_count);
        layouts = get_dummy_layouts(notifications);
        dim = calculate_dimensions(layouts);
        image_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);

        for (GSList *iter = layouts; iter; iter = iter->next) {
                struct colored_layout *cl_this = iter->data;
                struct colored_layout *cl_next = iter->next ? iter->next->data : NULL;

                dim = layout_render(image_surface, cl_this, cl_next, dim, C_ALL);
        }

        expected_y = get_expected_dimension_y_offset(layout_count);
        ASSERT(dim.y == expected_y);

        g_slist_free_full(layouts, free_colored_layout);
        g_slist_free_full(notifications, free_dummy_notification);
        cairo_surface_destroy(image_surface);
        settings.gap_size = orginal_gap_size;
        settings.height = original_height;

        PASS();
}


static struct notification *test_notification_with_actions(int count, const char *prefix)
{
        struct notification *n = test_notification("test", 10);
        g_free(n->text_to_render);
        n->text_to_render = g_strdup("dummy layout");
        for (int i = 0; i < count; i++) {
                char *key = g_strdup_printf("key%d", i);
                char *label = g_strdup_printf("%s%d", prefix, i);
                g_hash_table_insert(n->actions, key, label);
                g_ptr_array_add(n->action_order, g_strdup(key));
        }
        return n;
}

static void setup_menu_test_settings(void)
{
        settings.enable_menu = true;
        settings.menu_key_navigation = true;
        settings.menu_height = 20;
        settings.padding = 4;
        settings.h_padding = 8;
        settings.menu_min_width = 50;
        settings.menu_max_width = 100;
        settings.menu_max_per_row = 4;
        settings.menu_max_rows = 5;
        settings.menu_frame_width = 1;
        settings.menu_frame_color = (struct color){ 0, 0, 0, 1 };
        settings.menu_bg_color = (struct separator_color_data){ .type = SEP_FRAME };
        settings.menu_fg_color = (struct separator_color_data){ .type = SEP_FOREGROUND };
        settings.width = (struct length){ 0, 300 };
        settings.height = (struct length){ 0, 300 };
        settings.frame_width = 2;
        settings.corner_radius = 0;
        settings.corners = C_ALL;
        settings.progress_bar = false;
        settings.gap_size = 0;
        settings.separator_height = 2;
}

TEST test_calculate_menu_height(void)
{
        struct settings saved = settings;
        dummy_scale = 1;
        setup_menu_test_settings();

        // The long labels force the maximum button width (100px). With a
        // content width of 300px and h_padding 8, two buttons fit per row.
        int action_counts[] = { 1, 2, 3, 5, 10 };
        int expected_heights[] = { 24, 24, 48, 72, 120 };
        for (size_t i = 0; i < G_N_ELEMENTS(action_counts); i++) {
                struct notification *n =
                        test_notification_with_actions(action_counts[i], "A very long action label ");
                struct colored_layout *cl = layout_from_notification(c, n);
                ASSERT_EQ(expected_heights[i], calculate_menu_height(cl));
                free_colored_layout(cl);
                notification_unref(n);
        }

        // Too many rows for the configured maximum: fall back to the context
        // menu instead of drawing an incomplete built-in menu.
        struct notification *too_many =
                test_notification_with_actions(16, "A very long action label ");
        struct colored_layout *cl = layout_from_notification(c, too_many);
        ASSERT_EQ(0, calculate_menu_height(cl));
        free_colored_layout(cl);
        notification_unref(too_many);

        // A narrower notification only fits one button per row.
        settings.width.max = 100;
        struct notification *narrow =
                test_notification_with_actions(3, "A very long action label ");
        cl = layout_from_notification(c, narrow);
        ASSERT_EQ(3 * 24, calculate_menu_height(cl));
        free_colored_layout(cl);
        notification_unref(narrow);

        // The menu is hidden when it does not fit into the maximum height.
        settings.width.max = 300;
        settings.height.max = 40;
        struct notification *too_tall =
                test_notification_with_actions(5, "A very long action label ");
        cl = layout_from_notification(c, too_tall);
        ASSERT_EQ(0, calculate_menu_height(cl));
        free_colored_layout(cl);
        notification_unref(too_tall);

        struct notification *fits =
                test_notification_with_actions(1, "A very long action label ");
        cl = layout_from_notification(c, fits);
        ASSERT_EQ(24, calculate_menu_height(cl));
        free_colored_layout(cl);
        notification_unref(fits);
        settings.height.max = 300;

        settings.enable_menu = false;
        struct notification *disabled =
                test_notification_with_actions(1, "A very long action label ");
        cl = layout_from_notification(c, disabled);
        ASSERT_EQ(0, calculate_menu_height(cl));
        free_colored_layout(cl);
        notification_unref(disabled);

        struct notification *no_actions = test_notification_with_actions(0, "unused");
        cl = layout_from_notification(c, no_actions);
        ASSERT_EQ(0, calculate_menu_height(cl));
        free_colored_layout(cl);
        notification_unref(no_actions);

        settings = saved;
        PASS();
}

TEST test_calculate_max_button_width_uses_pango_metrics(void)
{
        struct settings saved = settings;
        dummy_scale = 1;
        setup_menu_test_settings();
        settings.menu_min_width = 1;
        settings.menu_max_width = 10000;
        settings.h_padding = 0;

        PangoFontDescription *old_font = pango_fdesc;
        pango_fdesc = pango_font_description_from_string("Sans 8");

        struct notification *n_i = test_notification_with_actions(1, "iiiiiiiiii");
        struct colored_layout *cl_i = layout_from_notification(c, n_i);
        int width_i = calculate_max_button_width(cl_i);

        struct notification *n_w = test_notification_with_actions(1, "WWWWWWWWWW");
        struct colored_layout *cl_w = layout_from_notification(c, n_w);
        int width_w = calculate_max_button_width(cl_w);

        ASSERT(width_i > 0);
        ASSERT(width_w > width_i);

        free_colored_layout(cl_i);
        free_colored_layout(cl_w);
        notification_unref(n_i);
        notification_unref(n_w);
        pango_font_description_free(pango_fdesc);
        pango_fdesc = old_font;
        settings = saved;
        PASS();
}

TEST test_calculate_max_button_width_includes_padding(void)
{
        struct settings saved = settings;
        dummy_scale = 1;
        setup_menu_test_settings();
        settings.menu_min_width = 1;
        settings.menu_max_width = 10000;
        settings.padding = 4;

        PangoFontDescription *old_font = pango_fdesc;
        pango_fdesc = pango_font_description_from_string("Sans 8");

        struct notification *n = test_notification_with_actions(1, "Action");
        struct colored_layout *cl = layout_from_notification(c, n);
        const char *label = menu_get_label(n, 0);
        int text_width = measure_menu_label_width(cl, label, 1);

        ASSERT_EQ(text_width + 2 * settings.padding,
                  calculate_max_button_width(cl));

        free_colored_layout(cl);
        notification_unref(n);
        pango_font_description_free(pango_fdesc);
        pango_fdesc = old_font;
        settings = saved;
        PASS();
}

TEST test_calculate_dimensions_includes_menu(void)
{
        struct settings saved = settings;
        dummy_scale = 1;
        setup_menu_test_settings();

        struct notification *n =
                test_notification_with_actions(2, "A very long action label ");
        struct colored_layout *cl = layout_from_notification(c, n);
        int menu_height = calculate_menu_height(cl);
        ASSERT(menu_height > 0);

        struct dimensions dim = calculate_notification_dimensions(cl, 1);
        ASSERT(dim.h >= menu_height);
        ASSERT_EQ(dim.h, n->displayed_height);

        free_colored_layout(cl);
        notification_unref(n);
        settings = saved;
        PASS();
}

TEST test_menu_rendering_is_scale_independent(void)
{
        struct settings saved = settings;
        setup_menu_test_settings();

        struct notification *n =
                test_notification_with_actions(5, "A very long action label ");
        cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1000, 1000);
        cairo_t *ct = cairo_create(surface);

        dummy_scale = 1;
        struct colored_layout *cl1 = layout_from_notification(c, n);
        n->displayed_top = 5;
        render_content(ct, cl1, 300, 300, 1);
        ASSERT_EQ(5, menu_get_count(n));
        int x1[5], y1[5], w1[5], h1[5];
        for (int i = 0; i < 5; i++) {
                struct menu_item *item = &g_array_index(n->menu_items, struct menu_item, i);
                x1[i] = item->x;
                y1[i] = item->y;
                w1[i] = item->width;
                h1[i] = item->height;
        }
        free_colored_layout(cl1);

        dummy_scale = 2;
        struct colored_layout *cl2 = layout_from_notification(c, n);
        n->displayed_top = 5;
        render_content(ct, cl2, 300, 300, 2);
        ASSERT_EQ(5, menu_get_count(n));
        for (int i = 0; i < 5; i++) {
                struct menu_item *item = &g_array_index(n->menu_items, struct menu_item, i);
                ASSERT_EQ(x1[i], item->x);
                ASSERT_EQ(y1[i], item->y);
                ASSERT_EQ(w1[i], item->width);
                ASSERT_EQ(h1[i], item->height);
                ASSERT(item->width > 0);
                ASSERT(item->width <= 300);
                ASSERT(item->height == settings.menu_height);
        }
        // Long button labels are ellipsized on a single line instead of
        // wrapping or overflowing the button.
        ASSERT_EQ(1, pango_layout_get_line_count(cl2->l));
        int label_width = 0, label_height = 0;
        pango_layout_get_pixel_size(cl2->l, &label_width, &label_height);
        int inner_width = w1[4] - 2 * settings.padding;
        ASSERT(inner_width > 0);
        ASSERT(label_width <= 2 * inner_width);
        ASSERT(label_height <= settings.menu_height * 2);
        free_colored_layout(cl2);

        dummy_scale = 1;
        cairo_destroy(ct);
        cairo_surface_destroy(surface);
        notification_unref(n);
        settings = saved;
        PASS();
}

TEST test_menu_button_width_bounds_and_alignment(void)
{
        struct settings saved = settings;
        dummy_scale = 1;
        setup_menu_test_settings();
        settings.width = (struct length){ 300, 300 };
        settings.menu_max_per_row = 2;

        struct notification *n = test_notification_with_actions(2, "A");
        struct colored_layout *cl = layout_from_notification(c, n);
        cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 400, 400);
        cairo_t *ct = cairo_create(surface);
        render_content(ct, cl, 300, 300, 1);

        struct menu_item *i0 = &g_array_index(n->menu_items, struct menu_item, 0);
        struct menu_item *i1 = &g_array_index(n->menu_items, struct menu_item, 1);
        ASSERT_EQ(settings.menu_max_width, i0->width);
        ASSERT_EQ(settings.menu_max_width, i1->width);
        ASSERT_EQ(settings.h_padding, i1->x - (i0->x + i0->width));
        // Centered row: left and right margins are equal.
        ASSERT_EQ(i0->x - settings.frame_width,
                 300 - (i1->x - settings.frame_width + i1->width));

        free_colored_layout(cl);
        notification_unref(n);
        cairo_destroy(ct);
        cairo_surface_destroy(surface);

        // Last row with a single button is capped and centered too.
        n = test_notification_with_actions(5, "A");
        cl = layout_from_notification(c, n);
        surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 400, 400);
        ct = cairo_create(surface);
        render_content(ct, cl, 300, 300, 1);
        struct menu_item *last = &g_array_index(n->menu_items, struct menu_item, 4);
        ASSERT_EQ(settings.menu_max_width, last->width);
        ASSERT_EQ(settings.frame_width + (300 - (settings.menu_max_width +
                  2 * settings.h_padding)) / 2 + settings.h_padding, last->x);

        free_colored_layout(cl);
        notification_unref(n);
        cairo_destroy(ct);
        cairo_surface_destroy(surface);
        settings = saved;
        PASS();
}

TEST test_menu_dynamic_width_widens_notification(void)
{
        struct settings saved = settings;
        dummy_scale = 1;
        setup_menu_test_settings();
        settings.width = (struct length){ 0, 300 };
        settings.menu_min_width = 50;
        settings.menu_max_width = 100;

        struct notification *n = test_notification_with_actions(3, "A");
        g_free(n->text_to_render);
        n->text_to_render = g_strdup("");
        struct colored_layout *cl = layout_from_notification(c, n);

        struct dimensions dim = calculate_notification_dimensions(cl, 1);
        ASSERT_EQ(3 * settings.menu_min_width + 4 * settings.h_padding, dim.w);
        ASSERT_EQ(settings.menu_height + settings.padding,
                  calculate_menu_height(cl));

        cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 200, 400);
        cairo_t *ct = cairo_create(surface);
        render_content(ct, cl, dim.w, 300, 1);
        for (int i = 0; i < 3; i++) {
                struct menu_item *item = &g_array_index(n->menu_items, struct menu_item, i);
                ASSERT_EQ(settings.menu_min_width, item->width);
        }

        free_colored_layout(cl);
        notification_unref(n);
        cairo_destroy(ct);
        cairo_surface_destroy(surface);
        settings = saved;
        PASS();
}

TEST test_menu_keyboard_focus_only_first_notification(void)
{
        struct settings saved = settings;
        dummy_scale = 1;
        setup_menu_test_settings();
        settings.enable_menu = true;
        settings.menu_key_navigation = true;
        queues_init();

        struct notification *n1 = test_notification("first notification", 10);
        struct notification *n2 = test_notification("second notification", 10);
        g_free(n1->text_to_render);
        n1->text_to_render = g_strdup("first layout");
        g_free(n2->text_to_render);
        n2->text_to_render = g_strdup("second layout");
        g_hash_table_insert(n1->actions, g_strdup("a1"), g_strdup("Action 1"));
        g_hash_table_insert(n2->actions, g_strdup("b1"), g_strdup("Action 2"));
        g_ptr_array_add(n1->action_order, g_strdup("a1"));
        g_ptr_array_add(n2->action_order, g_strdup("b1"));
        struct colored_layout *cl1 = layout_from_notification(c, n1);
        struct colored_layout *cl2 = layout_from_notification(c, n2);
        n1->menu_per_row = 1;
        n2->menu_per_row = 1;

        queues_notification_insert(n1, STATUS_NORMAL);
        queues_notification_insert(n2, STATUS_NORMAL);
        queues_update(STATUS_NORMAL, time_monotonic_now());

        ASSERT(input_get_menu_notification() == n1);
        ASSERT(menu_button_is_selected(cl1, 0));
        ASSERT_FALSE(menu_button_is_selected(cl2, 0));

        // If the first notification no longer has a menu, focus moves to n2.
        n1->menu_per_row = 0;
        ASSERT(input_get_menu_notification() == n2);
        ASSERT_FALSE(menu_button_is_selected(cl1, 0));
        ASSERT(menu_button_is_selected(cl2, 0));

        free_colored_layout(cl1);
        free_colored_layout(cl2);
        queues_teardown();
        settings = saved;
        PASS();
}

SUITE(suite_draw)
{
        output = &dummy_output;
        pango_fdesc = pango_font_description_from_string("Monospace 8");
        cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
        c = cairo_create(s);

        SHUFFLE_TESTS(time(NULL), {
                        RUN_TEST(test_layout_from_notification);
                        RUN_TEST(test_layout_from_notification_icon_off);
                        RUN_TEST(test_layout_from_notification_no_icon);
                        RUN_TEST(test_calculate_dimensions_width_adds_two_frames);
                        RUN_TEST(test_calculate_dimensions_height_no_gaps);
                        RUN_TEST(test_calculate_dimensions_height_gaps);
                        RUN_TEST(test_calculate_dimensions_height_min);
                        RUN_TEST(test_layout_render_no_gaps);
                        RUN_TEST(test_layout_render_gaps);
                        RUN_TEST(test_calculate_menu_height);
                        RUN_TEST(test_calculate_max_button_width_uses_pango_metrics);
                        RUN_TEST(test_calculate_max_button_width_includes_padding);
                        RUN_TEST(test_calculate_dimensions_includes_menu);
                        RUN_TEST(test_menu_rendering_is_scale_independent);
                        RUN_TEST(test_menu_button_width_bounds_and_alignment);
                        RUN_TEST(test_menu_dynamic_width_widens_notification);
                        RUN_TEST(test_menu_keyboard_focus_only_first_notification);
        });

        pango_font_description_free(pango_fdesc);
        pango_fdesc = NULL;
}
