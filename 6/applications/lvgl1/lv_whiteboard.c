/*
 * Reusable LVGL whiteboard component.
 */

#include "lv_whiteboard.h"
#include "ui_language.h"
#include <rtthread.h>
#include <string.h>

#define WHITEBOARD_HEADER_HEIGHT   48
#define WHITEBOARD_TOOLBAR_HEIGHT  76
#define WHITEBOARD_SIDE_MARGIN     100
#define WHITEBOARD_PANEL_WIDTH     380
#define WHITEBOARD_PANEL_HEIGHT    208
#define WHITEBOARD_CANVAS_PADDING  8
#define WHITEBOARD_PEN_WIDTH_MIN   1
#define WHITEBOARD_PEN_WIDTH_MAX   24
#define WHITEBOARD_ERASER_MIN      8
#define WHITEBOARD_ERASER_MAX      48

typedef enum
{
    WHITEBOARD_SETTINGS_PEN = 0,
    WHITEBOARD_SETTINGS_ERASER
} whiteboard_settings_mode_t;

typedef struct
{
    lv_obj_t *root;
    lv_obj_t *canvas;
    lv_obj_t *status_label;
    lv_obj_t *pen_btn;
    lv_obj_t *eraser_btn;
    lv_obj_t *eraser_cursor;
    lv_obj_t *settings_backdrop;
    lv_obj_t *settings_panel;
    lv_obj_t *settings_title_label;
    lv_obj_t *width_slider;
    lv_obj_t *width_value_label;
    lv_obj_t *color_hint_label;
    lv_obj_t *color_buttons[5];
    lv_obj_t *eraser_preview_hint_label;
    lv_obj_t *eraser_preview_box;
    lv_obj_t *eraser_preview_dot;
    lv_color_t *canvas_buf;
    lv_point_t last_point;
    lv_coord_t width;
    lv_coord_t height;
    lv_coord_t canvas_width;
    lv_coord_t canvas_height;
    lv_coord_t pen_width;
    lv_coord_t eraser_width;
    rt_bool_t drawing_active;
    lv_whiteboard_tool_t active_tool;
    whiteboard_settings_mode_t settings_mode;
    lv_color_t pen_color;
} whiteboard_ctx_t;

static const lv_color_t whiteboard_palette[5] =
{
    LV_COLOR_MAKE(0x10, 0x18, 0x28),
    LV_COLOR_MAKE(0xE0, 0x31, 0x31),
    LV_COLOR_MAKE(0x1D, 0x4E, 0xD8),
    LV_COLOR_MAKE(0x16, 0xA3, 0x4A),
    LV_COLOR_MAKE(0xCA, 0x8A, 0x04)
};

static whiteboard_ctx_t *whiteboard_get_ctx(lv_obj_t *whiteboard)
{
    if (whiteboard == RT_NULL)
    {
        return RT_NULL;
    }

    return (whiteboard_ctx_t *)lv_obj_get_user_data(whiteboard);
}

static lv_coord_t whiteboard_clamp_value(lv_coord_t value, lv_coord_t min, lv_coord_t max)
{
    if (value < min)
    {
        return min;
    }

    if (value > max)
    {
        return max;
    }

    return value;
}

static void whiteboard_draw_frame(whiteboard_ctx_t *ctx)
{
    lv_draw_rect_dsc_t frame_dsc;

    lv_draw_rect_dsc_init(&frame_dsc);
    frame_dsc.bg_opa = LV_OPA_TRANSP;
    frame_dsc.border_width = 2;
    frame_dsc.border_color = lv_color_hex(0x9FB3C8);
    frame_dsc.radius = 0;

    lv_canvas_draw_rect(ctx->canvas,
                        WHITEBOARD_CANVAS_PADDING / 2,
                        WHITEBOARD_CANVAS_PADDING / 2,
                        ctx->canvas_width - WHITEBOARD_CANVAS_PADDING,
                        ctx->canvas_height - WHITEBOARD_CANVAS_PADDING,
                        &frame_dsc);
}

static lv_coord_t whiteboard_get_draw_width(const whiteboard_ctx_t *ctx)
{
    return (ctx->active_tool == LV_WHITEBOARD_TOOL_PEN) ? ctx->pen_width : ctx->eraser_width;
}

static lv_color_t whiteboard_get_draw_color(const whiteboard_ctx_t *ctx)
{
    return (ctx->active_tool == LV_WHITEBOARD_TOOL_PEN) ? ctx->pen_color : lv_color_white();
}

