/*
 * Teaching projection system home page.
 */

#include "lv_teaching_home.h"
#include "ui_language.h"
#include <rtthread.h>
#include <stdint.h>
#include <string.h>
#include <sys/statfs.h>

#define HOME_HEADER_HEIGHT         72
#define HOME_SHORTCUT_HEIGHT       76
#define HOME_CONTENT_HEIGHT(h)     ((h) - HOME_HEADER_HEIGHT - HOME_SHORTCUT_HEIGHT)
#define HOME_CENTER_WIDTH          600
#define HOME_POPUP_WIDTH           360
#define HOME_POPUP_HEIGHT          188
#define HOME_FEATURE_COUNT         5

typedef struct
{
    lv_teaching_feature_id_t id;
    const char *title;
    const char *subtitle;
    const char *symbol;
} home_feature_desc_t;

static ui_text_id_t teaching_home_feature_title_id(lv_teaching_feature_id_t feature)
{
    switch (feature)
    {
    case LV_TEACHING_FEATURE_WHITEBOARD:
        return UI_TEXT_WHITEBOARD;
    case LV_TEACHING_FEATURE_COURSEWARE:
        return UI_TEXT_COURSEWARE;
    case LV_TEACHING_FEATURE_SETTINGS:
        return UI_TEXT_SETTINGS;
    case LV_TEACHING_FEATURE_TIMER:
        return UI_TEXT_TIMER;
    case LV_TEACHING_FEATURE_QUIZ:
        return UI_TEXT_QUIZ;
    default:
        return UI_TEXT_WHITEBOARD;
    }
}

static ui_text_id_t teaching_home_feature_subtitle_id(lv_teaching_feature_id_t feature)
{
    switch (feature)
    {
    case LV_TEACHING_FEATURE_WHITEBOARD:
        return UI_TEXT_WHITEBOARD_SUBTITLE;
    case LV_TEACHING_FEATURE_COURSEWARE:
        return UI_TEXT_COURSEWARE_SUBTITLE;
    case LV_TEACHING_FEATURE_SETTINGS:
        return UI_TEXT_SETTINGS_SUBTITLE;
    case LV_TEACHING_FEATURE_TIMER:
        return UI_TEXT_TIMER_SUBTITLE;
    case LV_TEACHING_FEATURE_QUIZ:
        return UI_TEXT_ANSWER_TIME;
    default:
        return UI_TEXT_WHITEBOARD_SUBTITLE;
    }
}

struct teaching_home_ctx;

typedef struct teaching_home_ctx
{
    lv_obj_t *root;
    lv_obj_t *network_label;
    lv_obj_t *wifi_chip;
    lv_obj_t *storage_chip;
    lv_timer_t *storage_timer;
    lv_obj_t *main_card;
    lv_obj_t *main_symbol_label;
    lv_obj_t *main_title_label;
    lv_obj_t *main_subtitle_label;
    lv_obj_t *page_indicator_label;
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
} teaching_home_ctx_t;

static const home_feature_desc_t home_features[] =
{
    {LV_TEACHING_FEATURE_WHITEBOARD, "Whiteboard", "Free writing", LV_SYMBOL_EDIT},
    {LV_TEACHING_FEATURE_COURSEWARE, "Courseware", "Lesson files", LV_SYMBOL_FILE},
    {LV_TEACHING_FEATURE_TIMER, "Timer", "Class timing", LV_SYMBOL_CHARGE},
    {LV_TEACHING_FEATURE_QUIZ, "Quiz", "Class answers", LV_SYMBOL_LIST},
    {LV_TEACHING_FEATURE_SETTINGS, "Settings", "System config", LV_SYMBOL_SETTINGS}
};

