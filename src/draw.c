/* SPDX-License-Identifier: BSD-3-Clause */
/**
 * @file
 * @copyright Copyright 2018-2026 Dunst contributors
 * @license BSD-3-Clause
 */

#include <assert.h>
#include <math.h>
#include <pango/pango-attributes.h>
#include <pango/pangocairo.h>
#include <pango/pango-font.h>
#include <pango/pango-layout.h>
#include <pango/pango-types.h>
#include <stdlib.h>
#include <inttypes.h>
#include <glib.h>

#include "draw.h"
#include "dunst.h"
#include "icon.h"
#include "input.h"
#include "log.h"
#include "markup.h"
#include "notification.h"
#include "queues.h"
#include "output.h"
#include "settings.h"
#include "utils.h"
#include "icon-lookup.h"
#include "menu.h"

struct colored_layout {
        PangoLayout *l;
        char *text;
        PangoAttrList *attr;
        cairo_surface_t *icon;
        struct notification *n;
        bool is_xmore;
        int menu_area_width;
};

const struct output *output;
window win;

PangoFontDescription *pango_fdesc;

static int calculate_menu_height(const struct colored_layout *cl);
static int calculate_max_button_width(const struct colored_layout *cl);
static int calculate_menu_per_row(const struct colored_layout *cl);
static int calculate_menu_per_row_for_width(const struct colored_layout *cl,
                                           int area_width);
static int calculate_menu_rows(const struct colored_layout *cl);

// NOTE: Saves some characters
#define COLOR(cl, field) (cl)->n->colors.field

void load_icon_themes(void)
{
        bool loaded_theme = false;

        for (int i = 0; settings.icon_theme[i] != NULL; i++) {
                char *theme = settings.icon_theme[i];
                int theme_index = load_icon_theme(theme);
                if (theme_index >= 0) {
                        LOG_I("Adding icon theme %s", theme);
                        add_default_theme(theme_index);
                        loaded_theme = true;
                }
        }
        if (!loaded_theme) {
                int theme_index = load_icon_theme("hicolor");
                add_default_theme(theme_index);
        }

}

char *color_to_string(struct color c, char buf[10])
{
        if (!COLOR_VALID(c)) return NULL;

        g_snprintf(buf, 10, "#%02x%02x%02x%02x",
                        (int)(c.r * 255),
                        (int)(c.g * 255),
                        (int)(c.b * 255),
                        (int)(c.a * 255));
        return buf;
}

struct gradient *gradient_alloc(size_t length)
{
        if (length == 0)
                return NULL;

        struct gradient *grad = g_rc_box_alloc(sizeof(struct gradient) + length * sizeof(struct color));

        grad->length = length;
        grad->pattern = NULL;

        return grad;
}

struct gradient *gradient_acquire(struct gradient *grad)
{
        return grad != NULL ? g_rc_box_acquire(grad) : NULL;
}

static void gradient_free(struct gradient *grad)
{
        if (grad->pattern)
                cairo_pattern_destroy(grad->pattern);
}

void gradient_release(struct gradient *grad)
{
        if (grad != NULL)
                g_rc_box_release_full(grad, (GDestroyNotify)gradient_free);
}

void gradient_pattern(struct gradient *grad)
{
        if (grad->length == 1) {
                grad->pattern = cairo_pattern_create_rgba(grad->colors[0].r,
                                                          grad->colors[0].g,
                                                          grad->colors[0].b,
                                                          grad->colors[0].a);
        } else {
                grad->pattern = cairo_pattern_create_linear(0, 0, 1, 0);
                for (size_t i = 0; i < grad->length; i++) {
                        double offset = i  / (double)(grad->length - 1);
                        cairo_pattern_add_color_stop_rgba(grad->pattern,
                                                          offset,
                                                          grad->colors[i].r,
                                                          grad->colors[i].g,
                                                          grad->colors[i].b,
                                                          grad->colors[i].a);
                }
        }
}

char *gradient_to_string(const struct gradient *grad)
{
        if (!GRADIENT_VALID(grad)) return NULL;

        int max = grad->length * 11 + 1;
        char *buf = g_malloc(max);

        for (size_t i = 0, j = 0; i < grad->length; i++) {
                j += g_snprintf(buf + j, max - j, "#%02x%02x%02x%02x",
                                  (int)(grad->colors[i].r * 255),
                                  (int)(grad->colors[i].g * 255),
                                  (int)(grad->colors[i].b * 255),
                                  (int)(grad->colors[i].a * 255));

                if (i != grad->length - 1) {
                        j += g_snprintf(buf + j, max - j, ", ");
                }
        }

        return buf;
}

void draw_setup(void)
{
        const struct output *out = output_create(settings.force_xwayland);
        output = out;

        win = out->win_create();

        LOG_D("Trying to load font: '%s'", settings.font);
        pango_fdesc = pango_font_description_from_string(settings.font);
        LOG_D("Loaded closest matching font: '%s'", pango_font_description_get_family(pango_fdesc));

        if (settings.enable_recursive_icon_lookup)
                load_icon_themes();
}

static inline double color_apply_delta(double base, double delta)
{
        base += delta;
        if (base > 1)
                base = 1;
        if (base < 0)
                base = 0;

        return base;
}

static struct color calculate_foreground_color(struct color bg)
{
        double c_delta = 0.1;
        struct color fg = bg;

        /* do we need to darken or brighten the colors? */
        bool darken = (bg.r + bg.g + bg.b) / 3 > 0.5;

        int signedness = darken ? -1 : 1;

        fg.r = color_apply_delta(fg.r, c_delta * signedness);
        fg.g = color_apply_delta(fg.g, c_delta * signedness);
        fg.b = color_apply_delta(fg.b, c_delta * signedness);

        return fg;
}