static void whiteboard_update_status(whiteboard_ctx_t *ctx)
{
    if (ctx->drawing_active == RT_TRUE)
    {
        if (ctx->active_tool == LV_WHITEBOARD_TOOL_PEN)
        {
            lv_label_set_text_fmt(ctx->status_label, ui_text(UI_TEXT_PEN_DRAWING), (int)ctx->pen_width);
        }
        else
        {
            lv_label_set_text_fmt(ctx->status_label, ui_text(UI_TEXT_ERASING), (int)ctx->eraser_width);
        }
        return;
    }

    if (ctx->active_tool == LV_WHITEBOARD_TOOL_PEN)
    {
        lv_label_set_text_fmt(ctx->status_label, ui_text(UI_TEXT_PEN_STATUS), (int)ctx->pen_width);
    }
    else
    {
        lv_label_set_text_fmt(ctx->status_label, ui_text(UI_TEXT_ERASER_STATUS), (int)ctx->eraser_width);
    }
}

static void whiteboard_refresh_tool_buttons(whiteboard_ctx_t *ctx)
{
    lv_color_t active_bg = lv_color_hex(0x93C5FD);
    lv_color_t idle_bg = lv_color_hex(0xE2E8F0);
    lv_color_t active_text = lv_color_hex(0x0F172A);
    lv_color_t idle_text = lv_color_hex(0x243B53);

    lv_obj_set_style_bg_color(ctx->pen_btn, ctx->active_tool == LV_WHITEBOARD_TOOL_PEN ? active_bg : idle_bg, 0);
    lv_obj_set_style_text_color(ctx->pen_btn, ctx->active_tool == LV_WHITEBOARD_TOOL_PEN ? active_text : idle_text, 0);

    lv_obj_set_style_bg_color(ctx->eraser_btn, ctx->active_tool == LV_WHITEBOARD_TOOL_ERASER ? active_bg : idle_bg, 0);
    lv_obj_set_style_text_color(ctx->eraser_btn, ctx->active_tool == LV_WHITEBOARD_TOOL_ERASER ? active_text : idle_text, 0);
}

