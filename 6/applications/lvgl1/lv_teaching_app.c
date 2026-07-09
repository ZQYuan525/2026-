/*
 * Teaching projection system app shell.
 */

#include "lv_teaching_app.h"
#include "lv_courseware_view.h"
#include "lv_quiz_view.h"
#include "lv_teaching_timer.h"
#include "lv_whiteboard.h"
#include "ui_language.h"
#include "extra/libs/qrcode/lv_qrcode.h"
#include <lcd_port.h>
#include <rtthread.h>
#include <string.h>

typedef struct
{
    lv_obj_t *root;
    lv_obj_t *page_host;
    lv_obj_t *overlay_btn;
    lv_obj_t *overlay_home_label;
    lv_obj_t *message_box;
    lv_obj_t *home_page;
    lv_obj_t *courseware_page;
    lv_obj_t *whiteboard_page;
    lv_obj_t *timer_page;
    lv_obj_t *quiz_page;
    lv_obj_t *settings_title_label;
    lv_obj_t *settings_brightness_label;
    lv_obj_t *settings_brightness_value_label;
    lv_obj_t *settings_brightness_slider;
    lv_obj_t *settings_language_label;
    lv_obj_t *settings_language_btn_label;
    lv_teaching_home_status_t home_status;
    lv_quiz_data_t quiz_data;
    lv_teaching_feature_id_t selected_feature;
    rt_uint8_t settings_brightness_level;
    lv_coord_t whiteboard_pen_width;
    lv_coord_t whiteboard_eraser_width;
    lv_color_t whiteboard_pen_color;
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
        return ui_text(UI_TEXT_WHITEBOARD);
    case LV_TEACHING_FEATURE_COURSEWARE:
        return ui_text(UI_TEXT_COURSEWARE);
    case LV_TEACHING_FEATURE_SETTINGS:
        return ui_text(UI_TEXT_SETTINGS);
    case LV_TEACHING_FEATURE_TIMER:
        return ui_text(UI_TEXT_TIMER);
    case LV_TEACHING_FEATURE_QUIZ:
        return ui_text(UI_TEXT_QUIZ);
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

static void teaching_app_refresh_overlay_home(teaching_app_ctx_t *ctx)
{
    if (ctx != RT_NULL && ctx->overlay_home_label != RT_NULL)
    {
        lv_label_set_text_fmt(ctx->overlay_home_label, LV_SYMBOL_HOME " %s", ui_text(UI_TEXT_HOME));
        lv_obj_center(ctx->overlay_home_label);
    }
}

static void teaching_app_show_overlay_home(teaching_app_ctx_t *ctx)
{
    if (ctx->overlay_btn == RT_NULL)
    {
        ctx->overlay_btn = lv_btn_create(ctx->root);
        lv_obj_set_size(ctx->overlay_btn, 156, 52);
        lv_obj_align(ctx->overlay_btn, LV_ALIGN_TOP_RIGHT, -96, 10);
        lv_obj_set_style_radius(ctx->overlay_btn, 8, 0);
        lv_obj_set_style_bg_color(ctx->overlay_btn, lv_color_hex(0xDBEAFE), 0);
        lv_obj_set_style_bg_color(ctx->overlay_btn, lv_color_hex(0xBFDBFE), LV_STATE_PRESSED);
        lv_obj_set_style_border_width(ctx->overlay_btn, 1, 0);
        lv_obj_set_style_border_color(ctx->overlay_btn, lv_color_hex(0x93C5FD), 0);
        lv_obj_add_event_cb(ctx->overlay_btn, teaching_app_overlay_home_event_cb, LV_EVENT_CLICKED, ctx);

        ctx->overlay_home_label = lv_label_create(ctx->overlay_btn);
        ui_language_apply_font(ctx->overlay_home_label);
        lv_obj_set_style_text_color(ctx->overlay_home_label, lv_color_hex(0x1E3A8A), 0);
    }
    else
    {
        lv_obj_clear_flag(ctx->overlay_btn, LV_OBJ_FLAG_HIDDEN);
    }

    teaching_app_refresh_overlay_home(ctx);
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
    ctx->courseware_page = RT_NULL;
    ctx->whiteboard_page = RT_NULL;
    ctx->timer_page = RT_NULL;
    ctx->quiz_page = RT_NULL;
    ctx->settings_title_label = RT_NULL;
    ctx->settings_brightness_label = RT_NULL;
    ctx->settings_brightness_value_label = RT_NULL;
    ctx->settings_brightness_slider = RT_NULL;
    ctx->settings_language_label = RT_NULL;
    ctx->settings_language_btn_label = RT_NULL;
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
    ui_language_apply_font(title);
    lv_label_set_text_fmt(title, "%s", teaching_app_feature_title(feature));
    lv_obj_set_style_text_color(title, lv_color_hex(0x102A43), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);

    body = lv_label_create(page);
    ui_language_apply_font(body);
    lv_label_set_text_fmt(body,
                          "Reserved page for later integration.\n\n%s\n\nThe app shell API is kept stable for nested pages.",
                          reason);
    lv_obj_set_style_text_color(body, lv_color_hex(0x486581), 0);
    lv_obj_set_width(body, 560);
    lv_obj_align(body, LV_ALIGN_CENTER, 0, 10);

    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_show_whiteboard(teaching_app_ctx_t *ctx)
{
    lv_obj_t *page;
    teaching_app_clear_host(ctx);

    page = lv_obj_create(ctx->page_host);
    lv_obj_set_size(page, ctx->width, ctx->height);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(page, 0, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_bg_color(page, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(page, 0, 0);

    ctx->whiteboard_page = lv_whiteboard_create(page, ctx->width, ctx->height - 40);
    if (ctx->whiteboard_page != RT_NULL)
    {
        lv_obj_align(ctx->whiteboard_page, LV_ALIGN_BOTTOM_MID, 0, 0);
    }

    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_show_timer(teaching_app_ctx_t *ctx)
{
    lv_obj_t *page;

    teaching_app_clear_host(ctx);

    page = lv_obj_create(ctx->page_host);
    lv_obj_set_size(page, ctx->width, ctx->height);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(page, 0, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_bg_color(page, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(page, 0, 0);

    ctx->timer_page = lv_teaching_timer_create(page, ctx->width, ctx->height - 40);
    if (ctx->timer_page != RT_NULL)
    {
        lv_obj_align(ctx->timer_page, LV_ALIGN_BOTTOM_MID, 0, 0);
    }

    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_show_quiz(teaching_app_ctx_t *ctx)
{
    lv_obj_t *page;

    teaching_app_clear_host(ctx);

    page = lv_obj_create(ctx->page_host);
    lv_obj_set_size(page, ctx->width, ctx->height);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(page, 0, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_bg_color(page, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(page, 0, 0);

    ctx->quiz_page = lv_quiz_view_create(page, ctx->width, ctx->height - 40);
    if (ctx->quiz_page != RT_NULL)
    {
        lv_obj_align(ctx->quiz_page, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_quiz_view_update(ctx->quiz_page, &ctx->quiz_data);
    }

    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_refresh_settings_text(teaching_app_ctx_t *ctx)
{
    if (ctx == RT_NULL)
    {
        return;
    }

    if (ctx->settings_title_label != RT_NULL)
    {
        lv_label_set_text(ctx->settings_title_label,
                          ui_text(UI_TEXT_SETTINGS));
    }

    if (ctx->settings_brightness_label != RT_NULL)
    {
        lv_label_set_text(ctx->settings_brightness_label,
                          ui_text(UI_TEXT_SCREEN_BRIGHTNESS));
    }

    if (ctx->settings_brightness_value_label != RT_NULL)
    {
        lv_label_set_text_fmt(ctx->settings_brightness_value_label,
                              ui_text(UI_TEXT_BRIGHTNESS_VALUE),
                              (int)ctx->settings_brightness_level);
    }

    if (ctx->settings_language_label != RT_NULL)
    {
        lv_label_set_text(ctx->settings_language_label,
                          ui_text(UI_TEXT_LANGUAGE));
    }

    if (ctx->settings_language_btn_label != RT_NULL)
    {
        lv_label_set_text(ctx->settings_language_btn_label, ui_text(UI_TEXT_CHINESE));
    }
}

static void teaching_app_apply_brightness(teaching_app_ctx_t *ctx, rt_uint8_t level)
{
    if (ctx == RT_NULL)
    {
        return;
    }

    if (level > 10)
    {
        level = 10;
    }

    ctx->settings_brightness_level = level;
    ctx->home_status.brightness_level = level;
    lcd_backlight_set_level(level);
    if (ctx->settings_brightness_slider != RT_NULL)
    {
        lv_slider_set_value(ctx->settings_brightness_slider, level, LV_ANIM_OFF);
    }
    teaching_app_refresh_settings_text(ctx);
}

static void teaching_app_refresh_language_status(teaching_app_ctx_t *ctx)
{
    if (ctx == RT_NULL)
    {
        return;
    }

    rt_strncpy(ctx->home_status.recent_lesson,
               "最近课程：高数 / 函数复习",
               sizeof(ctx->home_status.recent_lesson) - 1);
    ctx->home_status.recent_lesson[sizeof(ctx->home_status.recent_lesson) - 1] = '\0';
}

static void teaching_app_brightness_slider_event_cb(lv_event_t *e)
{
    teaching_app_ctx_t *ctx = (teaching_app_ctx_t *)lv_event_get_user_data(e);
    lv_obj_t *slider = lv_event_get_target(e);

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED)
    {
        return;
    }

    teaching_app_apply_brightness(ctx, (rt_uint8_t)lv_slider_get_value(slider));
}

static void teaching_app_language_btn_event_cb(lv_event_t *e)
{
    teaching_app_ctx_t *ctx = (teaching_app_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    ui_language_set(UI_LANGUAGE_ZH);
    teaching_app_refresh_language_status(ctx);
    teaching_app_refresh_settings_text(ctx);
    teaching_app_refresh_overlay_home(ctx);
}

static lv_obj_t *teaching_app_create_setting_panel(lv_obj_t *parent)
{
    lv_obj_t *panel = lv_obj_create(parent);

    lv_obj_set_size(panel, 520, 92);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 8, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0xD9E2EC), 0);
    lv_obj_set_style_bg_color(panel, lv_color_white(), 0);
    lv_obj_set_style_pad_all(panel, 16, 0);

    return panel;
}

static void teaching_app_show_settings(teaching_app_ctx_t *ctx)
{
    lv_obj_t *page;
    lv_obj_t *brightness_panel;
    lv_obj_t *language_panel;
    lv_obj_t *slider;
    lv_obj_t *language_btn;

    teaching_app_clear_host(ctx);

    page = lv_obj_create(ctx->page_host);
    lv_obj_set_size(page, ctx->width, ctx->height);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(page, 0, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_bg_color(page, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(page, 0, 0);

    ctx->settings_title_label = lv_label_create(page);
    ui_language_apply_font(ctx->settings_title_label);
    lv_obj_set_style_text_color(ctx->settings_title_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->settings_title_label, LV_ALIGN_TOP_MID, 0, 48);

    brightness_panel = teaching_app_create_setting_panel(page);
    lv_obj_align(brightness_panel, LV_ALIGN_TOP_MID, 0, 104);

    ctx->settings_brightness_label = lv_label_create(brightness_panel);
    ui_language_apply_font(ctx->settings_brightness_label);
    lv_obj_set_style_text_color(ctx->settings_brightness_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->settings_brightness_label, LV_ALIGN_TOP_LEFT, 0, 0);

    ctx->settings_brightness_value_label = lv_label_create(brightness_panel);
    ui_language_apply_font(ctx->settings_brightness_value_label);
    lv_obj_set_style_text_color(ctx->settings_brightness_value_label, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->settings_brightness_value_label, LV_ALIGN_TOP_RIGHT, 0, 0);

    slider = lv_slider_create(brightness_panel);
    ctx->settings_brightness_slider = slider;
    lv_obj_set_size(slider, 480, 14);
    lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -6);
    lv_slider_set_range(slider, 0, 10);
    lv_slider_set_value(slider, ctx->settings_brightness_level, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0xCBD5E1), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x60A5FA), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x2563EB), LV_PART_KNOB);
    lv_obj_add_event_cb(slider, teaching_app_brightness_slider_event_cb, LV_EVENT_VALUE_CHANGED, ctx);

    language_panel = teaching_app_create_setting_panel(page);
    lv_obj_align(language_panel, LV_ALIGN_TOP_MID, 0, 216);

    ctx->settings_language_label = lv_label_create(language_panel);
    ui_language_apply_font(ctx->settings_language_label);
    lv_obj_set_style_text_color(ctx->settings_language_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->settings_language_label, LV_ALIGN_LEFT_MID, 0, 0);

    language_btn = lv_btn_create(language_panel);
    lv_obj_set_size(language_btn, 150, 44);
    lv_obj_align(language_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_radius(language_btn, 8, 0);
    lv_obj_set_style_border_width(language_btn, 0, 0);
    lv_obj_set_style_bg_color(language_btn, lv_color_hex(0x60A5FA), 0);
    lv_obj_set_style_bg_color(language_btn, lv_color_hex(0x3B82F6), LV_STATE_PRESSED);
    lv_obj_add_event_cb(language_btn, teaching_app_language_btn_event_cb, LV_EVENT_CLICKED, ctx);

    ctx->settings_language_btn_label = lv_label_create(language_btn);
    ui_language_apply_font(ctx->settings_language_btn_label);
    lv_obj_set_style_text_color(ctx->settings_language_btn_label, lv_color_white(), 0);
    lv_obj_center(ctx->settings_language_btn_label);

    teaching_app_refresh_settings_text(ctx);
    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_show_qrcode(teaching_app_ctx_t *ctx)
{
    lv_obj_t *page;
    lv_obj_t *qr;
    lv_obj_t *title;
    lv_obj_t *hint;
    lv_obj_t *url;

    teaching_app_clear_host(ctx);

    page = lv_obj_create(ctx->page_host);
    lv_obj_set_size(page, ctx->width, ctx->height);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(page, 0, 0);
    lv_obj_set_style_border_width(page, 0, 0);
    lv_obj_set_style_bg_color(page, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(page, 0, 0);

    title = lv_label_create(page);
    ui_language_apply_font(title);
    lv_label_set_text(title, ui_text(UI_TEXT_QRCODE_CONTROL));
    lv_obj_set_style_text_color(title, lv_color_hex(0x102A43), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 34);

    qr = lv_qrcode_create(page, 220, lv_color_black(), lv_color_white());
    lv_qrcode_update(qr,
                     ctx->home_status.control_url,
                     rt_strlen(ctx->home_status.control_url));
    lv_obj_align(qr, LV_ALIGN_CENTER, -118, 18);

    hint = lv_label_create(page);
    ui_language_apply_font(hint);
    if (rt_strcmp(ctx->home_status.control_net_mode, "AP") == 0)
    {
        lv_label_set_text_fmt(hint,
                              "连接热点：%s\n扫码控制\n仍需输入 PIN",
                              ctx->home_status.network_name);
    }
    else
    {
        lv_label_set_text(hint, "控制地址\n扫码控制\n仍需输入 PIN");
    }
    lv_obj_set_style_text_color(hint, lv_color_hex(0x334155), 0);
    lv_obj_align(hint, LV_ALIGN_CENTER, 160, -18);

    url = lv_label_create(page);
    lv_label_set_text(url, ctx->home_status.control_url);
    lv_obj_set_style_text_color(url, lv_color_hex(0x2563EB), 0);
    lv_obj_align(url, LV_ALIGN_CENTER, 160, 64);

    teaching_app_show_overlay_home(ctx);
}

static void teaching_app_show_courseware(teaching_app_ctx_t *ctx)
{
    teaching_app_clear_host(ctx);

    ctx->courseware_page = lv_courseware_view_create(ctx->page_host, ctx->width, ctx->height);
    if (ctx->courseware_page != RT_NULL)
    {
        lv_obj_align(ctx->courseware_page, LV_ALIGN_CENTER, 0, 0);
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
    else if (feature == LV_TEACHING_FEATURE_TIMER)
    {
        teaching_app_show_timer(ctx);
    }
    else if (feature == LV_TEACHING_FEATURE_COURSEWARE)
    {
        teaching_app_show_courseware(ctx);
    }
    else if (feature == LV_TEACHING_FEATURE_QUIZ)
    {
        teaching_app_show_quiz(ctx);
    }
    else if (feature == LV_TEACHING_FEATURE_SETTINGS)
    {
        teaching_app_show_settings(ctx);
    }
    else
    {
        teaching_app_show_placeholder(ctx, feature, "功能页面预留");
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
        teaching_app_show_placeholder(ctx, feature, "最近课程入口预留");
        break;

    case LV_TEACHING_HOME_ACTION_QUICK_START:
        ctx->selected_feature = feature;
        teaching_app_show_placeholder(ctx, feature, "快速开始预留");
        break;

    case LV_TEACHING_HOME_ACTION_SHORTCUT_QRCODE:
        teaching_app_show_qrcode(ctx);
        break;

    case LV_TEACHING_HOME_ACTION_SHORTCUT_HELP:
        teaching_app_show_message(ctx,
                                  ui_text(UI_TEXT_HELP),
                                  "1. 点击功能卡片进入。\n2. 长按卡片可打开最近使用或快速开始。");
        break;

    case LV_TEACHING_HOME_ACTION_SHORTCUT_SLEEP:
        teaching_app_show_message(ctx,
                                  ui_text(UI_TEXT_SLEEP),
                                  "休眠页面已预留。\n当前演示保留唤醒流程。");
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
    ctx->whiteboard_pen_width = 4;
    ctx->whiteboard_eraser_width = 20;
    ctx->whiteboard_pen_color = lv_color_hex(0x101828);
    ctx->selected_feature = LV_TEACHING_FEATURE_WHITEBOARD;

    lv_teaching_home_default_status(&ctx->home_status);
    ctx->settings_brightness_level = ctx->home_status.brightness_level;
    teaching_app_refresh_language_status(ctx);

    ctx->root = lv_obj_create(parent);
    lv_obj_set_size(ctx->root, width, height);
    lv_obj_clear_flag(ctx->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->root, 0, 0);
    lv_obj_set_style_border_width(ctx->root, 0, 0);
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xF8FAFC), 0);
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

void lv_teaching_app_show_home_feature(lv_obj_t *app, lv_teaching_feature_id_t feature)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL || feature == LV_TEACHING_FEATURE_NONE)
    {
        return;
    }

    ctx->selected_feature = feature;
    teaching_app_render_home(ctx);
}

void lv_teaching_app_home_open(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL)
    {
        return;
    }

    teaching_app_render_feature(ctx, ctx->selected_feature);
}

void lv_teaching_app_home_prev(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    int idx;

    if (ctx == RT_NULL)
    {
        return;
    }

    idx = (int)ctx->selected_feature;
    idx = (idx - 1 + (int)LV_TEACHING_FEATURE_NONE) % (int)LV_TEACHING_FEATURE_NONE;
    ctx->selected_feature = (lv_teaching_feature_id_t)idx;

    if (ctx->home_page != RT_NULL)
    {
        lv_teaching_home_set_selected_feature(ctx->home_page, ctx->selected_feature);
    }
}

void lv_teaching_app_home_next(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    int idx;

    if (ctx == RT_NULL)
    {
        return;
    }

    idx = (int)ctx->selected_feature;
    idx = (idx + 1) % (int)LV_TEACHING_FEATURE_NONE;
    ctx->selected_feature = (lv_teaching_feature_id_t)idx;

    if (ctx->home_page != RT_NULL)
    {
        lv_teaching_home_set_selected_feature(ctx->home_page, ctx->selected_feature);
    }
}

void lv_teaching_app_home_prev_page(lv_obj_t *app)
{
    lv_teaching_app_home_prev(app);

    if (app != RT_NULL)
    {
        lv_teaching_app_show_home(app);
    }
}

void lv_teaching_app_home_next_page(lv_obj_t *app)
{
    lv_teaching_app_home_next(app);

    if (app != RT_NULL)
    {
        lv_teaching_app_show_home(app);
    }
}

void lv_teaching_app_set_selected_feature(lv_obj_t *app, lv_teaching_feature_id_t feature)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL || feature == LV_TEACHING_FEATURE_NONE)
    {
        return;
    }

    ctx->selected_feature = feature;
    if (ctx->home_page != RT_NULL)
    {
        lv_teaching_home_set_selected_feature(ctx->home_page, feature);
    }
}

lv_teaching_feature_id_t lv_teaching_app_get_selected_feature(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL)
    {
        return LV_TEACHING_FEATURE_NONE;
    }

    return ctx->selected_feature;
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

void lv_teaching_app_courseware_prev(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx != RT_NULL && ctx->courseware_page != RT_NULL)
    {
        lv_courseware_view_prev(ctx->courseware_page);
    }
}

void lv_teaching_app_courseware_next(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx != RT_NULL && ctx->courseware_page != RT_NULL)
    {
        lv_courseware_view_next(ctx->courseware_page);
    }
}

static lv_obj_t *teaching_app_get_or_open_whiteboard(teaching_app_ctx_t *ctx)
{
    if (ctx == RT_NULL)
    {
        return RT_NULL;
    }

    if (ctx->whiteboard_page == RT_NULL)
    {
        teaching_app_show_whiteboard(ctx);
        ctx->selected_feature = LV_TEACHING_FEATURE_WHITEBOARD;
    }

    return ctx->whiteboard_page;
}

void lv_teaching_app_whiteboard_clear(lv_obj_t *app)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    lv_obj_t *whiteboard = teaching_app_get_or_open_whiteboard(ctx);

    if (whiteboard != RT_NULL)
    {
        lv_whiteboard_clear(whiteboard);
    }
}

void lv_teaching_app_whiteboard_set_tool(lv_obj_t *app, lv_whiteboard_tool_t tool)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    lv_obj_t *whiteboard = teaching_app_get_or_open_whiteboard(ctx);

    if (whiteboard != RT_NULL)
    {
        lv_whiteboard_set_tool(whiteboard, tool);
    }
}

void lv_teaching_app_whiteboard_set_pen_width(lv_obj_t *app, lv_coord_t width)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    lv_obj_t *whiteboard = teaching_app_get_or_open_whiteboard(ctx);

    if (whiteboard != RT_NULL)
    {
        ctx->whiteboard_pen_width = width;
        lv_whiteboard_set_pen_style(whiteboard, ctx->whiteboard_pen_width, ctx->whiteboard_pen_color);
    }
}

void lv_teaching_app_whiteboard_set_pen_color(lv_obj_t *app, lv_color_t color)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    lv_obj_t *whiteboard = teaching_app_get_or_open_whiteboard(ctx);

    if (whiteboard != RT_NULL)
    {
        ctx->whiteboard_pen_color = color;
        lv_whiteboard_set_pen_style(whiteboard, ctx->whiteboard_pen_width, ctx->whiteboard_pen_color);
    }
}

void lv_teaching_app_whiteboard_set_eraser_width(lv_obj_t *app, lv_coord_t width)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    lv_obj_t *whiteboard = teaching_app_get_or_open_whiteboard(ctx);

    if (whiteboard != RT_NULL)
    {
        ctx->whiteboard_eraser_width = width;
        lv_whiteboard_set_eraser_width(whiteboard, ctx->whiteboard_eraser_width);
    }
}