static struct color layout_get_sepcolor(struct colored_layout *cl,
                                        struct colored_layout *cl_next)
{
        switch (settings.sep_color.type) {
                case SEP_FRAME:
                        return COLOR(cl_next->n->urgency > cl->n->urgency ? cl_next : cl, frame);
                case SEP_CUSTOM:
                        return settings.sep_color.color;
                case SEP_FOREGROUND:
                        return COLOR(cl, fg);
                case SEP_AUTO:
                        return calculate_foreground_color(COLOR(cl, bg));
                default:
                        LOG_E("Invalid %s enum value in %s:%d", "sep_color", __FILE__, __LINE__);
                        break;
        }
}

static int get_horizontal_text_icon_padding(struct notification *n)
{
        bool horizontal_icon = (
                n->icon && (n->icon_position == ICON_LEFT || n->icon_position == ICON_RIGHT)
        );
        if (settings.text_icon_padding && horizontal_icon) {
                return settings.text_icon_padding;
        } else {
                return settings.h_padding;
        }
}

static int get_vertical_text_icon_padding(struct notification *n)
{
        bool vertical_icon = n->icon && (n->icon_position == ICON_TOP);
        if (settings.text_icon_padding && vertical_icon) {
                return settings.text_icon_padding;
        } else {
                return settings.padding;
        }
}

static bool have_progress_bar(const struct colored_layout *cl)
{
        return (cl->n->progress >= 0 && settings.progress_bar == true &&
                        !cl->is_xmore);
}

static bool have_built_in_menu(const struct colored_layout *cl)
{
        if (cl->is_xmore || !settings.enable_menu)
                return false;
        if (menu_get_count(cl->n) <= 0)
                return false;

        int rows = calculate_menu_rows(cl);
        if (rows <= 0 || rows > settings.menu_max_rows)
                return false;

        int menu_height = rows * (settings.menu_height + settings.padding);
        int progress_height = have_progress_bar(cl)
                ? settings.progress_bar_height + settings.padding : 0;
        return menu_height + progress_height <= settings.height.max;
}

static void get_text_size(PangoLayout *l, int *w, int *h, double scale) {
        pango_layout_get_pixel_size(l, w, h);
        // scale the size down, because it may be rendered at higher DPI

        if (w)
                *w = ceil(*w / scale);
        if (h)
                *h = ceil(*h / scale);
}

// Set up pango for a given layout.
// @param width The avaiable text width in pixels, used for caluclating alignment and wrapping
// @param height The maximum text height in pixels.
static void layout_setup_pango(PangoLayout *layout, int width, int height,
                bool word_wrap, PangoEllipsizeMode ellipsize_mode,
                PangoAlignment alignment)
{
        double scale = output->get_scale();
        pango_layout_set_wrap(layout, PANGO_WRAP_WORD_CHAR);
        pango_layout_set_width(layout, round(width * scale * PANGO_SCALE));

        // When no height is set, word wrap is turned off
        if (word_wrap)
                pango_layout_set_height(layout, round(height * scale * PANGO_SCALE));

        pango_layout_set_font_description(layout, pango_fdesc);
        pango_layout_set_spacing(layout, round(settings.line_height * scale * PANGO_SCALE));

        pango_layout_set_ellipsize(layout, ellipsize_mode);

        pango_layout_set_alignment(layout, alignment);
}

// Set up the layout of a single notification
// @param width Width of the layout
// @param height Height of the layout
static void layout_setup(struct colored_layout *cl, int width, int height, double scale)
{
        cl->menu_area_width = width;
        int horizontal_padding = get_horizontal_text_icon_padding(cl->n);
        int icon_width = cl->icon ? get_icon_width(cl->icon, scale) + horizontal_padding : 0;
        int text_width = width - 2 * settings.h_padding - (cl->n->icon_position == ICON_TOP ? 0 : icon_width);
        int progress_bar_height = have_progress_bar(cl) ? settings.progress_bar_height + settings.padding : 0;
        int menu_height = calculate_menu_height(cl);
        int max_text_height = MAX(0, settings.height.max - progress_bar_height
                                  - menu_height - 2 * settings.padding);
        layout_setup_pango(cl->l, text_width, max_text_height, cl->n->word_wrap, cl->n->ellipsize, cl->n->alignment);
}

static void free_colored_layout(void *data)
{
        struct colored_layout *cl = data;
        g_object_unref(cl->l);
        pango_attr_list_unref(cl->attr);
        g_free(cl->text);
        g_free(cl);
}

// calculates the minimum dimensions of the notification excluding the frame
static struct dimensions calculate_notification_dimensions(struct colored_layout *cl, double scale)
{
        struct dimensions dim = { 0 };
        layout_setup(cl, settings.width.max, settings.height.max, scale);

        int horizontal_padding = get_horizontal_text_icon_padding(cl->n);
        int icon_width = cl->icon? get_icon_width(cl->icon, scale) + horizontal_padding : 0;
        int icon_height = cl->icon? get_icon_height(cl->icon, scale) : 0;
        int progress_bar_height = have_progress_bar(cl) ? settings.progress_bar_height + settings.padding : 0;

        int vertical_padding;
        if (cl->n->hide_text) {
                vertical_padding = 0;
                dim.text_width = 0;
                dim.text_height = 0;
        } else {
                get_text_size(cl->l, &dim.text_width, &dim.text_height, scale);
                vertical_padding = get_vertical_text_icon_padding(cl->n);
        }

        if (cl->n->icon_position == ICON_TOP && cl->n->icon) {
                dim.h = icon_height + dim.text_height + vertical_padding;
        } else {
                dim.h = MAX(icon_height, dim.text_height);
        }

        dim.h += progress_bar_height + settings.padding * 2;
        dim.w = dim.text_width + icon_width + 2 * settings.h_padding;

        if (have_progress_bar(cl))
                dim.w = MAX(settings.progress_bar_min_width, dim.w);

        dim.w = MAX(settings.width.min, dim.w);
        dim.w = MIN(settings.width.max, dim.w);
        cl->menu_area_width = dim.w;