void lv_teaching_home_default_status(lv_teaching_home_status_t *status)
{
    if (status == RT_NULL)
    {
        return;
    }

    memset(status, 0, sizeof(*status));
    rt_strncpy(status->recent_lesson,
               "最近课程：一年级数学复习",
               sizeof(status->recent_lesson) - 1);
    rt_strncpy(status->network_name, "TeachProjector", sizeof(status->network_name) - 1);
    rt_strncpy(status->control_url, "http://192.168.4.1", sizeof(status->control_url) - 1);
    rt_strncpy(status->control_net_mode, "AP", sizeof(status->control_net_mode) - 1);
    status->brightness_level = 4;
    status->network_connected = RT_FALSE;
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

static rt_uint8_t teaching_home_get_feature_index(lv_teaching_feature_id_t feature)
{
    rt_uint8_t i;

    for (i = 0; i < HOME_FEATURE_COUNT; i++)
    {
        if (home_features[i].id == feature)
        {
            return i;
        }
    }

    return 0;
}

static lv_teaching_feature_id_t teaching_home_get_feature_by_index(rt_uint8_t index)
{
    if (index >= HOME_FEATURE_COUNT)
    {
        return home_features[0].id;
    }

    return home_features[index].id;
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
    lv_obj_set_style_radius(chip, 12, 0);
    lv_obj_set_style_border_width(chip, 0, 0);
    lv_obj_set_style_bg_color(chip, bg, 0);
    lv_obj_set_style_pad_left(chip, 10, 0);
    lv_obj_set_style_pad_right(chip, 10, 0);
    lv_obj_set_style_pad_top(chip, 5, 0);
    lv_obj_set_style_pad_bottom(chip, 5, 0);

    lv_label_set_text(label, text);
    ui_language_apply_font(label);
    lv_obj_set_style_text_color(label, fg, 0);
    lv_obj_center(label);

    return chip;
}

static void teaching_home_format_storage_size(char *buf, rt_size_t buf_size, const struct statfs *fs)
{
    uint64_t total_bytes;
    uint32_t total_tenths_gb;

    if (buf == RT_NULL || buf_size == 0 || fs == RT_NULL)
    {
        return;
    }

    total_bytes = (uint64_t)fs->f_bsize * (uint64_t)fs->f_blocks;
    total_tenths_gb = (uint32_t)((total_bytes * 10ULL + (512ULL * 1024ULL * 1024ULL)) /
                                 (1024ULL * 1024ULL * 1024ULL));

    if (total_tenths_gb >= 10)
    {
        rt_snprintf(buf, buf_size, "%lu.%luGB",
                    (unsigned long)(total_tenths_gb / 10U),
                    (unsigned long)(total_tenths_gb % 10U));
    }
    else
    {
        rt_snprintf(buf, buf_size, "%luMB",
                    (unsigned long)((total_bytes + (512ULL * 1024ULL)) / (1024ULL * 1024ULL)));
    }
}

static void teaching_home_refresh_storage(teaching_home_ctx_t *ctx)
{
    struct statfs fs;
    char size_text[16];
    lv_obj_t *label;

    if (ctx == RT_NULL || ctx->storage_chip == RT_NULL)
    {
        return;
    }

    label = lv_obj_get_child(ctx->storage_chip, 0);
    if (label == RT_NULL)
    {
        return;
    }

    if (statfs("/sdcard", &fs) == 0 && fs.f_bsize > 0 && fs.f_blocks > 0)
    {
        teaching_home_format_storage_size(size_text, sizeof(size_text), &fs);
        lv_obj_set_style_bg_color(ctx->storage_chip, lv_color_hex(0xF3E8FF), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0x6B21A8), 0);
        lv_label_set_text_fmt(label, "%s %s", LV_SYMBOL_SD_CARD, size_text);
    }
    else
    {
        lv_obj_set_style_bg_color(ctx->storage_chip, lv_color_hex(0xE5E7EB), 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0x475569), 0);
        lv_label_set_text_fmt(label, "%s 未插入", LV_SYMBOL_CLOSE);
    }
}

static void teaching_home_storage_timer_cb(lv_timer_t *timer)
{
    teaching_home_refresh_storage((teaching_home_ctx_t *)timer->user_data);
}

static lv_obj_t *teaching_home_create_action_button(lv_obj_t *parent, const char *text)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(btn);

    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x93C5FD), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x60A5FA), LV_STATE_PRESSED);
    lv_label_set_text(label, text);
    ui_language_apply_font(label);
    lv_obj_set_style_text_color(label, lv_color_hex(0x0F172A), 0);
    lv_obj_center(label);

    return btn;
}

static void teaching_home_refresh_selection(teaching_home_ctx_t *ctx)
{
    const home_feature_desc_t *desc;
    rt_uint8_t index;

    if (ctx == RT_NULL || ctx->main_card == RT_NULL)
    {
        return;
    }

    desc = teaching_home_get_feature_desc(ctx->selected_feature);
    if (desc == RT_NULL)
    {
        return;
    }

    lv_label_set_text(ctx->main_symbol_label, desc->symbol);
    lv_label_set_text(ctx->main_title_label, ui_text(teaching_home_feature_title_id(desc->id)));
    lv_label_set_text(ctx->main_subtitle_label, ui_text(teaching_home_feature_subtitle_id(desc->id)));

    index = teaching_home_get_feature_index(desc->id);
    lv_label_set_text_fmt(ctx->page_indicator_label,
                          "%u / %u",
                          (unsigned int)(index + 1U),
                          (unsigned int)HOME_FEATURE_COUNT);

    lv_obj_set_style_bg_color(ctx->main_card, lv_color_white(), 0);
    lv_obj_set_style_border_width(ctx->main_card, 2, 0);
    lv_obj_set_style_border_color(ctx->main_card, lv_color_hex(0x2563EB), 0);
}

