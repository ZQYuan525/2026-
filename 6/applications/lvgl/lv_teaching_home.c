/*
 * Teaching projection system home page.
 */

#include "lv_teaching_home.h"
#include <rtthread.h>
#include <stdint.h>
#include <string.h>

#define HOME_HEADER_HEIGHT         108
#define HOME_SHORTCUT_HEIGHT       72
#define HOME_CONTENT_HEIGHT(h)     ((h) - HOME_HEADER_HEIGHT - HOME_SHORTCUT_HEIGHT)
#define HOME_POPUP_WIDTH           320
#define HOME_POPUP_HEIGHT          170
#define HOME_FEATURE_COUNT         4

typedef struct
{
    lv_teaching_feature_id_t id;
    const char *title;
    const char *subtitle;
    const char *symbol;
} home_feature_desc_t;

struct teaching_home_ctx;

typedef struct
{
    struct teaching_home_ctx *ctx;
    lv_teaching_feature_id_t feature;
} home_feature_btn_info_t;

typedef struct teaching_home_ctx
{
    lv_obj_t *root;
    lv_obj_t *recent_label;
    lv_obj_t *network_label;
    lv_obj_t *wifi_chip;
    lv_obj_t *ai_chip;
    lv_obj_t *brightness_chip;
    lv_obj_t *storage_chip;
    lv_obj_t *temp_chip;
    lv_obj_t *feature_cards[HOME_FEATURE_COUNT];
    lv_obj_t *feature_popup_backdrop;
    lv_obj_t *feature_popup;
    lv_obj_t *feature_popup_title;
    lv_obj_t *feature_popup_recent;
    lv_obj_t *feature_popup_primary_btn;
    lv_obj_t *feature_popup_secondary_btn;
    lv_teaching_home_status_t status;
    lv_teaching_feature_id_t selected_feature;
    lv_teaching_feature_id_t popup_feature;
    lv_teaching_home_action_cb_t action_cb;
    void *action_user_data;
    home_feature_btn_info_t feature_infos[HOME_FEATURE_COUNT];
} teaching_home_ctx_t;

static const home_feature_desc_t home_features[] =
{
    {LV_TEACHING_FEATURE_WHITEBOARD, "Whiteboard", "Free writing", LV_SYMBOL_EDIT},
    {LV_TEACHING_FEATURE_COURSEWARE, "Courseware", "Lesson files", LV_SYMBOL_FILE},
    {LV_TEACHING_FEATURE_SETTINGS, "Settings", "System config", LV_SYMBOL_SETTINGS},
    {LV_TEACHING_FEATURE_TIMER, "Timer", "Class timing", LV_SYMBOL_CHARGE}
};

void lv_teaching_home_default_status(lv_teaching_home_status_t *status)
{
    if (status == RT_NULL)
    {
        return;
    }

    memset(status, 0, sizeof(*status));
    rt_strncpy(status->recent_lesson, "Recent lesson: Grade 1 Math Review", sizeof(status->recent_lesson) - 1);
    rt_strncpy(status->network_name, "Campus-WiFi", sizeof(status->network_name) - 1);
    rt_strncpy(status->storage_text, LV_SYMBOL_SD_CARD " 64G / 128G", sizeof(status->storage_text) - 1);
    status->brightness_level = 4;
    status->temperature_c = 41;
    status->network_connected = RT_FALSE;
    status->ai_online = RT_TRUE;
}

static const home_feature_desc_t *teaching_home_get_feature_desc(lv_teaching_feature_id_t feature)
{
    rt_uint8_t i;

    for (i = 0; i < sizeof(home_features) / sizeof(home_features[0]); i++)
    {
        if (home_features[i].id == feature)
        {
            return &home_features[i];
        }
    }

    return RT_NULL;
}

static void teaching_home_emit_action(teaching_home_ctx_t *ctx,
                                      lv_teaching_home_action_t action,
                                      lv_teaching_feature_id_t feature)
{
    if (ctx->action_cb != RT_NULL)
    {
        ctx->action_cb(action, feature, ctx->action_user_data);
    }
}