        // Grow dynamic-width notifications to fit the maximum useful number
        // of columns (bounded by width.max) so buttons do not get squeezed.
        if (settings.enable_menu && !cl->is_xmore &&
                        menu_get_count(cl->n) > 0) {
                int button_width = calculate_max_button_width(cl);
                int max_per_row = calculate_menu_per_row_for_width(cl, settings.width.max);
                int desired_per_row = MIN(menu_get_count(cl->n), max_per_row);
                int needed = desired_per_row * button_width +
                        (desired_per_row + 1) * settings.h_padding;
                if (needed > dim.w) {
                        dim.w = MIN(settings.width.max, needed);
                        cl->menu_area_width = dim.w;
                }
        }

        dim.h += calculate_menu_height(cl);

        dim.h = MAX(settings.height.min, dim.h);
        dim.h = MIN(settings.height.max, dim.h);

        cl->n->displayed_height = dim.h;
        return dim;
}

static struct dimensions calculate_dimensions(GSList *layouts)
{
        int layout_count = g_slist_length(layouts);
        struct dimensions dim = { 0 };
        double scale = output->get_scale();

        dim.corner_radius = settings.corner_radius;

        for (GSList *iter = layouts; iter; iter = iter->next) {
                struct colored_layout *cl = iter->data;
                struct dimensions n_dim = calculate_notification_dimensions(cl, scale);
                dim.h += n_dim.h;
                LOG_D("Notification dimensions %ix%i", n_dim.w, n_dim.h);
                dim.w = MAX(dim.w, n_dim.w);
        }

        dim.w += 2 * settings.frame_width;
        dim.corner_radius = MIN(dim.corner_radius, dim.h/2);

        /* clamp max width to screen width */
        const struct screen_info *scr = output->get_active_screen();
        int max_width = round(scr->w / scale) - settings.offset.x;
        if (dim.w > max_width) {
                dim.w = max_width;
        }

        if (settings.gap_size) {
                int extra_frame_height = layout_count * (2 * settings.frame_width);
                int extra_gap_height = (layout_count * settings.gap_size) - settings.gap_size;
                int total_extra_height = extra_frame_height + extra_gap_height;
                dim.h += total_extra_height;
        } else {
                dim.h += 2 * settings.frame_width;
                dim.h += (layout_count - 1) * settings.separator_height;
        }

        return dim;
}

static PangoLayout *layout_create(cairo_t *c)
{
        const struct screen_info *screen = output->get_active_screen();

        PangoContext *context = pango_cairo_create_context(c);
        pango_cairo_context_set_resolution(context, screen->dpi);

        PangoLayout *layout = pango_layout_new(context);

        g_object_unref(context);

        return layout;
}

static struct colored_layout *layout_init_shared(cairo_t *c, struct notification *n)
{
        struct colored_layout *cl = g_malloc(sizeof(struct colored_layout));
        cl->l = layout_create(c);
        cl->is_xmore = false;
        cl->n = n;
        cl->menu_area_width = settings.width.max;

        // Invalid colors should never reach this point!
        assert(settings.frame_width == 0 || COLOR_VALID(COLOR(cl, frame)));
        assert(!have_progress_bar(cl) || COLOR(cl, highlight) != NULL);
        assert(COLOR_VALID(COLOR(cl, fg)));
        assert(COLOR_VALID(COLOR(cl, bg)));
        return cl;
}

static struct colored_layout *layout_derive_xmore(cairo_t *c, struct notification *n, int qlen)
{
        struct colored_layout *cl = layout_init_shared(c, n);
        cl->text = g_strdup_printf("(%d more)", qlen);
        cl->attr = NULL;
        cl->is_xmore = true;
        cl->icon = NULL;
        pango_layout_set_text(cl->l, cl->text, -1);
        return cl;
}

static struct colored_layout *layout_from_notification(cairo_t *c, struct notification *n)
{

        struct colored_layout *cl = layout_init_shared(c, n);

        if (n->icon_position != ICON_OFF && n->icon) {
                cl->icon = n->icon;
        } else {
                cl->icon = NULL;
        }

        /* markup */
        GError *err = NULL;
        pango_parse_markup(n->text_to_render, -1, 0, &(cl->attr), &(cl->text), NULL, &err);

        if (!err) {
                pango_layout_set_text(cl->l, cl->text, -1);
                pango_attr_list_insert(cl->attr, pango_attr_fallback_new(true));
                pango_layout_set_attributes(cl->l, cl->attr);
        } else {
                /* remove markup and display plain message instead */
                n->text_to_render = markup_strip(n->text_to_render);
                cl->text = NULL;
                cl->attr = pango_attr_list_new();
                pango_attr_list_insert(cl->attr, pango_attr_fallback_new(true));
                pango_layout_set_text(cl->l, n->text_to_render, -1);
                if (n->first_render) {
                        LOG_W("Unable to parse markup: %s", err->message);
                }
                g_error_free(err);
        }

        if (settings.enable_menu)
                menu_init(n);

        n->first_render = false;
        return cl;
}

static GSList *create_layouts(cairo_t *c)
{
        GSList *layouts = NULL;

        int qlen = queues_length_waiting();
        bool xmore_is_needed = qlen > 0 && settings.indicate_hidden;

        for (const GList *iter = queues_get_displayed();
                        iter; iter = iter->next)
        {
                struct notification *n = iter->data;

                notification_update_text_to_render(n);

                if (!iter->next && xmore_is_needed && settings.notification_limit == 1) {
                        char *new_ttr = g_strdup_printf("%s (%d more)", n->text_to_render, qlen);
                        g_free(n->text_to_render);
                        n->text_to_render = new_ttr;
                }
                layouts = g_slist_append(layouts,
                                layout_from_notification(c, n));
        }

        if (xmore_is_needed && settings.notification_limit != 1) {
                /* append xmore message as new message */
                layouts = g_slist_append(layouts,
                        layout_derive_xmore(c, queues_get_head_waiting(), qlen));
        }

        return layouts;
}