static void teaching_home_select_adjacent_feature(teaching_home_ctx_t *ctx, rt_int8_t delta)
{
    rt_int16_t index;

    if (ctx == RT_NULL)
    {
        return;
    }

    index = (rt_int16_t)teaching_home_get_feature_index(ctx->selected_feature);
    index += delta;

    if (index < 0)
    {
        index = HOME_FEATURE_COUNT - 1;
    }
    else if (index >= HOME_FEATURE_COUNT)
    {
        index = 0;
    }

    ctx->selected_feature = teaching_home_get_feature_by_index((rt_uint8_t)index);
    teaching_home_refresh_selection(ctx);
}

static void teaching_home_refresh_status(teaching_home_ctx_t *ctx)
{
    lv_label_set_text_fmt(ctx->network_label,
                          "%s | %s",
                          ctx->status.network_connected ? ui_text(UI_TEXT_WIFI_CONNECTED) : ui_text(UI_TEXT_WIFI_OFFLINE),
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
                          ctx->status.network_connected ? ui_text(UI_TEXT_ONLINE) : ui_text(UI_TEXT_OFFLINE));

    teaching_home_refresh_storage(ctx);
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
    lv_label_set_text(ctx->feature_popup_title, ui_text(teaching_home_feature_title_id(feature)));
    lv_label_set_text_fmt(ctx->feature_popup_recent,
                          "%s\n%s",
                          ui_text(UI_TEXT_RECENT_USE),
                          ctx->status.recent_lesson);

    lv_obj_clear_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ctx->feature_popup, LV_OBJ_FLAG_HIDDEN);
}