static void whiteboard_refresh_color_buttons(whiteboard_ctx_t *ctx)
{
    rt_uint8_t i;

    for (i = 0; i < sizeof(ctx->color_buttons) / sizeof(ctx->color_buttons[0]); i++)
    {
        lv_obj_set_style_bg_color(ctx->color_buttons[i], whiteboard_palette[i], 0);
        lv_obj_set_style_radius(ctx->color_buttons[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(ctx->color_buttons[i],
                                      (ctx->pen_color.full == whiteboard_palette[i].full) ? 4 : 1,
                                      0);
        lv_obj_set_style_border_color(ctx->color_buttons[i],
                                      (ctx->pen_color.full == whiteboard_palette[i].full) ? lv_color_black() : lv_color_hex(0x94A3B8),
                                      0);
    }
}

static void whiteboard_update_eraser_preview(whiteboard_ctx_t *ctx)
{
    if (ctx->eraser_preview_dot == RT_NULL)
    {
        return;
    }

    lv_obj_set_size(ctx->eraser_preview_dot, ctx->eraser_width, ctx->eraser_width);
    lv_obj_center(ctx->eraser_preview_dot);
}

static void whiteboard_hide_eraser_cursor(whiteboard_ctx_t *ctx)
{
    if (ctx->eraser_cursor != RT_NULL)
    {
        lv_obj_add_flag(ctx->eraser_cursor, LV_OBJ_FLAG_HIDDEN);
    }
}

static void whiteboard_update_eraser_cursor(whiteboard_ctx_t *ctx, const lv_point_t *point)
{
    if (ctx->eraser_cursor == RT_NULL)
    {
        return;
    }

    lv_obj_set_size(ctx->eraser_cursor, ctx->eraser_width, ctx->eraser_width);
    lv_obj_set_pos(ctx->eraser_cursor,
                   point->x - ctx->eraser_width / 2,
                   point->y - ctx->eraser_width / 2);
    lv_obj_clear_flag(ctx->eraser_cursor, LV_OBJ_FLAG_HIDDEN);
}

static void whiteboard_update_settings_panel(whiteboard_ctx_t *ctx)
{
    rt_uint8_t i;

    if (ctx->settings_mode == WHITEBOARD_SETTINGS_PEN)
    {
        lv_label_set_text(ctx->settings_title_label, ui_text(UI_TEXT_PEN_SETTINGS));
        lv_slider_set_range(ctx->width_slider, WHITEBOARD_PEN_WIDTH_MIN, WHITEBOARD_PEN_WIDTH_MAX);
        lv_slider_set_value(ctx->width_slider, ctx->pen_width, LV_ANIM_OFF);
        lv_label_set_text_fmt(ctx->width_value_label, ui_text(UI_TEXT_WIDTH_VALUE), (int)ctx->pen_width);
        lv_obj_clear_flag(ctx->color_hint_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ctx->eraser_preview_hint_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ctx->eraser_preview_box, LV_OBJ_FLAG_HIDDEN);

        for (i = 0; i < sizeof(ctx->color_buttons) / sizeof(ctx->color_buttons[0]); i++)
        {
            lv_obj_clear_flag(ctx->color_buttons[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    else
    {
        lv_label_set_text(ctx->settings_title_label, ui_text(UI_TEXT_ERASER_SETTINGS));
        lv_slider_set_range(ctx->width_slider, WHITEBOARD_ERASER_MIN, WHITEBOARD_ERASER_MAX);
        lv_slider_set_value(ctx->width_slider, ctx->eraser_width, LV_ANIM_OFF);
        lv_label_set_text_fmt(ctx->width_value_label, ui_text(UI_TEXT_WIDTH_VALUE), (int)ctx->eraser_width);
        lv_obj_add_flag(ctx->color_hint_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ctx->eraser_preview_hint_label, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ctx->eraser_preview_box, LV_OBJ_FLAG_HIDDEN);

        for (i = 0; i < sizeof(ctx->color_buttons) / sizeof(ctx->color_buttons[0]); i++)
        {
            lv_obj_add_flag(ctx->color_buttons[i], LV_OBJ_FLAG_HIDDEN);
        }
    }

    whiteboard_refresh_color_buttons(ctx);
    whiteboard_update_eraser_preview(ctx);
}

static void whiteboard_show_settings(whiteboard_ctx_t *ctx, whiteboard_settings_mode_t mode)
{
    ctx->settings_mode = mode;
    whiteboard_update_settings_panel(ctx);
    lv_obj_clear_flag(ctx->settings_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ctx->settings_panel, LV_OBJ_FLAG_HIDDEN);
}

static void whiteboard_hide_settings(whiteboard_ctx_t *ctx)
{
    lv_obj_add_flag(ctx->settings_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ctx->settings_panel, LV_OBJ_FLAG_HIDDEN);
}

static void whiteboard_clear_canvas(whiteboard_ctx_t *ctx)
{
    lv_canvas_fill_bg(ctx->canvas, lv_color_white(), LV_OPA_COVER);
    whiteboard_draw_frame(ctx);
    ctx->drawing_active = RT_FALSE;
    whiteboard_hide_eraser_cursor(ctx);
    whiteboard_update_status(ctx);
}

static rt_bool_t whiteboard_point_to_local(whiteboard_ctx_t *ctx, lv_obj_t *obj, lv_point_t *point)
{
    lv_area_t coords;

    LV_UNUSED(ctx);
    lv_obj_get_coords(obj, &coords);
    point->x -= coords.x1;
    point->y -= coords.y1;

    if (point->x < 0 || point->y < 0 || point->x >= ctx->canvas_width || point->y >= ctx->canvas_height)
    {
        return RT_FALSE;
    }

    return RT_TRUE;
}

static void whiteboard_draw_dot(whiteboard_ctx_t *ctx, const lv_point_t *point, lv_coord_t width, lv_color_t color)
{
    lv_draw_rect_dsc_t rect_dsc;
    lv_coord_t dot_size = width + 2;

    LV_UNUSED(ctx);
    lv_draw_rect_dsc_init(&rect_dsc);
    rect_dsc.bg_opa = LV_OPA_COVER;
    rect_dsc.bg_color = color;
    rect_dsc.radius = LV_RADIUS_CIRCLE;
    rect_dsc.border_width = 0;

    lv_canvas_draw_rect(ctx->canvas,
                        point->x - dot_size / 2,
                        point->y - dot_size / 2,
                        dot_size,
                        dot_size,
                        &rect_dsc);
}

static void whiteboard_draw_line(whiteboard_ctx_t *ctx,
                                 const lv_point_t *from,
                                 const lv_point_t *to,
                                 lv_coord_t width,
                                 lv_color_t color)
{
    lv_draw_line_dsc_t line_dsc;
    lv_point_t points[2];

    lv_draw_line_dsc_init(&line_dsc);
    line_dsc.color = color;
    line_dsc.width = width;
    line_dsc.opa = LV_OPA_COVER;
    line_dsc.round_start = 1;
    line_dsc.round_end = 1;

    points[0] = *from;
    points[1] = *to;
    lv_canvas_draw_line(ctx->canvas, points, 2, &line_dsc);
}

static void whiteboard_clamp_point_to_canvas(whiteboard_ctx_t *ctx, lv_point_t *point)
{
    point->x = whiteboard_clamp_value(point->x, 0, ctx->canvas_width - 1);
    point->y = whiteboard_clamp_value(point->y, 0, ctx->canvas_height - 1);
}

static void whiteboard_draw_input(whiteboard_ctx_t *ctx, lv_whiteboard_draw_type_t type, lv_point_t point)
{
    lv_coord_t draw_width;
    lv_color_t draw_color;

    whiteboard_clamp_point_to_canvas(ctx, &point);
    draw_width = whiteboard_get_draw_width(ctx);
    draw_color = whiteboard_get_draw_color(ctx);

    switch (type)
    {
    case LV_WHITEBOARD_DRAW_BEGIN:
        ctx->drawing_active = RT_TRUE;
        ctx->last_point = point;
        if (ctx->active_tool == LV_WHITEBOARD_TOOL_ERASER)
        {
            whiteboard_update_eraser_cursor(ctx, &point);
        }
        whiteboard_draw_dot(ctx, &point, draw_width, draw_color);
        whiteboard_update_status(ctx);
        break;

    case LV_WHITEBOARD_DRAW_MOVE:
        if (ctx->drawing_active == RT_TRUE)
        {
            whiteboard_draw_line(ctx, &ctx->last_point, &point, draw_width, draw_color);
        }
        else
        {
            whiteboard_draw_dot(ctx, &point, draw_width, draw_color);
        }
        ctx->drawing_active = RT_TRUE;
        ctx->last_point = point;
        if (ctx->active_tool == LV_WHITEBOARD_TOOL_ERASER)
        {
            whiteboard_update_eraser_cursor(ctx, &point);
        }
        break;

    case LV_WHITEBOARD_DRAW_END:
        if (ctx->drawing_active == RT_TRUE)
        {
            whiteboard_draw_line(ctx, &ctx->last_point, &point, draw_width, draw_color);
        }
        ctx->drawing_active = RT_FALSE;
        whiteboard_hide_eraser_cursor(ctx);
        whiteboard_update_status(ctx);
        break;

    default:
        break;
    }
}

static lv_obj_t *whiteboard_create_tool_button(lv_obj_t *parent, const char *text)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_t *label;

    lv_obj_set_size(btn, 168, 48);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_border_width(btn, 0, 0);

    label = lv_label_create(btn);
    ui_language_apply_font(label);
    lv_label_set_text(label, text);
    lv_obj_center(label);

    return btn;
}

static void whiteboard_pen_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);

    if (ctx == RT_NULL)
    {
        return;
    }

    ctx->active_tool = LV_WHITEBOARD_TOOL_PEN;
    whiteboard_hide_eraser_cursor(ctx);
    whiteboard_refresh_tool_buttons(ctx);
    whiteboard_update_status(ctx);

    if (code == LV_EVENT_LONG_PRESSED)
    {
        whiteboard_show_settings(ctx, WHITEBOARD_SETTINGS_PEN);
    }
}

static void whiteboard_eraser_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);

    if (ctx == RT_NULL)
    {
        return;
    }

    ctx->active_tool = LV_WHITEBOARD_TOOL_ERASER;
    whiteboard_refresh_tool_buttons(ctx);
    whiteboard_update_status(ctx);

    if (code == LV_EVENT_LONG_PRESSED)
    {
        whiteboard_show_settings(ctx, WHITEBOARD_SETTINGS_ERASER);
    }
}

static void whiteboard_clear_btn_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL && lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        whiteboard_hide_settings(ctx);
        whiteboard_clear_canvas(ctx);
    }
}