static int layout_get_height(struct colored_layout *cl, double scale)
{
        int h_text = 0;
        int h_icon = 0;
        int h_progress_bar = 0;

        int vertical_padding;
        if (cl->n->hide_text) {
                vertical_padding = 0;
        } else {
                get_text_size(cl->l, NULL, &h_text, scale);
                vertical_padding = get_vertical_text_icon_padding(cl->n);
        }

        if (cl->icon)
                h_icon = get_icon_height(cl->icon, scale);

        if (have_progress_bar(cl)) {
                h_progress_bar = settings.progress_bar_height + settings.padding;
        }

        int h_menu = calculate_menu_height(cl);

        return (cl->n->icon_position == ICON_TOP && cl->n->icon)
                ? h_icon + h_text + h_progress_bar + vertical_padding + h_menu
                : MAX(h_text, h_icon) + h_progress_bar + h_menu;
}

/* Attempt to make internal radius more organic.
 * Simple r-w is not enough for too small r/w ratio.
 * simplifications: r/2 == r - w + w*w / (r * 2) with (w == r)
 * r, w - corner radius & frame width,
 * h  - box height
 */
static int frame_internal_radius (int r, int w, int h)
{
        if (r == 0 || h + (w - r) * 2 == 0)
                return 0;

        // Integer precision scaler, using 1/4 of int size
        const int s = 2 << (8 * sizeof(int) / 4);

        int r1, r2, ret;
        h *= s;
        r *= s;
        w *= s;
        r1 = r - w + w * w / (r * 2);    // w  <  r
        r2 = r * h / (h + (w - r) * 2);  // w  >= r

        ret = (r > w) ? r1 : (r / 2 < r2) ? r / 2 : r2;

        return ret / s;
}

/**
 * A small wrapper around cairo_rectange for drawing a scaled rectangle.
 */
static inline void draw_rect(cairo_t *c, double x, double y, double width, double height, double scale)
{
        cairo_rectangle(c, round(x * scale), round(y * scale), round(width * scale), round(height * scale));
}

/**
 * Create a path on the given cairo context to draw the background of a notification.
 * The top corners will get rounded by `corner_radius`, if `first` is set.
 * Respectably the same for `last` with the bottom corners.
 *
 * TODO: Pass additional frame width information to fix blurry lines due to fractional scaling
 *       X and Y can then be calculated as:  x = round(x*scale) + half_frame_width
 */
void draw_rounded_rect(cairo_t *c, float x, float y, int width, int height, int corner_radius, double scale, enum corner_pos corners)
{
        // Fast path for simple rects
        if (corners == C_NONE || corner_radius <= 0) {
                draw_rect(c, x, y, width, height, scale);
                return;
        }

        width = round(width * scale);
        height = round(height * scale);
        x *= scale;
        y *= scale;
        corner_radius = round(corner_radius * scale);

        // Nothing valid to draw
        if (width <= 0 || height <= 0 || scale <= 0)
                return;

        const double degrees = M_PI / 180.0;

        // This seems to be needed for a problem that occurs mostly when using cairo_stroke
        // and not cairo_fill. Since the only case where we have partial angles is the progress
        // bar and there we use fill, maybe this can be removed completely?
        enum corner_pos skip = C_NONE;

        float top_y_off = 0, bot_y_off = 0, top_x_off, bot_x_off;
        top_x_off = bot_x_off = MAX(width - corner_radius, corner_radius);

        double bot_left_angle1 = degrees * 90;
        double bot_left_angle2 = degrees * 180;

        double top_left_angle1 = degrees * 180;
        double top_left_angle2 = degrees * 270;

        double top_right_angle1 = degrees * 270;
        double top_right_angle2 = degrees * 360;

        double bot_right_angle1 = degrees * 0;
        double bot_right_angle2 = degrees * 90;

        // The trickiest cases to handle are when the width is less than corner_radius and corner_radius * 2,
        // because we have to split the angle for the arc in the rounded corner
        if (width <= corner_radius) {
                double angle1 = 0, angle2 = 0;

                // If there are two corners on the top/bottom they occupy half of the width
                if ((corners & C_TOP) == C_TOP)
                        angle1 = acos(1.0 - ((double)width / 2.0) / (double)corner_radius);
                else
                        angle1 = acos(1.0 - (double)width / (double)corner_radius);

                if ((corners & C_BOT) == C_BOT)
                        angle2 = acos(1.0 - ((double)width / 2.0) / (double)corner_radius);
                else
                        angle2 = acos(1.0 - (double)width / (double)corner_radius);

                if ((corners & (C_TOP_RIGHT | C_BOT_LEFT)) == (C_TOP_RIGHT | C_BOT_LEFT) && !(corners & C_TOP_LEFT)) {
                        top_y_off -= corner_radius * (1.0 - sin(angle1));
                }

                if ((corners & (C_TOP_LEFT | C_BOT_RIGHT)) == (C_TOP_LEFT | C_BOT_RIGHT) && !(corners & C_BOT_LEFT)) {
                        bot_y_off = corner_radius * (1.0 - sin(angle2));
                }

                top_left_angle2 = degrees * 180 + angle1;
                top_right_angle1 = degrees * 360 - angle1;
                bot_left_angle1 = degrees * 180 - angle2;
                bot_right_angle2 = angle2;

                top_x_off = -(corner_radius - width);
                bot_x_off = -(corner_radius - width);

                if (corners != C_TOP && corners != C_BOT)
                        skip = ~corners;

        } else if (width <= corner_radius * 2 && (corners & C_LEFT && corners & C_RIGHT)) {
                double angle1 = 0, angle2 = 0;
                if (!(corners & C_TOP_LEFT) && corners & C_TOP_RIGHT)
                        top_x_off = width - corner_radius;
                else
                        angle1 = acos((double)width / (double)corner_radius - 1.0);

                if (!(corners & C_BOT_LEFT) && corners & C_BOT_RIGHT)
                        bot_x_off = width - corner_radius;
                else
                        angle2 = acos((double)width / (double)corner_radius - 1.0);

                top_right_angle2 = degrees * 360 - angle1;
                bot_right_angle1 = angle2;
        }

        cairo_new_sub_path(c);

        // bottom left
        if (!(skip & C_BOT_LEFT)) {
                if (corners & C_BOT_LEFT) {
                        cairo_arc(c,
                                  x + corner_radius,
                                  y + height - corner_radius,
                                  corner_radius,
                                  bot_left_angle1,
                                  bot_left_angle2);
                } else {
                        cairo_line_to(c, x, y + height);
                }
        }

        // top left
        if (!(skip & C_TOP_LEFT)) {
                if (corners & C_TOP_LEFT) {
                        cairo_arc(c,
                                  x + corner_radius,
                                  y + corner_radius,
                                  corner_radius,
                                  top_left_angle1,
                                  top_left_angle2);
                } else {
                        cairo_line_to(c, x, y);
                }
        }

        // top right
        if (!(skip & C_TOP_RIGHT)) {
                if (corners & C_TOP_RIGHT) {
                        cairo_arc(c,
                                  x + top_x_off,
                                  y + corner_radius + top_y_off,
                                  corner_radius,
                                  top_right_angle1,
                                  top_right_angle2);
                } else {
                        cairo_line_to(c, x + width, y);
                }
        }

        // bottom right
        if (!(skip & C_BOT_RIGHT)) {
                if (corners & C_BOT_RIGHT) {
                        cairo_arc(c,
                                  x + bot_x_off,
                                  y + height - corner_radius + bot_y_off,
                                  corner_radius,
                                  bot_right_angle1,
                                  bot_right_angle2);
                } else {
                        cairo_line_to(c, x + width, y + height);
                }
        }

        cairo_close_path(c);
}