static void teaching_home_main_card_event_cb(lv_event_t *e)
{
    teaching_home_ctx_t *ctx = (teaching_home_ctx_t *)lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);

    if (ctx == RT_NULL)
    {
        return;
    }

    if (code == LV_EVENT_CLICKED)
    {
        teaching_home_emit_action(ctx, LV_TEACHING_HOME_ACTION_OPEN, ctx->selected_feature);
    }
    else if (code == LV_EVENT_LONG_PRESSED)
    {
        teaching_home_show_popup(ctx, ctx->selected_feature);
    }
    else if (code == LV_EVENT_GESTURE)
    {
        lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());

        if (dir == LV_DIR_LEFT)
        {
            teaching_home_select_adjacent_feature(ctx, 1);
        }
        else if (dir == LV_DIR_RIGHT)
        {
            teaching_home_select_adjacent_feature(ctx, -1);
        }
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
        if (ctx->storage_timer != RT_NULL)
        {
            lv_timer_del(ctx->storage_timer);
            ctx->storage_timer = RT_NULL;
        }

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
    lv_obj_t *center_hint;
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
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(ctx->root, 0, 0);
    lv_obj_set_user_data(ctx->root, ctx);
    lv_obj_add_event_cb(ctx->root, teaching_home_delete_event_cb, LV_EVENT_DELETE, ctx);

    header = lv_obj_create(ctx->root);
    lv_obj_set_size(header, HOME_CENTER_WIDTH, HOME_HEADER_HEIGHT);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0xDBEAFE), 0);
    lv_obj_set_style_pad_left(header, 28, 0);
    lv_obj_set_style_pad_right(header, 28, 0);
    lv_obj_set_style_pad_top(header, 10, 0);
    lv_obj_set_style_pad_bottom(header, 8, 0);

    title = lv_label_create(header);
    ui_language_apply_font(title);
    lv_label_set_text(title, ui_text(UI_TEXT_HOME_TITLE));
    lv_obj_set_style_text_color(title, lv_color_hex(0x0F172A), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 0, 0);

    ctx->network_label = lv_label_create(header);
    ui_language_apply_font(ctx->network_label);
    lv_obj_set_style_text_color(ctx->network_label, lv_color_hex(0x334155), 0);
    lv_obj_align(ctx->network_label, LV_ALIGN_TOP_LEFT, 0, 34);

    status_row = lv_obj_create(header);
    lv_obj_set_size(status_row, 296, 34);
    lv_obj_align(status_row, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_clear_flag(status_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(status_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(status_row, 0, 0);
    lv_obj_set_style_pad_all(status_row, 0, 0);
    lv_obj_set_flex_flow(status_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status_row, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(status_row, 8, 0);

    ctx->wifi_chip = teaching_home_create_chip(status_row, LV_SYMBOL_WIFI " Online", lv_color_hex(0xDBEAFE), lv_color_hex(0x1D4ED8));
    ctx->storage_chip = teaching_home_create_chip(status_row, LV_SYMBOL_SD_CARD " --", lv_color_hex(0xE5E7EB), lv_color_hex(0x475569));
    ctx->storage_timer = lv_timer_create(teaching_home_storage_timer_cb, 1000, ctx);

    content = lv_obj_create(ctx->root);
    lv_obj_set_size(content, width, HOME_CONTENT_HEIGHT(height));
    lv_obj_set_pos(content, 0, HOME_HEADER_HEIGHT);
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 0, 0);

    ctx->main_card = lv_btn_create(content);
    lv_obj_set_size(ctx->main_card, 540, 240);
    lv_obj_align(ctx->main_card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(ctx->main_card, 8, 0);
    lv_obj_set_style_border_width(ctx->main_card, 2, 0);
    lv_obj_set_style_border_color(ctx->main_card, lv_color_hex(0x2563EB), 0);
    lv_obj_set_style_bg_color(ctx->main_card, lv_color_white(), 0);
    lv_obj_set_style_bg_color(ctx->main_card, lv_color_hex(0xEFF6FF), LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(ctx->main_card, 12, 0);
    lv_obj_set_style_shadow_opa(ctx->main_card, LV_OPA_10, 0);
    lv_obj_add_event_cb(ctx->main_card, teaching_home_main_card_event_cb, LV_EVENT_CLICKED, ctx);
    lv_obj_add_event_cb(ctx->main_card, teaching_home_main_card_event_cb, LV_EVENT_LONG_PRESSED, ctx);
    lv_obj_add_event_cb(ctx->main_card, teaching_home_main_card_event_cb, LV_EVENT_GESTURE, ctx);

    ctx->main_symbol_label = lv_label_create(ctx->main_card);
    ui_language_apply_font(ctx->main_symbol_label);
    lv_obj_set_style_text_color(ctx->main_symbol_label, lv_color_hex(0x2563EB), 0);
    lv_obj_align(ctx->main_symbol_label, LV_ALIGN_TOP_MID, 0, 24);

    ctx->main_title_label = lv_label_create(ctx->main_card);
    ui_language_apply_font(ctx->main_title_label);
    lv_obj_set_style_text_color(ctx->main_title_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->main_title_label, LV_ALIGN_CENTER, 0, -20);

    ctx->main_subtitle_label = lv_label_create(ctx->main_card);
    ui_language_apply_font(ctx->main_subtitle_label);
    lv_obj_set_style_text_color(ctx->main_subtitle_label, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->main_subtitle_label, LV_ALIGN_CENTER, 0, 24);

    ctx->page_indicator_label = lv_label_create(ctx->main_card);
    ui_language_apply_font(ctx->page_indicator_label);
    lv_obj_set_style_text_color(ctx->page_indicator_label, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->page_indicator_label, LV_ALIGN_BOTTOM_MID, 0, -22);

    center_hint = lv_label_create(content);
    ui_language_apply_font(center_hint);
    lv_label_set_text(center_hint, "<  左右切页  >");
    lv_obj_set_style_text_color(center_hint, lv_color_hex(0x627D98), 0);
    lv_obj_align_to(center_hint, ctx->main_card, LV_ALIGN_OUT_BOTTOM_MID, 0, 12);

    shortcut_bar = lv_obj_create(ctx->root);
    lv_obj_set_size(shortcut_bar, HOME_CENTER_WIDTH, HOME_SHORTCUT_HEIGHT);
    lv_obj_align(shortcut_bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(shortcut_bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(shortcut_bar, 0, 0);
    lv_obj_set_style_border_width(shortcut_bar, 0, 0);
    lv_obj_set_style_bg_color(shortcut_bar, lv_color_hex(0xEFF6FF), 0);
    lv_obj_set_style_pad_left(shortcut_bar, 20, 0);
    lv_obj_set_style_pad_right(shortcut_bar, 20, 0);
    lv_obj_set_style_pad_top(shortcut_bar, 14, 0);
    lv_obj_set_style_pad_bottom(shortcut_bar, 14, 0);
    lv_obj_set_flex_flow(shortcut_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(shortcut_bar, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    shortcut_buttons[0] = teaching_home_create_action_button(shortcut_bar, LV_SYMBOL_WIFI " 二维码");
    shortcut_buttons[1] = teaching_home_create_action_button(shortcut_bar, LV_SYMBOL_WARNING " 帮助");
    shortcut_buttons[2] = teaching_home_create_action_button(shortcut_bar, LV_SYMBOL_POWER " 休眠");

    for (i = 0; i < 3; i++)
    {
        lv_obj_set_user_data(shortcut_buttons[i], ctx);
    }

    lv_obj_set_size(shortcut_buttons[0], 212, 48);
    lv_obj_add_flag(shortcut_buttons[1], LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(shortcut_buttons[2], LV_OBJ_FLAG_HIDDEN);

    lv_obj_add_event_cb(shortcut_buttons[0], teaching_home_shortcut_event_cb, LV_EVENT_CLICKED, (void *)LV_TEACHING_HOME_ACTION_SHORTCUT_QRCODE);
    lv_obj_add_event_cb(shortcut_buttons[1], teaching_home_shortcut_event_cb, LV_EVENT_CLICKED, (void *)LV_TEACHING_HOME_ACTION_SHORTCUT_HELP);
    lv_obj_add_event_cb(shortcut_buttons[2], teaching_home_shortcut_event_cb, LV_EVENT_CLICKED, (void *)LV_TEACHING_HOME_ACTION_SHORTCUT_SLEEP);

    ctx->feature_popup_backdrop = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->feature_popup_backdrop, HOME_CENTER_WIDTH, height);
    lv_obj_align(ctx->feature_popup_backdrop, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(ctx->feature_popup_backdrop, 0, 0);
    lv_obj_set_style_border_width(ctx->feature_popup_backdrop, 0, 0);
    lv_obj_set_style_bg_color(ctx->feature_popup_backdrop, lv_color_hex(0xDBEAFE), 0);
    lv_obj_set_style_bg_opa(ctx->feature_popup_backdrop, LV_OPA_70, 0);
    lv_obj_add_flag(ctx->feature_popup_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(ctx->feature_popup_backdrop, teaching_home_popup_backdrop_event_cb, LV_EVENT_CLICKED, ctx);

    ctx->feature_popup = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->feature_popup, HOME_POPUP_WIDTH, HOME_POPUP_HEIGHT);
    lv_obj_align(ctx->feature_popup, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(ctx->feature_popup, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(ctx->feature_popup, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(ctx->feature_popup, 8, 0);
    lv_obj_set_style_border_width(ctx->feature_popup, 0, 0);
    lv_obj_set_style_bg_color(ctx->feature_popup, lv_color_white(), 0);
    lv_obj_add_flag(ctx->feature_popup, LV_OBJ_FLAG_HIDDEN);

    ctx->feature_popup_title = lv_label_create(ctx->feature_popup);
    ui_language_apply_font(ctx->feature_popup_title);
    lv_obj_set_style_text_color(ctx->feature_popup_title, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->feature_popup_title, LV_ALIGN_TOP_LEFT, 18, 16);

    ctx->feature_popup_recent = lv_label_create(ctx->feature_popup);
    ui_language_apply_font(ctx->feature_popup_recent);
    lv_obj_set_style_text_color(ctx->feature_popup_recent, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->feature_popup_recent, LV_ALIGN_TOP_LEFT, 18, 52);

    ctx->feature_popup_primary_btn = teaching_home_create_action_button(ctx->feature_popup, ui_text(UI_TEXT_OPEN_RECENT));
    lv_obj_set_size(ctx->feature_popup_primary_btn, 132, 42);
    lv_obj_align(ctx->feature_popup_primary_btn, LV_ALIGN_BOTTOM_LEFT, 16, -14);
    lv_obj_add_event_cb(ctx->feature_popup_primary_btn, teaching_home_popup_action_event_cb, LV_EVENT_CLICKED, ctx);

    ctx->feature_popup_secondary_btn = teaching_home_create_action_button(ctx->feature_popup, ui_text(UI_TEXT_QUICK_START));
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
    lv_obj_invalidate(ctx->root);
}
