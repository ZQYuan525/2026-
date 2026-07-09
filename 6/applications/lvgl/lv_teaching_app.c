/*
 * Teaching projection system app shell.
 */

#include "lv_teaching_app.h"
#include "lv_whiteboard.h"
#include <rtthread.h>
#include <string.h>

typedef struct
{
    lv_obj_t *root;
    lv_obj_t *page_host;
    lv_obj_t *overlay_btn;
    lv_obj_t *message_box;
    lv_obj_t *home_page;
    lv_teaching_home_status_t home_status;
    lv_teaching_feature_id_t selected_feature;
    lv_coord_t width;
    lv_coord_t height;
} teaching_app_ctx_t;

static teaching_app_ctx_t *teaching_app_get_ctx(lv_obj_t *app)
{
    if (app == RT_NULL)
    {
        return RT_NULL;
    }

    return (teaching_app_ctx_t *)lv_obj_get_user_data(app);
}

static const char *teaching_app_feature_title(lv_teaching_feature_id_t feature)
{
    switch (feature)
    {
    case LV_TEACHING_FEATURE_WHITEBOARD:
        return "Whiteboard";
    case LV_TEACHING_FEATURE_COURSEWARE:
        return "Courseware";
    case LV_TEACHING_FEATURE_SETTINGS:
        return "Settings";
    case LV_TEACHING_FEATURE_TIMER:
        return "Timer";
    default:
        return "Feature";
    }
}

static void teaching_app_close_message(teaching_app_ctx_t *ctx)
{
    if (ctx->message_box != RT_NULL)
    {
        lv_obj_del(ctx->message_box);
        ctx->message_box = RT_NULL;
    }
}

static void teaching_app_msgbox_event_cb(lv_event_t *e)
{
    teaching_app_ctx_t *ctx = (teaching_app_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL && lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED)
    {
        teaching_app_close_message(ctx);
    }
}

static void teaching_app_show_message(teaching_app_ctx_t *ctx, const char *title, const char *text)
{
    static const char *btns[] = {"OK", ""};

    teaching_app_close_message(ctx);
    ctx->message_box = lv_msgbox_create(NULL, title, text, btns, false);
    lv_obj_center(ctx->message_box);
    lv_obj_add_event_cb(ctx->message_box, teaching_app_msgbox_event_cb, LV_EVENT_VALUE_CHANGED, ctx);
}

static void teaching_app_render_home(teaching_app_ctx_t *ctx);

static void teaching_app_overlay_home_event_cb(lv_event_t *e)
{
    teaching_app_ctx_t *ctx = (teaching_app_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL && lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        teaching_app_render_home(ctx);
    }
}