static const PangoFontDescription *menu_button_font(const struct colored_layout *cl)
{
        if (pango_fdesc)
                return pango_fdesc;
        return pango_layout_get_font_description(cl->l);
}

// Measure the width of a menu button label using Pango. This handles
// proportional fonts and unicode correctly, unlike estimating from strlen().
static int measure_menu_label_width(const struct colored_layout *cl,
                                    const char *label, double scale)
{
        if (scale <= 0)
                scale = 1;

        PangoContext *context = pango_layout_get_context(cl->l);
        PangoLayout *layout = pango_layout_new(context);
        pango_layout_set_font_description(layout, menu_button_font(cl));
        pango_layout_set_text(layout, label, -1);

        int width = 0;
        int height = 0;
        pango_layout_get_pixel_size(layout, &width, &height);
        g_object_unref(layout);

        return ceil(width / scale);
}

static int calculate_max_button_width(const struct colored_layout *cl)
{
        int buttons = menu_get_count(cl->n);
        if (buttons <= 0)
                return 0;

        double scale = output ? output->get_scale() : 1;
        int max_text_width = 0;
        for (int i = 0; i < buttons; i++) {
                const char *label = menu_get_label(cl->n, i);
                if (!label)
                        continue;

                int text_width = measure_menu_label_width(cl, label, scale);
                max_text_width = MAX(max_text_width, text_width);
        }

        int button_width = MAX(settings.menu_min_width, max_text_width + 2 * settings.padding);
        button_width = MIN(settings.menu_max_width, button_width);
        return button_width;
}

static int calculate_menu_per_row_for_width(const struct colored_layout *cl,
                                           int area_width)
{
        int button_width = calculate_max_button_width(cl);
        if (button_width <= 0)
                return 0;

        int per_row;
        if (area_width <= 0) {
                per_row = settings.menu_max_per_row;
        } else {
                int step = button_width + settings.h_padding;
                if (step <= 0 || area_width <= settings.h_padding)
                        per_row = 1;
                else
                        per_row = (area_width - settings.h_padding) / step;
        }

        per_row = MIN(settings.menu_max_per_row, per_row);
        return MAX(1, per_row);
}

static int calculate_menu_per_row(const struct colored_layout *cl)
{
        int area_width = cl->menu_area_width > 0
                ? cl->menu_area_width : settings.width.max;
        return calculate_menu_per_row_for_width(cl, area_width);
}

static int calculate_menu_rows(const struct colored_layout *cl)
{
        int buttons = menu_get_count(cl->n);
        if (buttons <= 0)
                return 0;

        int per_row = calculate_menu_per_row(cl);
        if (per_row <= 0)
                return 0;

        return (buttons + per_row - 1) / per_row;
}

static int calculate_menu_height(const struct colored_layout *cl)
{
        if (!have_built_in_menu(cl))
                return 0;

        int rows = calculate_menu_rows(cl);
        return rows * (settings.menu_height + settings.padding);
}

static struct color resolve_menu_color(const struct separator_color_data *color,
                                       const struct colored_layout *cl)
{
        switch (color->type) {
                case SEP_FRAME:
                        return COLOR(cl, frame);
                case SEP_FOREGROUND:
                        return COLOR(cl, fg);
                case SEP_AUTO:
                        return calculate_foreground_color(COLOR(cl, bg));
                case SEP_CUSTOM:
                        return color->color;
                default:
                        return COLOR(cl, fg);
        }
}

static void setup_menu_button_layout(PangoLayout *layout,
                                     const PangoFontDescription *font,
                                     int button_width, double scale)
{
        int text_width = MAX(0, button_width - 2 * settings.padding);

        pango_layout_set_attributes(layout, NULL);
        pango_layout_set_font_description(layout, font);
        pango_layout_set_width(layout, round(text_width * scale * PANGO_SCALE));
        // A negative height limits the layout to one line, so ellipsizing
        // truncates instead of wrapping.
        pango_layout_set_height(layout, -1);
        pango_layout_set_wrap(layout, PANGO_WRAP_CHAR);
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        pango_layout_set_alignment(layout, PANGO_ALIGN_CENTER);
        pango_layout_set_spacing(layout, 0);
}

static bool menu_button_is_selected(const struct colored_layout *cl,
                                    int button_index)
{
        return settings.menu_key_navigation &&
                cl->n == input_get_menu_notification() &&
                button_index == cl->n->selected_menu;
}