static lv_obj_t *teaching_home_create_chip(lv_obj_t *parent,
                                           const char *text,
                                           lv_color_t bg,
                                           lv_color_t fg)
{
    lv_obj_t *chip = lv_obj_create(parent);
    lv_obj_t *label = lv_label_create(chip);

    lv_obj_clear_flag(chip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(chip, 14, 0);
    lv_obj_set_style_border_width(chip, 0, 0);
    lv_obj_set_style_bg_color(chip, bg, 0);
    lv_obj_set_style_pad_left(chip, 10, 0);
    lv_obj_set_style_pad_right(chip, 10, 0);
    lv_obj_set_style_pad_top(chip, 5, 0);
    lv_obj_set_style_pad_bottom(chip, 5, 0);

    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, fg, 0);
    lv_obj_center(label);

    return chip;
}

static lv_obj_t *teaching_home_create_action_button(lv_obj_t *parent, const char *text)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(btn);

    lv_obj_set_style_radius(btn, 18, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_label_set_text(label, text);
    lv_obj_center(label);

    return btn;
}

static void teaching_home_refresh_selection(teaching_home_ctx_t *ctx)
{
    rt_uint8_t i;

    for (i = 0; i < sizeof(home_features) / sizeof(home_features[0]); i++)
    {
        rt_bool_t selected = (home_features[i].id == ctx->selected_feature) ? RT_TRUE : RT_FALSE;

        lv_obj_set_style_bg_color(ctx->feature_cards[i],
                                  selected ? lv_color_hex(0xDBEAFE) : lv_color_white(),
                                  0);
        lv_obj_set_style_border_width(ctx->feature_cards[i], selected ? 3 : 1, 0);
        lv_obj_set_style_border_color(ctx->feature_cards[i],
                                      selected ? lv_color_hex(0x2563EB) : lv_color_hex(0xD9E2EC),
                                      0);
    }
}

static void teaching_home_refresh_status(teaching_home_ctx_t *ctx)
{
    lv_label_set_text(ctx->recent_label, ctx->status.recent_lesson);
    lv_label_set_text_fmt(ctx->network_label,
                          "%s | %s",
                          ctx->status.network_connected ? "WiFi Connected" : "WiFi Offline",
                          ctx->status.network_name);

    lv_obj_set_style_bg_color(ctx->wifi_chip,
                              ctx->status.network_connected ? lv_color_hex(0xDBEAFE) : lv_color_hex(0xE5E7EB),
                              0);
    lv_obj_set_style_text_color(lv_obj_get_child(ctx->wifi_chip, 0),
                                ctx->status.network_connected ? lv_color_hex(0x1D4ED8) : lv_color_hex(0x475569),
                                0);
    lv_label_set_text_fmt(lv_obj_get_child(ctx->wifi_chip, 0),
                          "%s %s",
                          LV_SYMBOL_WIFI,
                          ctx->status.network_connected ? "Online" : "Offline");

    lv_obj_set_style_bg_color(ctx->ai_chip,
                              ctx->status.ai_online ? lv_color_hex(0xDCFCE7) : lv_color_hex(0xFEE2E2),
                              0);
    lv_obj_set_style_text_color(lv_obj_get_child(ctx->ai_chip, 0),
                                ctx->status.ai_online ? lv_color_hex(0x166534) : lv_color_hex(0x991B1B),
                                0);
    lv_label_set_text_fmt(lv_obj_get_child(ctx->ai_chip, 0),
                          "AI %s",
                          ctx->status.ai_online ? "Online" : "Offline");

    lv_label_set_text_fmt(lv_obj_get_child(ctx->brightness_chip, 0),
                          "%s B%d",
                          LV_SYMBOL_EYE_OPEN,
                          (int)ctx->status.brightness_level);

    lv_label_set_text(lv_obj_get_child(ctx->storage_chip, 0), ctx->status.storage_text);

    lv_label_set_text_fmt(lv_obj_get_child(ctx->temp_chip, 0),
                          "%s %dC",
                          LV_SYMBOL_WARNING,
                          (int)ctx->status.temperature_c);
}