void lv_teaching_app_whiteboard_remote_draw(lv_obj_t *app, lv_whiteboard_draw_type_t type, lv_coord_t x, lv_coord_t y)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    lv_obj_t *whiteboard = teaching_app_get_or_open_whiteboard(ctx);

    if (whiteboard != RT_NULL)
    {
        lv_whiteboard_remote_draw(whiteboard, type, x, y);
        ctx->selected_feature = LV_TEACHING_FEATURE_WHITEBOARD;
    }
}

static lv_obj_t *teaching_app_get_or_open_timer(teaching_app_ctx_t *ctx)
{
    if (ctx == RT_NULL)
    {
        return RT_NULL;
    }

    if (ctx->timer_page == RT_NULL)
    {
        teaching_app_show_timer(ctx);
        ctx->selected_feature = LV_TEACHING_FEATURE_TIMER;
    }

    return ctx->timer_page;
}

void lv_teaching_app_timer_control(lv_obj_t *app, lv_teaching_timer_cmd_t cmd, rt_int32_t value)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);
    lv_obj_t *timer = teaching_app_get_or_open_timer(ctx);

    if (timer != RT_NULL)
    {
        lv_teaching_timer_control(timer, cmd, value);
        ctx->selected_feature = LV_TEACHING_FEATURE_TIMER;
    }
}