static void draw_built_in_menu(cairo_t *c, struct colored_layout *cl, int area_y,
                               int area_width, double scale)
{
        cl->menu_area_width = area_width;
        if (!have_built_in_menu(cl))
                return;

        int buttons = menu_get_count(cl->n);
        int per_row = calculate_menu_per_row(cl);
        int rows = calculate_menu_rows(cl);
        if (buttons <= 0 || per_row <= 0 || rows <= 0)
                return;

        cl->n->menu_per_row = per_row;

        struct color bg_color = resolve_menu_color(&settings.menu_bg_color, cl);
        struct color fg_color = resolve_menu_color(&settings.menu_fg_color, cl);
        int corner_radius = MIN(settings.corner_radius, settings.menu_height / 2);

        for (int row = 0; row < rows; row++) {
                int buttons_in_row = MIN(buttons - row * per_row, per_row);
                int stretch_width =
                        (area_width - settings.h_padding * (buttons_in_row + 1))
                        / buttons_in_row;
                int button_width = CLAMP(stretch_width,
                                         settings.menu_min_width,
                                         settings.menu_max_width);
                if (button_width < 1)
                        button_width = 1;

                int row_width = buttons_in_row * button_width +
                        settings.h_padding * (buttons_in_row + 1);
                int row_start = row_width < area_width
                        ? (area_width - row_width) / 2 : 0;

                setup_menu_button_layout(cl->l, menu_button_font(cl), button_width, scale);

                for (int col = 0; col < buttons_in_row; col++) {
                        int button_index = row * per_row + col;
                        const char *label = menu_get_label(cl->n, button_index);
                        if (!label)
                                continue;

                        int x = row_start + settings.h_padding +
                                col * (button_width + settings.h_padding);
                        int y = area_y + row * (settings.menu_height + settings.padding);
                        bool selected = menu_button_is_selected(cl, button_index);

                        menu_set_position(cl->n, button_index,
                                          settings.frame_width + x,
                                          cl->n->displayed_top + y,
                                          button_width, settings.menu_height);

                        if (selected) {
                                draw_rounded_rect(c, x, y, button_width, settings.menu_height,
                                                  corner_radius, scale, settings.corners);
                                cairo_set_source_rgba(c, fg_color.r, fg_color.g,
                                                      fg_color.b, fg_color.a);
                                cairo_fill(c);
                        } else {
                                draw_rounded_rect(c, x, y, button_width, settings.menu_height,
                                                  corner_radius, scale, settings.corners);
                                cairo_set_source_rgba(c, bg_color.r, bg_color.g, bg_color.b, bg_color.a);
                                cairo_fill(c);

                                if (settings.menu_frame_width > 0) {
                                        draw_rounded_rect(c, x, y, button_width, settings.menu_height,
                                                          corner_radius, scale, settings.corners);
                                        cairo_set_source_rgba(c, settings.menu_frame_color.r,
                                                              settings.menu_frame_color.g,
                                                              settings.menu_frame_color.b,
                                                              settings.menu_frame_color.a);
                                        cairo_set_line_width(c, settings.menu_frame_width * scale);
                                        cairo_stroke(c);
                                }
                        }

                        pango_layout_set_text(cl->l, label, -1);
                        int text_height = 0;
                        get_text_size(cl->l, NULL, &text_height, scale);
                        int text_y = y + (settings.menu_height - text_height) / 2;
                        struct color text_color = selected ? COLOR(cl, bg) : fg_color;

                        cairo_set_source_rgba(c, text_color.r, text_color.g,
                                              text_color.b, text_color.a);
                        cairo_move_to(c, round((x + settings.padding) * scale),
                                      round(text_y * scale));
                        pango_cairo_update_layout(c, cl->l);
                        pango_cairo_show_layout(c, cl->l);
                }
        }
}

static cairo_surface_t *render_background(cairo_surface_t *srf,
                                          struct colored_layout *cl,
                                          struct colored_layout *cl_next,
                                          int y,
                                          int width,
                                          int height,
                                          int corner_radius,
                                          enum corner_pos corners,
                                          int *ret_width,
                                          double scale)
{
        int x = 0;
        int radius_int = corner_radius;

        cairo_t *c = cairo_create(srf);

        /* stroke area doesn't intersect with main area */
        cairo_set_fill_rule(c, CAIRO_FILL_RULE_EVEN_ODD);

        /* for correct combination of adjacent areas */
        cairo_set_operator(c, CAIRO_OPERATOR_ADD);

        if (corners & (C_TOP | _C_FIRST))
                height += settings.frame_width;
        if (corners & (C_BOT | _C_LAST))
                height += settings.frame_width;
        else
                height += settings.separator_height;

        draw_rounded_rect(c, x, y, width, height, corner_radius, scale, corners);

        /* adding frame */
        x += settings.frame_width;
        if (corners & (C_TOP | _C_FIRST)) {
                y += settings.frame_width;
                height -= settings.frame_width;
        }

        width -= 2 * settings.frame_width;

        if (corners & (C_BOT | _C_LAST))
                height -= settings.frame_width;
        else
                height -= settings.separator_height;

        radius_int = frame_internal_radius(corner_radius, settings.frame_width, height);

        draw_rounded_rect(c, x, y, width, height, radius_int, scale, corners);
        cairo_set_source_rgba(c, COLOR(cl, frame.r), COLOR(cl, frame.g), COLOR(cl, frame.b), COLOR(cl, frame.a));
        cairo_fill(c);

        draw_rounded_rect(c, x, y, width, height, radius_int, scale, corners);
        cairo_set_source_rgba(c, COLOR(cl, bg.r), COLOR(cl, bg.g), COLOR(cl, bg.b), COLOR(cl, bg.a));
        cairo_fill(c);

        cairo_set_operator(c, CAIRO_OPERATOR_SOURCE);

        if (   settings.sep_color.type != SEP_FRAME
            && settings.separator_height > 0
            && (corners & (C_BOT | _C_LAST)) == 0) {
                struct color sep_color = layout_get_sepcolor(cl, cl_next);
                cairo_set_source_rgba(c, sep_color.r, sep_color.g, sep_color.b, sep_color.a);

                draw_rect(c, settings.frame_width, y + height, width, settings.separator_height, scale);

                cairo_fill(c);
        }

        cairo_destroy(c);

        if (ret_width)
                *ret_width = width;

        return cairo_surface_create_for_rectangle(srf,
                                                  round(x * scale), round(y * scale),
                                                  round(width * scale), round(height * scale));
}