static void teaching_app_show_overlay_home(teaching_app_ctx_t *ctx)
{
    lv_obj_t *label;

    if (ctx->overlay_btn == RT_NULL)
    {
        ctx->overlay_btn = lv_btn_create(ctx->root);
        lv_obj_set_size(ctx->overlay_btn, 116, 36);
        lv_obj_align(ctx->overlay_btn, LV_ALIGN_TOP_RIGHT, -10, 6);
        lv_obj_set_style_radius(ctx->overlay_btn, 18, 0);
        lv_obj_set_style_bg_color(ctx->overlay_btn, lv_color_hex(0x102A43), 0);
        lv_obj_set_style_bg_color(ctx->overlay_btn, lv_color_hex(0x243B53), LV_STATE_PRESSED);
        lv_obj_set_style_border_width(ctx->overlay_btn, 0, 0);
        lv_obj_add_event_cb(ctx->overlay_btn, teaching_app_overlay_home_event_cb, LV_EVENT_CLICKED, ctx);

        label = lv_label_create(ctx->overlay_btn);
        lv_label_set_text(label, LV_SYMBOL_HOME " Home");
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_center(label);
    }
    else
    {
        lv_obj_clear_flag(ctx->overlay_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

static void teaching_app_hide_overlay_home(teaching_app_ctx_t *ctx)
{
    if (ctx->overlay_btn != RT_NULL)
    {
        lv_obj_add_flag(ctx->overlay_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

static void teaching_app_clear_host(teaching_app_ctx_t *ctx)
{
    teaching_app_close_message(ctx);
    ctx->home_page = RT_NULL;
    lv_obj_clean(ctx->page_host);
}

static void teaching_app_show_placeholder(teaching_app_ctx_t *ctx,
                                          lv_teaching_feature_id_t feature,
                                          const char *reason)
{
    lv_obj_t *page;
    lv_obj_t *title;
    lv_obj_t *body;

    teaching_app_clear_host(ctx);

    page = lv_obj_create(ctx->page_host);
    lv_obj_set_size(page, ctx->width, ctx->height);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(page, 0, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_bg_color(page, lv_color_hex(0xF8FAFC), 0);

    title = lv_label_create(page);
    lv_label_set_text_fmt(title, "%s", teaching_app_feature_title(feature));
    lv_obj_set_style_text_color(title, lv_color_hex(0x102A43), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 24, 40);

    body = lv_label_create(page);
    lv_label_set_text_fmt(body,
                          "Reserved page for later integration.\n\n%s\n\nThe app shell API is kept stable for nested pages.",
                          reason);
    lv_obj_set_style_text_color(body, lv_color_hex(0x486581), 0);
    lv_obj_align(body, LV_ALIGN_LEFT_MID, 24, 0);

    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_show_whiteboard(teaching_app_ctx_t *ctx)
{
    lv_obj_t *page;
    lv_obj_t *whiteboard;

    teaching_app_clear_host(ctx);

    page = lv_obj_create(ctx->page_host);
    lv_obj_set_size(page, ctx->width, ctx->height);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(page, 0, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_bg_color(page, lv_color_hex(0xD9E2EC), 0);
    lv_obj_set_style_pad_all(page, 0, 0);

    whiteboard = lv_whiteboard_create(page, ctx->width, ctx->height - 40);
    if (whiteboard != RT_NULL)
    {
        lv_obj_align(whiteboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    }

    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_render_feature(teaching_app_ctx_t *ctx, lv_teaching_feature_id_t feature)
{
    ctx->selected_feature = feature;

    if (feature == LV_TEACHING_FEATURE_WHITEBOARD)
    {
        teaching_app_show_whiteboard(ctx);
    }
    else
    {
        teaching_app_show_placeholder(ctx, feature, "Feature page placeholder");
    }
}

static void teaching_app_home_action_cb(lv_teaching_home_action_t action,
                                        lv_teaching_feature_id_t feature,
                                        void *user_data)
{
    teaching_app_ctx_t *ctx = (teaching_app_ctx_t *)user_data;

    if (ctx == RT_NULL)
    {
        return;
    }

    switch (action)
    {
    case LV_TEACHING_HOME_ACTION_OPEN:
        teaching_app_render_feature(ctx, feature);
        break;

    case LV_TEACHING_HOME_ACTION_OPEN_RECENT:
        ctx->selected_feature = feature;
        teaching_app_show_placeholder(ctx, feature, "Recent lesson / recent plan shortcut placeholder");
        break;

    case LV_TEACHING_HOME_ACTION_QUICK_START:
        ctx->selected_feature = feature;
        teaching_app_show_placeholder(ctx, feature, "Quick start placeholder");
        break;

    case LV_TEACHING_HOME_ACTION_SHORTCUT_HOME:
        teaching_app_render_home(ctx);
        break;

    case LV_TEACHING_HOME_ACTION_SHORTCUT_HELP:
        teaching_app_show_message(ctx,
                                  "Help",
                                  "1. Tap a feature card to enter.\n2. Long press a card for recent use or quick start.");
        break;

    case LV_TEACHING_HOME_ACTION_SHORTCUT_SLEEP:
        teaching_app_show_message(ctx,
                                  "Sleep",
                                  "Sleep page reserved.\nCurrent demo keeps wake-up flow open.");
        break;

    default:
        break;
    }
}

static void teaching_app_render_home(teaching_app_ctx_t *ctx)
{
    teaching_app_clear_host(ctx);
    teaching_app_hide_overlay_home(ctx);

    ctx->home_page = lv_teaching_home_create(ctx->page_host,
                                             ctx->width,
                                             ctx->height,
                                             &ctx->home_status,
                                             teaching_app_home_action_cb,
                                             ctx);
    if (ctx->home_page != RT_NULL)
    {
        lv_teaching_home_set_selected_feature(ctx->home_page, ctx->selected_feature);
    }
}

static void teaching_app_delete_event_cb(lv_event_t *e)
{
    teaching_app_ctx_t *ctx = (teaching_app_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL)
    {
        teaching_app_close_message(ctx);
        rt_free(ctx);
    }
}

lv_obj_t *lv_teaching_app_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    teaching_app_ctx_t *ctx;

    if (parent == RT_NULL)
    {
        return RT_NULL;
    }

    ctx = (teaching_app_ctx_t *)rt_malloc(sizeof(teaching_app_ctx_t));
    if (ctx == RT_NULL)
    {
        return RT_NULL;
    }
    memset(ctx, 0, sizeof(*ctx));

    ctx->width = width;
    ctx->height = height;
    ctx->selected_feature = LV_TEACHING_FEATURE_WHITEBOARD;

    lv_teaching_home_default_status(&ctx->home_status);
    rt_strncpy(ctx->home_status.recent_lesson,
               "Recent lesson: Senior Math / Function Review",
               sizeof(ctx->home_status.recent_lesson) - 1);

    ctx->root = lv_obj_create(parent);
    lv_obj_set_size(ctx->root, width, height);
    lv_obj_clear_flag(ctx->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->root, 0, 0);
    lv_obj_set_style_border_width(ctx->root, 0, 0);
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xEDF2F7), 0);
    lv_obj_set_style_pad_all(ctx->root, 0, 0);
    lv_obj_set_user_data(ctx->root, ctx);
    lv_obj_add_event_cb(ctx->root, teaching_app_delete_event_cb, LV_EVENT_DELETE, ctx);

    ctx->page_host = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->page_host, width, height);
    lv_obj_clear_flag(ctx->page_host, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->page_host, 0, 0);
    lv_obj_set_style_border_width(ctx->page_host, 0, 0);
    lv_obj_set_style_bg_opa(ctx->page_host, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(ctx->page_host, 0, 0);

    teaching_app_render_home(ctx);

    return ctx->root;
}

void lv_teaching_app_show_home(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL)
    {
        return;
    }

    teaching_app_render_home(ctx);
}

void lv_teaching_app_open_feature(lv_obj_t *app, lv_teaching_feature_id_t feature)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL)
    {
        return;
    }

    teaching_app_render_feature(ctx, feature);
}

void lv_teaching_app_update_status(lv_obj_t *app, const lv_teaching_home_status_t *status)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL || status == RT_NULL)
    {
        return;
    }

    memcpy(&ctx->home_status, status, sizeof(ctx->home_status));
    if (ctx->home_page != RT_NULL)
    {
        lv_teaching_home_update_status(ctx->home_page, &ctx->home_status);
    }
}