static void whiteboard_backdrop_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);

    if (ctx != RT_NULL && (code == LV_EVENT_PRESSED || code == LV_EVENT_CLICKED || code == LV_EVENT_RELEASED))
    {
        whiteboard_hide_settings(ctx);
        whiteboard_hide_eraser_cursor(ctx);
    }
}

static void whiteboard_width_slider_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED)
    {
        return;
    }

    if (ctx->settings_mode == WHITEBOARD_SETTINGS_PEN)
    {
        ctx->pen_width = whiteboard_clamp_value(lv_slider_get_value(ctx->width_slider),
                                                WHITEBOARD_PEN_WIDTH_MIN,
                                                WHITEBOARD_PEN_WIDTH_MAX);
        lv_label_set_text_fmt(ctx->width_value_label, ui_text(UI_TEXT_WIDTH_VALUE), (int)ctx->pen_width);
    }
    else
    {
        ctx->eraser_width = whiteboard_clamp_value(lv_slider_get_value(ctx->width_slider),
                                                   WHITEBOARD_ERASER_MIN,
                                                   WHITEBOARD_ERASER_MAX);
        lv_label_set_text_fmt(ctx->width_value_label, ui_text(UI_TEXT_WIDTH_VALUE), (int)ctx->eraser_width);
        whiteboard_update_eraser_preview(ctx);

        if (ctx->active_tool == LV_WHITEBOARD_TOOL_ERASER && ctx->drawing_active == RT_TRUE)
        {
            whiteboard_update_eraser_cursor(ctx, &ctx->last_point);
        }
    }

    whiteboard_update_status(ctx);
}

static void whiteboard_color_btn_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    rt_uint8_t i;

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    for (i = 0; i < sizeof(ctx->color_buttons) / sizeof(ctx->color_buttons[0]); i++)
    {
        if (target == ctx->color_buttons[i])
        {
            ctx->pen_color = whiteboard_palette[i];
            whiteboard_refresh_color_buttons(ctx);
            whiteboard_update_status(ctx);
            break;
        }
    }
}