static void render_content(cairo_t *c, struct colored_layout *cl, int width, int height, double scale)
{
        // Redo layout setup, while knowing the width. This is to make
        // alignment work correctly
        layout_setup(cl, width, height, scale);

        // NOTE: Includes paddings!
        int h_text_and_icon = height;
        if (have_progress_bar(cl))
                h_text_and_icon -= settings.progress_bar_height + settings.padding;

        if (have_built_in_menu(cl))
                h_text_and_icon -= calculate_menu_height(cl);

        int text_h = 0;
        if (!cl->n->hide_text) {
                get_text_size(cl->l, NULL, &text_h, scale);
        }

        // text vertical alignment
        int text_x = settings.h_padding,
            text_y = settings.padding;

        if (settings.vertical_alignment == VERTICAL_CENTER) {
                text_y = h_text_and_icon / 2 - text_h / 2;
        } else if (settings.vertical_alignment == VERTICAL_BOTTOM) {
                text_y = h_text_and_icon - settings.padding - text_h;
                if (text_y < 0) text_y = settings.padding;
        } // else VERTICAL_TOP

        // icon positioning
        if (cl->icon && cl->n->icon_position != ICON_OFF) {
                int image_width = get_icon_width(cl->icon, scale),
                    image_height = get_icon_height(cl->icon, scale),
                    image_x = width - settings.h_padding - image_width,
                    image_y = text_y,
                    v_padding = get_vertical_text_icon_padding(cl->n);

                // vertical alignment
                switch (settings.vertical_alignment) {
                        case VERTICAL_TOP:
                                if (cl->n->icon_position == ICON_TOP) {
                                        // Shift text downward
                                        text_y += image_height + v_padding;
                                }
                                break;
                        case VERTICAL_CENTER:
                                if (cl->n->icon_position == ICON_TOP) {
                                        // Adjust text and image by half
                                        image_y -= (image_height + v_padding) / 2;
                                        text_y += (image_height + v_padding) / 2;
                                } else {
                                        image_y += text_h / 2 - image_height / 2;
                                }
                                break;
                        case VERTICAL_BOTTOM:
                                if (cl->n->icon_position == ICON_TOP) {
                                        image_y -= image_height + v_padding;
                                } else {
                                        image_y -= image_height - text_h;
                                }
                                break;
                }

                // icon position
                if (cl->n->icon_position == ICON_TOP) {
                        image_x = (width - image_width) / 2;
                } else if (cl->n->icon_position == ICON_LEFT) {
                        image_x = settings.h_padding;
                        text_x += image_width + get_horizontal_text_icon_padding(cl->n);
                } // else ICON_RIGHT

                cairo_set_source_surface(c, cl->icon, round(image_x * scale), round(image_y * scale));
                draw_rounded_rect(c, image_x, image_y, image_width, image_height, settings.icon_corner_radius, scale, settings.icon_corners);
                cairo_fill(c);
        }

        // text positioning
        if (!cl->n->hide_text) {
                cairo_move_to(c, round(text_x * scale), round(text_y * scale));
                cairo_set_source_rgba(c, COLOR(cl, fg.r), COLOR(cl, fg.g), COLOR(cl, fg.b), COLOR(cl, fg.a));
                pango_cairo_update_layout(c, cl->l);
                pango_cairo_show_layout(c, cl->l);
        }

        // progress bar positioning
        if (have_progress_bar(cl)) {
                int progress = MIN(cl->n->progress, 100);
                unsigned int frame_x = 0;
                unsigned int frame_width = settings.progress_bar_frame_width,
                             progress_width = MIN(width - 2 * settings.h_padding, settings.progress_bar_max_width),
                             progress_height = settings.progress_bar_height - frame_width,
                             frame_y = h_text_and_icon,
                             progress_width_without_frame = progress_width - 2 * frame_width,
                             progress_width_1 = progress_width_without_frame * progress / 100,
                             progress_width_2 = progress_width_without_frame - 1,
                             progress_width_scaled = (progress_width + 1) * scale;

                switch (cl->n->progress_bar_alignment) {
                        case PANGO_ALIGN_LEFT:
                             frame_x = settings.h_padding;
                             break;
                        case PANGO_ALIGN_CENTER:
                             frame_x = width/2 - progress_width/2;
                             break;
                        case PANGO_ALIGN_RIGHT:
                             frame_x = width - progress_width - settings.h_padding;
                             break;
                }
                unsigned int x_bar_1 = frame_x + frame_width,
                             x_bar_2 = x_bar_1 + 0.5;

                double half_frame_width = (double)frame_width / 2.0;

                /* Draw progress bar
                * TODO: Modify draw_rounded_rect to fix blurry lines due to fractional scaling
                * Note: for now the bar background is drawn a little bit smaller than the fill, however
                *       this solution is not particularly solid (basically subracting a pixel or two)
                */

                // back layer (background)
                cairo_set_source_rgba(c, COLOR(cl, bg.r), COLOR(cl, bg.g), COLOR(cl, bg.b), COLOR(cl, bg.a));
                draw_rounded_rect(c, x_bar_2, frame_y, progress_width_2, progress_height,
                        settings.progress_bar_corner_radius, scale, settings.progress_bar_corners);
                cairo_fill(c);

                // top layer (fill)
                cairo_matrix_t matrix;
                cairo_matrix_init_scale(&matrix, 1.0 / progress_width_scaled, 1.0);
                cairo_pattern_set_matrix(COLOR(cl, highlight->pattern), &matrix);
                cairo_set_source(c, COLOR(cl, highlight->pattern));

                draw_rounded_rect(c, x_bar_1, frame_y, progress_width_1, progress_height,
                        settings.progress_bar_corner_radius, scale, settings.progress_bar_corners);
                cairo_fill(c);

                // border
                cairo_set_source_rgba(c, COLOR(cl, frame.r), COLOR(cl, frame.g), COLOR(cl, frame.b), COLOR(cl, frame.a));
                cairo_set_line_width(c, frame_width * scale);
                draw_rounded_rect(c,
                                frame_x + half_frame_width + 1,
                                frame_y,
                                progress_width - frame_width - 2,
                                progress_height,
                                settings.progress_bar_corner_radius,
                                scale, settings.progress_bar_corners);
                cairo_stroke(c);
        }

        if (have_built_in_menu(cl)) {
                int y = h_text_and_icon;
                if (have_progress_bar(cl))
                        y += settings.progress_bar_height + settings.padding;
                draw_built_in_menu(c, cl, y, width, scale);
        }

}