rt_bool_t lv_teaching_app_get_timer_status(lv_obj_t *app, lv_teaching_timer_status_t *status)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL || ctx->timer_page == RT_NULL)
    {
        return RT_FALSE;
    }

    return lv_teaching_timer_get_status(ctx->timer_page, status);
}

void lv_teaching_app_update_quiz(lv_obj_t *app, const lv_quiz_data_t *data)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL || data == RT_NULL)
    {
        return;
    }

    memcpy(&ctx->quiz_data, data, sizeof(ctx->quiz_data));
    if (ctx->quiz_page != RT_NULL)
    {
        lv_quiz_view_update(ctx->quiz_page, &ctx->quiz_data);
    }
}

void lv_teaching_app_set_brightness(lv_obj_t *app, rt_uint8_t level)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL)
    {
        return;
    }

    teaching_app_apply_brightness(ctx, level);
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

void lv_teaching_app_set_control_net(lv_obj_t *app, const char *mode, const char *ip, rt_bool_t connected)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL || mode == RT_NULL || ip == RT_NULL)
    {
        return;
    }

    rt_strncpy(ctx->home_status.control_net_mode,
               mode,
               sizeof(ctx->home_status.control_net_mode) - 1);
    ctx->home_status.control_net_mode[sizeof(ctx->home_status.control_net_mode) - 1] = '\0';
    rt_strncpy(ctx->home_status.network_name,
               (rt_strcmp(mode, "AP") == 0) ? "TeachProjector" : mode,
               sizeof(ctx->home_status.network_name) - 1);
    ctx->home_status.network_name[sizeof(ctx->home_status.network_name) - 1] = '\0';
    rt_snprintf(ctx->home_status.control_url,
                sizeof(ctx->home_status.control_url),
                "http://%s",
                ip);
    ctx->home_status.network_connected = connected;

    if (ctx->home_page != RT_NULL)
    {
        lv_teaching_home_update_status(ctx->home_page, &ctx->home_status);
    }
}

rt_bool_t lv_teaching_app_get_courseware_page(lv_obj_t *app, rt_int32_t *current_page, rt_int32_t *total_pages)
{
    teaching_app_ctx_t *ctx = teaching_app_get_ctx(app);

    if (ctx == RT_NULL || ctx->courseware_page == RT_NULL)
    {
        return RT_FALSE;
    }

    return lv_courseware_view_get_page(ctx->courseware_page, current_page, total_pages);
}