static void whiteboard_canvas_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_get_act();
    lv_point_t point;
    lv_coord_t draw_width;
    lv_color_t draw_color;

    if (ctx == RT_NULL || indev == RT_NULL)
    {
        return;
    }

    lv_indev_get_point(indev, &point);
    if (whiteboard_point_to_local(ctx, lv_event_get_target(e), &point) == RT_FALSE)
    {
        if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
        {
            ctx->drawing_active = RT_FALSE;
            whiteboard_hide_eraser_cursor(ctx);
            whiteboard_update_status(ctx);
        }
        return;
    }

    draw_width = whiteboard_get_draw_width(ctx);
    draw_color = whiteboard_get_draw_color(ctx);

    switch (code)
    {
    case LV_EVENT_PRESSED:
        ctx->drawing_active = RT_TRUE;
        ctx->last_point = point;
        if (ctx->active_tool == LV_WHITEBOARD_TOOL_ERASER)
        {
            whiteboard_update_eraser_cursor(ctx, &point);
        }
        whiteboard_draw_dot(ctx, &point, draw_width, draw_color);
        whiteboard_update_status(ctx);
        break;

    case LV_EVENT_PRESSING:
        if (ctx->drawing_active == RT_TRUE)
        {
            whiteboard_draw_line(ctx, &ctx->last_point, &point, draw_width, draw_color);
            ctx->last_point = point;

            if (ctx->active_tool == LV_WHITEBOARD_TOOL_ERASER)
            {
                whiteboard_update_eraser_cursor(ctx, &point);
            }
        }
        break;

    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        if (ctx->drawing_active == RT_TRUE)
        {
            whiteboard_draw_line(ctx, &ctx->last_point, &point, draw_width, draw_color);
        }
        ctx->drawing_active = RT_FALSE;
        whiteboard_hide_eraser_cursor(ctx);
        whiteboard_update_status(ctx);
        break;

    default:
        break;
    }
}

static void whiteboard_delete_event_cb(lv_event_t *e)
{
    whiteboard_ctx_t *ctx = (whiteboard_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL)
    {
        return;
    }

    if (ctx->canvas_buf != RT_NULL)
    {
        rt_free(ctx->canvas_buf);
        ctx->canvas_buf = RT_NULL;
    }

    rt_free(ctx);
}