static struct dimensions layout_render(cairo_surface_t *srf,
                                       struct colored_layout *cl,
                                       struct colored_layout *cl_next,
                                       struct dimensions dim,
                                       enum corner_pos corners)
{
        double scale = output->get_scale();
        cl->menu_area_width = MAX(0, dim.w - 2 * settings.frame_width);
        const int cl_h = layout_get_height(cl, scale);

        int bg_width = 0;
        int bg_height = MAX(settings.height.min, 2 * settings.padding + cl_h);
        bg_height = MIN(settings.height.max, bg_height);

        cairo_surface_t *content = render_background(srf, cl, cl_next, dim.y, dim.w, bg_height, dim.corner_radius, corners, &bg_width, scale);
        cairo_t *c = cairo_create(content);

        render_content(c, cl, bg_width, bg_height, scale);

        /* adding frame */
        if (corners & (C_TOP | _C_FIRST))
                dim.y += settings.frame_width;

        if (corners & (C_BOT | _C_LAST))
                dim.y += settings.frame_width;

        dim.y += bg_height;

        if (settings.gap_size)
                dim.y += settings.gap_size;
        else
                dim.y += settings.separator_height;

        cairo_destroy(c);
        cairo_surface_destroy(content);
        return dim;
}

/**
 * Calculates the position the window should be placed at given its width and
 * height and stores them in @p ret_x and @p ret_y.
 */
void calc_window_pos(const struct screen_info *scr, int width, int height, int *ret_x, int *ret_y)
{
        if(!ret_x || !ret_y)
                return;

        // horizontal
        switch (settings.origin) {
                case ORIGIN_TOP_LEFT:
                case ORIGIN_LEFT_CENTER:
                case ORIGIN_BOTTOM_LEFT:
                        *ret_x = scr->x + round(settings.offset.x * draw_get_scale());
                        break;
                case ORIGIN_TOP_RIGHT:
                case ORIGIN_RIGHT_CENTER:
                case ORIGIN_BOTTOM_RIGHT:
                        *ret_x = scr->x + (scr->w - width) - round(settings.offset.x * draw_get_scale());
                        break;
                case ORIGIN_TOP_CENTER:
                case ORIGIN_CENTER:
                case ORIGIN_BOTTOM_CENTER:
                default:
                        *ret_x = scr->x + (scr->w - width) / 2;
                        break;
        }

        // vertical
        switch (settings.origin) {
                case ORIGIN_TOP_LEFT:
                case ORIGIN_TOP_CENTER:
                case ORIGIN_TOP_RIGHT:
                        *ret_y = scr->y + round(settings.offset.y * draw_get_scale());
                        break;
                case ORIGIN_BOTTOM_LEFT:
                case ORIGIN_BOTTOM_CENTER:
                case ORIGIN_BOTTOM_RIGHT:
                        *ret_y = scr->y + (scr->h - height) - round(settings.offset.y * draw_get_scale());
                        break;
                case ORIGIN_LEFT_CENTER:
                case ORIGIN_CENTER:
                case ORIGIN_RIGHT_CENTER:
                default:
                        *ret_y = scr->y + (scr->h - height) / 2;
                        break;
        }
}

void draw(void)
{
        assert(queues_length_displayed() > 0);

        cairo_t *c = output->win_get_context(win);

        if (c == NULL) {
                return;
        }

        GSList *layouts = create_layouts(c);

        struct dimensions dim = calculate_dimensions(layouts);
        LOG_D("Window dimensions %ix%i", dim.w, dim.h);
        double scale = output->get_scale();

        cairo_surface_t *image_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32,
                                                                    round(dim.w * scale),
                                                                    round(dim.h * scale));

        enum corner_pos corners = (settings.corners & C_TOP) | _C_FIRST;
        for (GSList *iter = layouts; iter; iter = iter->next) {

                struct colored_layout *cl_this = iter->data;
                struct colored_layout *cl_next = iter->next ? iter->next->data : NULL;

                if (settings.gap_size)
                        corners = settings.corners;
                else if (!cl_next)
                        corners |= (settings.corners & C_BOT) | _C_LAST;

                cl_this->n->displayed_top = dim.y
                        + ((corners & (C_TOP | _C_FIRST)) ? settings.frame_width : 0);
                dim = layout_render(image_surface, cl_this, cl_next, dim, corners);
                corners &= ~(C_TOP | _C_FIRST);
        }

        output->display_surface(image_surface, win, &dim);

        cairo_surface_destroy(image_surface);
        g_slist_free_full(layouts, free_colored_layout);
}

void draw_deinit(void)
{
        pango_font_description_free(pango_fdesc);
        output->win_destroy(win);
        output->deinit();
        if (settings.enable_recursive_icon_lookup)
                free_all_themes();
}

double draw_get_scale(void)
{
        if (output) {
                return output->get_scale();
        } else {
                LOG_W("Called draw_get_scale before output init");
                return 1;
        }
}