static void teaching_home_hide_popup(teaching_home_ctx_t *ctx)
{
    lv_obj_add_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ctx->feature_popup, LV_OBJ_FLAG_HIDDEN);
}

static void teaching_home_show_popup(teaching_home_ctx_t *ctx, lv_teaching_feature_id_t feature)
{
    const home_feature_desc_t *desc = teaching_home_get_feature_desc(feature);

    if (desc == RT_NULL)
    {
        return;
    }

    ctx->popup_feature = feature;
    lv_label_set_text(ctx->feature_popup_title, desc->title);
    lv_label_set_text_fmt(ctx->feature_popup_recent,
                          "Recent use:\n%s",
                          ctx->status.recent_lesson);

    lv_obj_clear_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ctx->feature_popup, LV_OBJ_FLAG_HIDDEN);
}

static void teaching_home_card_event_cb(lv_event_t *e)
{
    home_feature_btn_info_t *info = (home_feature_btn_info_t *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);

    if (info == RT_NULL || info->ctx == RT_NULL)
    {
        return;
    }

    info->ctx->selected_feature = info->feature;
    teaching_home_refresh_selection(info->ctx);

    if (code == LV_EVENT_CLICKED)
    {
        teaching_home_emit_action(info->ctx, LV_TEACHING_HOME_ACTION_OPEN, info->feature);
    }
    else if (code == LV_EVENT_LONG_PRESSED)
    {
        teaching_home_show_popup(info->ctx, info->feature);
    }
}

static void teaching_home_shortcut_event_cb(lv_event_t *e)
{
    lv_teaching_home_action_t action = (lv_teaching_home_action_t)(uintptr_t)lv_event_get_user_data(e);
    teaching_home_ctx_t *ctx = (teaching_home_ctx_t *)lv_obj_get_user_data(lv_event_get_current_target(e));

    if (ctx != RT_NULL && lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        teaching_home_emit_action(ctx, action, LV_TEACHING_FEATURE_NONE);
    }
}

static void teaching_home_popup_action_event_cb(lv_event_t *e)
{
    teaching_home_ctx_t *ctx = (teaching_home_ctx_t *)lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    if (target == ctx->feature_popup_primary_btn)
    {
        teaching_home_emit_action(ctx, LV_TEACHING_HOME_ACTION_OPEN_RECENT, ctx->popup_feature);
    }
    else if (target == ctx->feature_popup_secondary_btn)
    {
        teaching_home_emit_action(ctx, LV_TEACHING_HOME_ACTION_QUICK_START, ctx->popup_feature);
    }

    teaching_home_hide_popup(ctx);
}

static void teaching_home_popup_backdrop_event_cb(lv_event_t *e)
{
    teaching_home_ctx_t *ctx = (teaching_home_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL)
    {
        teaching_home_hide_popup(ctx);
    }
}

static void teaching_home_delete_event_cb(lv_event_t *e)
{
    teaching_home_ctx_t *ctx = (teaching_home_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL)
    {
        rt_free(ctx);
    }
}