lv_obj_t *lv_whiteboard_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    whiteboard_ctx_t *ctx;
    lv_obj_t *header;
    lv_obj_t *toolbar;
    lv_obj_t *header_title;
    lv_obj_t *clear_btn;
    lv_obj_t *clear_btn_label;
    lv_obj_t *width_hint_label;
    size_t canvas_buf_bytes;
    rt_uint8_t i;

    if (parent == RT_NULL || width <= 0 || height <= (WHITEBOARD_HEADER_HEIGHT + WHITEBOARD_TOOLBAR_HEIGHT))
    {
        return RT_NULL;
    }

    ctx = (whiteboard_ctx_t *)rt_malloc(sizeof(whiteboard_ctx_t));
    if (ctx == RT_NULL)
    {
        return RT_NULL;
    }
    memset(ctx, 0, sizeof(whiteboard_ctx_t));

    ctx->width = width;
    ctx->height = height;
    ctx->canvas_width = width - (WHITEBOARD_SIDE_MARGIN * 2);
    ctx->canvas_height = height - WHITEBOARD_HEADER_HEIGHT - WHITEBOARD_TOOLBAR_HEIGHT;
    ctx->active_tool = LV_WHITEBOARD_TOOL_PEN;
    ctx->settings_mode = WHITEBOARD_SETTINGS_PEN;
    ctx->pen_width = 4;
    ctx->eraser_width = 20;
    ctx->pen_color = whiteboard_palette[0];

    canvas_buf_bytes = (size_t)ctx->canvas_width * (size_t)ctx->canvas_height * sizeof(lv_color_t);
    ctx->canvas_buf = (lv_color_t *)rt_malloc((rt_size_t)canvas_buf_bytes);
    if (ctx->canvas_buf == RT_NULL)
    {
        rt_free(ctx);
        return RT_NULL;
    }

    ctx->root = lv_obj_create(parent);
    lv_obj_set_size(ctx->root, width, height);
    lv_obj_clear_flag(ctx->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->root, 0, 0);
    lv_obj_set_style_border_width(ctx->root, 0, 0);
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(ctx->root, 0, 0);
    lv_obj_set_user_data(ctx->root, ctx);
    lv_obj_add_event_cb(ctx->root, whiteboard_delete_event_cb, LV_EVENT_DELETE, ctx);

    header = lv_obj_create(ctx->root);
    lv_obj_set_size(header, ctx->canvas_width, WHITEBOARD_HEADER_HEIGHT);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0xDBEAFE), 0);
    lv_obj_set_style_pad_all(header, 8, 0);

    header_title = lv_label_create(header);
    ui_language_apply_font(header_title);
    lv_label_set_text(header_title, ui_text(UI_TEXT_TOUCH_WHITEBOARD));
    lv_obj_set_style_text_color(header_title, lv_color_hex(0x0F172A), 0);
    lv_obj_align(header_title, LV_ALIGN_LEFT_MID, 10, 0);

    ctx->status_label = lv_label_create(header);
    ui_language_apply_font(ctx->status_label);
    lv_obj_set_style_text_color(ctx->status_label, lv_color_hex(0x1D4ED8), 0);
    lv_obj_align(ctx->status_label, LV_ALIGN_RIGHT_MID, -10, 0);

    ctx->canvas = lv_canvas_create(ctx->root);
    lv_canvas_set_buffer(ctx->canvas, ctx->canvas_buf, ctx->canvas_width, ctx->canvas_height, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_pos(ctx->canvas, WHITEBOARD_SIDE_MARGIN, WHITEBOARD_HEADER_HEIGHT);
    lv_obj_clear_flag(ctx->canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx->canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(ctx->canvas, 0, 0);
    lv_obj_set_style_border_width(ctx->canvas, 0, 0);
    lv_obj_set_style_outline_width(ctx->canvas, 0, 0);
    lv_obj_set_style_bg_opa(ctx->canvas, LV_OPA_TRANSP, 0);
    lv_obj_add_event_cb(ctx->canvas, whiteboard_canvas_event_cb, LV_EVENT_PRESSED, ctx);
    lv_obj_add_event_cb(ctx->canvas, whiteboard_canvas_event_cb, LV_EVENT_PRESSING, ctx);
    lv_obj_add_event_cb(ctx->canvas, whiteboard_canvas_event_cb, LV_EVENT_RELEASED, ctx);
    lv_obj_add_event_cb(ctx->canvas, whiteboard_canvas_event_cb, LV_EVENT_PRESS_LOST, ctx);

    ctx->eraser_cursor = lv_obj_create(ctx->canvas);
    lv_obj_clear_flag(ctx->eraser_cursor, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(ctx->eraser_cursor, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(ctx->eraser_cursor, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ctx->eraser_cursor, 2, 0);
    lv_obj_set_style_border_color(ctx->eraser_cursor, lv_color_hex(0x1D4ED8), 0);
    lv_obj_set_style_outline_width(ctx->eraser_cursor, 1, 0);
    lv_obj_set_style_outline_color(ctx->eraser_cursor, lv_color_white(), 0);
    lv_obj_set_style_outline_opa(ctx->eraser_cursor, LV_OPA_80, 0);
    lv_obj_set_style_radius(ctx->eraser_cursor, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(ctx->eraser_cursor, 0, 0);
    lv_obj_set_style_pad_all(ctx->eraser_cursor, 0, 0);
    lv_obj_add_flag(ctx->eraser_cursor, LV_OBJ_FLAG_HIDDEN);

    toolbar = lv_obj_create(ctx->root);
    lv_obj_set_size(toolbar, ctx->canvas_width, WHITEBOARD_TOOLBAR_HEIGHT);
    lv_obj_align(toolbar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(toolbar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(toolbar, 0, 0);
    lv_obj_set_style_border_width(toolbar, 0, 0);
    lv_obj_set_style_bg_color(toolbar, lv_color_hex(0xEFF6FF), 0);
    lv_obj_set_style_pad_left(toolbar, 24, 0);
    lv_obj_set_style_pad_right(toolbar, 24, 0);
    lv_obj_set_style_pad_top(toolbar, 12, 0);
    lv_obj_set_style_pad_bottom(toolbar, 12, 0);
    lv_obj_set_flex_flow(toolbar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(toolbar, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    ctx->pen_btn = whiteboard_create_tool_button(toolbar,
                                                 LV_SYMBOL_EDIT " 画笔");
    lv_obj_add_event_cb(ctx->pen_btn, whiteboard_pen_event_cb, LV_EVENT_CLICKED, ctx);
    lv_obj_add_event_cb(ctx->pen_btn, whiteboard_pen_event_cb, LV_EVENT_LONG_PRESSED, ctx);

    ctx->eraser_btn = whiteboard_create_tool_button(toolbar,
                                                    LV_SYMBOL_TRASH " 橡皮");
    lv_obj_add_event_cb(ctx->eraser_btn, whiteboard_eraser_event_cb, LV_EVENT_CLICKED, ctx);
    lv_obj_add_event_cb(ctx->eraser_btn, whiteboard_eraser_event_cb, LV_EVENT_LONG_PRESSED, ctx);

    clear_btn = whiteboard_create_tool_button(toolbar,
                                              LV_SYMBOL_REFRESH " 清空");
    lv_obj_set_style_bg_color(clear_btn, lv_color_hex(0xF25F5C), 0);
    lv_obj_set_style_text_color(clear_btn, lv_color_white(), 0);
    lv_obj_add_event_cb(clear_btn, whiteboard_clear_btn_event_cb, LV_EVENT_CLICKED, ctx);

    ctx->settings_backdrop = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->settings_backdrop, ctx->canvas_width, height);
    lv_obj_align(ctx->settings_backdrop, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(ctx->settings_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx->settings_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(ctx->settings_backdrop, 0, 0);
    lv_obj_set_style_border_width(ctx->settings_backdrop, 0, 0);
    lv_obj_set_style_bg_color(ctx->settings_backdrop, lv_color_hex(0xDBEAFE), 0);
    lv_obj_set_style_bg_opa(ctx->settings_backdrop, LV_OPA_70, 0);
    lv_obj_add_flag(ctx->settings_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(ctx->settings_backdrop, whiteboard_backdrop_event_cb, LV_EVENT_PRESSED, ctx);
    lv_obj_add_event_cb(ctx->settings_backdrop, whiteboard_backdrop_event_cb, LV_EVENT_CLICKED, ctx);
    lv_obj_add_event_cb(ctx->settings_backdrop, whiteboard_backdrop_event_cb, LV_EVENT_RELEASED, ctx);

    ctx->settings_panel = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->settings_panel, WHITEBOARD_PANEL_WIDTH, WHITEBOARD_PANEL_HEIGHT);
    lv_obj_align(ctx->settings_panel, LV_ALIGN_CENTER, 0, -8);
    lv_obj_clear_flag(ctx->settings_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx->settings_panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(ctx->settings_panel, 8, 0);
    lv_obj_set_style_border_width(ctx->settings_panel, 0, 0);
    lv_obj_set_style_bg_color(ctx->settings_panel, lv_color_white(), 0);
    lv_obj_set_style_shadow_width(ctx->settings_panel, 24, 0);
    lv_obj_set_style_shadow_opa(ctx->settings_panel, LV_OPA_20, 0);
    lv_obj_add_flag(ctx->settings_panel, LV_OBJ_FLAG_HIDDEN);

    ctx->settings_title_label = lv_label_create(ctx->settings_panel);
    ui_language_apply_font(ctx->settings_title_label);
    lv_obj_set_style_text_color(ctx->settings_title_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->settings_title_label, LV_ALIGN_TOP_LEFT, 12, 10);

    width_hint_label = lv_label_create(ctx->settings_panel);
    ui_language_apply_font(width_hint_label);
    lv_label_set_text(width_hint_label, ui_text(UI_TEXT_BRUSH_WIDTH));
    lv_obj_set_style_text_color(width_hint_label, lv_color_hex(0x486581), 0);
    lv_obj_align(width_hint_label, LV_ALIGN_TOP_LEFT, 8, 42);

    ctx->width_value_label = lv_label_create(ctx->settings_panel);
    ui_language_apply_font(ctx->width_value_label);
    lv_obj_set_style_text_color(ctx->width_value_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->width_value_label, LV_ALIGN_TOP_RIGHT, -12, 42);

    ctx->width_slider = lv_slider_create(ctx->settings_panel);
    lv_obj_set_size(ctx->width_slider, WHITEBOARD_PANEL_WIDTH - 36, 14);
    lv_obj_align(ctx->width_slider, LV_ALIGN_TOP_MID, 0, 72);
    lv_obj_set_style_bg_color(ctx->width_slider, lv_color_hex(0xCBD5E1), LV_PART_MAIN);
    lv_obj_set_style_bg_color(ctx->width_slider, lv_color_hex(0x2563EB), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(ctx->width_slider, lv_color_hex(0x2563EB), LV_PART_KNOB);
    lv_obj_add_event_cb(ctx->width_slider, whiteboard_width_slider_event_cb, LV_EVENT_VALUE_CHANGED, ctx);

    ctx->color_hint_label = lv_label_create(ctx->settings_panel);
    ui_language_apply_font(ctx->color_hint_label);
    lv_label_set_text(ctx->color_hint_label, ui_text(UI_TEXT_PEN_COLOR));
    lv_obj_set_style_text_color(ctx->color_hint_label, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->color_hint_label, LV_ALIGN_TOP_LEFT, 8, 108);

    ctx->eraser_preview_hint_label = lv_label_create(ctx->settings_panel);
    ui_language_apply_font(ctx->eraser_preview_hint_label);
    lv_label_set_text(ctx->eraser_preview_hint_label, ui_text(UI_TEXT_ERASER_PREVIEW));
    lv_obj_set_style_text_color(ctx->eraser_preview_hint_label, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->eraser_preview_hint_label, LV_ALIGN_TOP_LEFT, 8, 108);

    ctx->eraser_preview_box = lv_obj_create(ctx->settings_panel);
    lv_obj_set_size(ctx->eraser_preview_box, WHITEBOARD_PANEL_WIDTH - 24, 60);
    lv_obj_align(ctx->eraser_preview_box, LV_ALIGN_TOP_MID, 0, 132);
    lv_obj_clear_flag(ctx->eraser_preview_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->eraser_preview_box, 14, 0);
    lv_obj_set_style_border_width(ctx->eraser_preview_box, 1, 0);
    lv_obj_set_style_border_color(ctx->eraser_preview_box, lv_color_hex(0xCBD5E1), 0);
    lv_obj_set_style_bg_color(ctx->eraser_preview_box, lv_color_hex(0xE2E8F0), 0);
    lv_obj_set_style_pad_all(ctx->eraser_preview_box, 0, 0);

    ctx->eraser_preview_dot = lv_obj_create(ctx->eraser_preview_box);
    lv_obj_clear_flag(ctx->eraser_preview_dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->eraser_preview_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ctx->eraser_preview_dot, 2, 0);
    lv_obj_set_style_border_color(ctx->eraser_preview_dot, lv_color_hex(0x94A3B8), 0);
    lv_obj_set_style_bg_color(ctx->eraser_preview_dot, lv_color_white(), 0);
    lv_obj_set_style_shadow_width(ctx->eraser_preview_dot, 0, 0);
    lv_obj_set_style_pad_all(ctx->eraser_preview_dot, 0, 0);
    lv_obj_center(ctx->eraser_preview_dot);

    for (i = 0; i < sizeof(ctx->color_buttons) / sizeof(ctx->color_buttons[0]); i++)
    {
        ctx->color_buttons[i] = lv_btn_create(ctx->settings_panel);
        lv_obj_set_size(ctx->color_buttons[i], 48, 48);
        lv_obj_align(ctx->color_buttons[i], LV_ALIGN_TOP_LEFT, 12 + (i * 68), 136);
        lv_obj_set_style_pad_all(ctx->color_buttons[i], 0, 0);
        lv_obj_add_event_cb(ctx->color_buttons[i], whiteboard_color_btn_event_cb, LV_EVENT_CLICKED, ctx);

        clear_btn_label = lv_label_create(ctx->color_buttons[i]);
        lv_label_set_text(clear_btn_label, "");
        lv_obj_center(clear_btn_label);
    }

    whiteboard_refresh_tool_buttons(ctx);
    whiteboard_update_settings_panel(ctx);
    whiteboard_clear_canvas(ctx);

    return ctx->root;
}

void lv_whiteboard_clear(lv_obj_t *whiteboard)
{
    whiteboard_ctx_t *ctx = whiteboard_get_ctx(whiteboard);

    if (ctx == RT_NULL)
    {
        return;
    }

    whiteboard_clear_canvas(ctx);
}

void lv_whiteboard_set_tool(lv_obj_t *whiteboard, lv_whiteboard_tool_t tool)
{
    whiteboard_ctx_t *ctx = whiteboard_get_ctx(whiteboard);

    if (ctx == RT_NULL)
    {
        return;
    }

    ctx->active_tool = tool;
    if (ctx->active_tool != LV_WHITEBOARD_TOOL_ERASER)
    {
        ctx->active_tool = LV_WHITEBOARD_TOOL_PEN;
    }

    whiteboard_hide_eraser_cursor(ctx);
    whiteboard_refresh_tool_buttons(ctx);
    whiteboard_update_status(ctx);
}

void lv_whiteboard_set_pen_style(lv_obj_t *whiteboard, lv_coord_t width, lv_color_t color)
{
    whiteboard_ctx_t *ctx = whiteboard_get_ctx(whiteboard);

    if (ctx == RT_NULL)
    {
        return;
    }

    ctx->pen_width = whiteboard_clamp_value(width, WHITEBOARD_PEN_WIDTH_MIN, WHITEBOARD_PEN_WIDTH_MAX);
    ctx->pen_color = color;
    whiteboard_refresh_color_buttons(ctx);
    whiteboard_update_settings_panel(ctx);
    whiteboard_update_status(ctx);
}

void lv_whiteboard_set_eraser_width(lv_obj_t *whiteboard, lv_coord_t width)
{
    whiteboard_ctx_t *ctx = whiteboard_get_ctx(whiteboard);

    if (ctx == RT_NULL)
    {
        return;
    }

    ctx->eraser_width = whiteboard_clamp_value(width, WHITEBOARD_ERASER_MIN, WHITEBOARD_ERASER_MAX);
    whiteboard_update_settings_panel(ctx);
    whiteboard_update_status(ctx);
}

void lv_whiteboard_remote_draw(lv_obj_t *whiteboard, lv_whiteboard_draw_type_t type, lv_coord_t x, lv_coord_t y)
{
    whiteboard_ctx_t *ctx = whiteboard_get_ctx(whiteboard);
    lv_point_t point;

    if (ctx == RT_NULL)
    {
        return;
    }

    point.x = x;
    point.y = y;
    whiteboard_draw_input(ctx, type, point);
}