lv_obj_t *lv_teaching_home_create(lv_obj_t *parent,
                                  lv_coord_t width,
                                  lv_coord_t height,
                                  const lv_teaching_home_status_t *status,
                                  lv_teaching_home_action_cb_t action_cb,
                                  void *user_data)
{
    teaching_home_ctx_t *ctx;
    lv_obj_t *header;
    lv_obj_t *title;
    lv_obj_t *status_row;
    lv_obj_t *content;
    lv_obj_t *card;
    lv_obj_t *label;
    lv_obj_t *subtitle;
    lv_obj_t *shortcut_bar;
    lv_obj_t *shortcut_buttons[3];
    rt_uint8_t i;

    if (parent == RT_NULL)
    {
        return RT_NULL;
    }

    ctx = (teaching_home_ctx_t *)rt_malloc(sizeof(*ctx));
    if (ctx == RT_NULL)
    {
        return RT_NULL;
    }
    memset(ctx, 0, sizeof(*ctx));

    if (status != RT_NULL)
    {
        memcpy(&ctx->status, status, sizeof(ctx->status));
    }
    else
    {
        lv_teaching_home_default_status(&ctx->status);
    }

    ctx->selected_feature = LV_TEACHING_FEATURE_WHITEBOARD;
    ctx->popup_feature = LV_TEACHING_FEATURE_NONE;
    ctx->action_cb = action_cb;
    ctx->action_user_data = user_data;

    ctx->root = lv_obj_create(parent);
    lv_obj_set_size(ctx->root, width, height);
    lv_obj_clear_flag(ctx->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->root, 0, 0);
    lv_obj_set_style_border_width(ctx->root, 0, 0);
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xEDF2F7), 0);
    lv_obj_set_style_pad_all(ctx->root, 0, 0);
    lv_obj_set_user_data(ctx->root, ctx);
    lv_obj_add_event_cb(ctx->root, teaching_home_delete_event_cb, LV_EVENT_DELETE, ctx);

    header = lv_obj_create(ctx->root);
    lv_obj_set_size(header, width, HOME_HEADER_HEIGHT);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x102A43), 0);
    lv_obj_set_style_pad_left(header, 18, 0);
    lv_obj_set_style_pad_right(header, 18, 0);
    lv_obj_set_style_pad_top(header, 12, 0);
    lv_obj_set_style_pad_bottom(header, 10, 0);

    title = lv_label_create(header);
    lv_label_set_text(title, "Teaching Projection System");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 0, 0);

    ctx->recent_label = lv_label_create(header);
    lv_obj_set_style_text_color(ctx->recent_label, lv_color_hex(0xD9E2EC), 0);
    lv_obj_align(ctx->recent_label, LV_ALIGN_TOP_LEFT, 0, 28);

    ctx->network_label = lv_label_create(header);
    lv_obj_set_style_text_color(ctx->network_label, lv_color_hex(0x9FB3C8), 0);
    lv_obj_align(ctx->network_label, LV_ALIGN_TOP_LEFT, 0, 52);

    status_row = lv_obj_create(header);
    lv_obj_set_size(status_row, 520, 34);
    lv_obj_align(status_row, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    lv_obj_clear_flag(status_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(status_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(status_row, 0, 0);
    lv_obj_set_style_pad_all(status_row, 0, 0);
    lv_obj_set_flex_flow(status_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status_row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(status_row, 8, 0);

    ctx->wifi_chip = teaching_home_create_chip(status_row, LV_SYMBOL_WIFI " Online", lv_color_hex(0xDBEAFE), lv_color_hex(0x1D4ED8));
    ctx->ai_chip = teaching_home_create_chip(status_row, "AI Online", lv_color_hex(0xDCFCE7), lv_color_hex(0x166534));
    ctx->brightness_chip = teaching_home_create_chip(status_row, "B4", lv_color_hex(0xE0F2FE), lv_color_hex(0x0C4A6E));
    ctx->storage_chip = teaching_home_create_chip(status_row, "Storage", lv_color_hex(0xF3E8FF), lv_color_hex(0x6B21A8));
    ctx->temp_chip = teaching_home_create_chip(status_row, "41C", lv_color_hex(0xFEF3C7), lv_color_hex(0x92400E));

    content = lv_obj_create(ctx->root);
    lv_obj_set_size(content, width, HOME_CONTENT_HEIGHT(height));
    lv_obj_set_pos(content, 0, HOME_HEADER_HEIGHT);
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 12, 0);

    lv_obj_set_style_pad_left(content, 32, 0);
    lv_obj_set_style_pad_right(content, 32, 0);
    lv_obj_set_style_pad_top(content, 20, 0);
    lv_obj_set_style_pad_bottom(content, 20, 0);
    lv_obj_set_style_pad_row(content, 16, 0);
    lv_obj_set_style_pad_column(content, 16, 0);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(content, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    for (i = 0; i < sizeof(home_features) / sizeof(home_features[0]); i++)
    {
        card = lv_btn_create(content);
        ctx->feature_cards[i] = card;
        ctx->feature_infos[i].ctx = ctx;
        ctx->feature_infos[i].feature = home_features[i].id;

        lv_obj_set_size(card, 340, 112);
        lv_obj_set_style_radius(card, 22, 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_border_color(card, lv_color_hex(0xD9E2EC), 0);
        lv_obj_set_style_bg_color(card, lv_color_white(), 0);
        lv_obj_set_style_shadow_width(card, 12, 0);
        lv_obj_set_style_shadow_opa(card, LV_OPA_10, 0);

        label = lv_label_create(card);
        lv_label_set_text_fmt(label, "%s %s", home_features[i].symbol, home_features[i].title);
        lv_obj_set_style_text_color(label, lv_color_hex(0x102A43), 0);
        lv_obj_align(label, LV_ALIGN_TOP_LEFT, 16, 16);

        subtitle = lv_label_create(card);
        lv_label_set_text(subtitle, home_features[i].subtitle);
        lv_obj_set_style_text_color(subtitle, lv_color_hex(0x486581), 0);
        lv_obj_align(subtitle, LV_ALIGN_TOP_LEFT, 16, 48);

        lv_obj_add_event_cb(card, teaching_home_card_event_cb, LV_EVENT_CLICKED, &ctx->feature_infos[i]);
        lv_obj_add_event_cb(card, teaching_home_card_event_cb, LV_EVENT_LONG_PRESSED, &ctx->feature_infos[i]);
    }

    shortcut_bar = lv_obj_create(ctx->root);
    lv_obj_set_size(shortcut_bar, width, HOME_SHORTCUT_HEIGHT);
    lv_obj_align(shortcut_bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(shortcut_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(shortcut_bar, 0, 0);
    lv_obj_set_style_border_width(shortcut_bar, 0, 0);
    lv_obj_set_style_bg_color(shortcut_bar, lv_color_hex(0xBCCCDC), 0);
    lv_obj_set_style_pad_left(shortcut_bar, 20, 0);
    lv_obj_set_style_pad_right(shortcut_bar, 20, 0);
    lv_obj_set_style_pad_top(shortcut_bar, 12, 0);
    lv_obj_set_style_pad_bottom(shortcut_bar, 12, 0);
    lv_obj_set_flex_flow(shortcut_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(shortcut_bar, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    shortcut_buttons[0] = teaching_home_create_action_button(shortcut_bar, LV_SYMBOL_HOME " Home");
    shortcut_buttons[1] = teaching_home_create_action_button(shortcut_bar, LV_SYMBOL_WARNING " Help");
    shortcut_buttons[2] = teaching_home_create_action_button(shortcut_bar, LV_SYMBOL_POWER " Sleep");

    for (i = 0; i < 3; i++)
    {
        lv_obj_set_user_data(shortcut_buttons[i], ctx);
    }

    lv_obj_add_event_cb(shortcut_buttons[0], teaching_home_shortcut_event_cb, LV_EVENT_CLICKED, (void *)LV_TEACHING_HOME_ACTION_SHORTCUT_HOME);
    lv_obj_add_event_cb(shortcut_buttons[1], teaching_home_shortcut_event_cb, LV_EVENT_CLICKED, (void *)LV_TEACHING_HOME_ACTION_SHORTCUT_HELP);
    lv_obj_add_event_cb(shortcut_buttons[2], teaching_home_shortcut_event_cb, LV_EVENT_CLICKED, (void *)LV_TEACHING_HOME_ACTION_SHORTCUT_SLEEP);

    ctx->feature_popup_backdrop = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->feature_popup_backdrop, width, height);
    lv_obj_align(ctx->feature_popup_backdrop, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(ctx->feature_popup_backdrop, 0, 0);
    lv_obj_set_style_border_width(ctx->feature_popup_backdrop, 0, 0);
    lv_obj_set_style_bg_color(ctx->feature_popup_backdrop, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(ctx->feature_popup_backdrop, LV_OPA_20, 0);
    lv_obj_add_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(ctx->feature_popup_backdrop, teaching_home_popup_backdrop_event_cb, LV_EVENT_CLICKED, ctx);

    ctx->feature_popup = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->feature_popup, HOME_POPUP_WIDTH, HOME_POPUP_HEIGHT);
    lv_obj_align(ctx->feature_popup, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(ctx->feature_popup, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx->feature_popup, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(ctx->feature_popup, 18, 0);
    lv_obj_set_style_border_width(ctx->feature_popup, 0, 0);
    lv_obj_set_style_bg_color(ctx->feature_popup, lv_color_hex(0xF8FAFC), 0);
    lv_obj_add_flag(ctx->feature_popup, LV_OBJ_FLAG_HIDDEN);

    ctx->feature_popup_title = lv_label_create(ctx->feature_popup);
    lv_obj_set_style_text_color(ctx->feature_popup_title, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->feature_popup_title, LV_ALIGN_TOP_LEFT, 12, 12);

    ctx->feature_popup_recent = lv_label_create(ctx->feature_popup);
    lv_obj_set_style_text_color(ctx->feature_popup_recent, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->feature_popup_recent, LV_ALIGN_TOP_LEFT, 12, 44);

    ctx->feature_popup_primary_btn = teaching_home_create_action_button(ctx->feature_popup, "Open Recent");
    lv_obj_set_size(ctx->feature_popup_primary_btn, 132, 42);
    lv_obj_align(ctx->feature_popup_primary_btn, LV_ALIGN_BOTTOM_LEFT, 16, -14);
    lv_obj_add_event_cb(ctx->feature_popup_primary_btn, teaching_home_popup_action_event_cb, LV_EVENT_CLICKED, ctx);

    ctx->feature_popup_secondary_btn = teaching_home_create_action_button(ctx->feature_popup, "Quick Start");
    lv_obj_set_size(ctx->feature_popup_secondary_btn, 132, 42);
    lv_obj_align(ctx->feature_popup_secondary_btn, LV_ALIGN_BOTTOM_RIGHT, -16, -14);
    lv_obj_add_event_cb(ctx->feature_popup_secondary_btn, teaching_home_popup_action_event_cb, LV_EVENT_CLICKED, ctx);

    teaching_home_refresh_status(ctx);
    teaching_home_refresh_selection(ctx);

    return ctx->root;
}

void lv_teaching_home_update_status(lv_obj_t *home, const lv_teaching_home_status_t *status)
{
    teaching_home_ctx_t *ctx;

    if (home == RT_NULL || status == RT_NULL)
    {
        return;
    }

    ctx = (teaching_home_ctx_t *)lv_obj_get_user_data(home);
    if (ctx == RT_NULL)
    {
        return;
    }

    memcpy(&ctx->status, status, sizeof(ctx->status));
    teaching_home_refresh_status(ctx);
}

void lv_teaching_home_set_selected_feature(lv_obj_t *home, lv_teaching_feature_id_t feature)
{
    teaching_home_ctx_t *ctx;
    const home_feature_desc_t *desc;

    if (home == RT_NULL)
    {
        return;
    }

    ctx = (teaching_home_ctx_t *)lv_obj_get_user_data(home);
    if (ctx == RT_NULL)
    {
        return;
    }

    desc = teaching_home_get_feature_desc(feature);
    if (desc == RT_NULL)
    {
        return;
    }

    ctx->selected_feature = feature;
    teaching_home_refresh_selection(ctx);
}
