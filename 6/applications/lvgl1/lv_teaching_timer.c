/*
 * Teaching projection system class timer page.
 */

#include "lv_teaching_timer.h"
#include "ui_language.h"
#include <rtthread.h>
#include <stdint.h>
#include <string.h>

#define TEACHING_TIMER_MIN_SECONDS       10
#define TEACHING_TIMER_DEFAULT_SECONDS   30
#define TEACHING_TIMER_ADJUST_SECONDS    10
#define TEACHING_TIMER_ADJUST_MINUTE     60
#define TEACHING_TIMER_PRESET_COLUMNS    3
#define TEACHING_TIMER_CENTER_WIDTH      600

typedef enum
{
    TEACHING_TIMER_READY = 0,
    TEACHING_TIMER_RUNNING,
    TEACHING_TIMER_PAUSED,
    TEACHING_TIMER_FINISHED
} teaching_timer_state_t;

typedef struct
{
    ui_text_id_t label_id;
    ui_text_id_t scene_id;
    rt_int32_t seconds;
} teaching_timer_preset_t;

typedef struct
{
    lv_obj_t *root;
    lv_obj_t *time_label;
    lv_obj_t *time_shadow_label;
    lv_obj_t *status_label;
    lv_obj_t *scene_label;
    lv_obj_t *start_btn_label;
    lv_timer_t *tick_timer;
    rt_int32_t duration_sec;
    rt_int32_t remaining_sec;
    teaching_timer_state_t state;
    ui_text_id_t scene_id;
} teaching_timer_ctx_t;

static const teaching_timer_preset_t timer_presets[] =
{
    {UI_TEXT_TIMER_PRESET_30S, UI_TEXT_THINK_TIME, 30},
    {UI_TEXT_TIMER_PRESET_60S, UI_TEXT_ANSWER_TIME, 60},
    {UI_TEXT_TIMER_PRESET_3MIN, UI_TEXT_DISCUSSION, 180},
    {UI_TEXT_TIMER_PRESET_5MIN, UI_TEXT_PRACTICE, 300},
    {UI_TEXT_TIMER_PRESET_10MIN, UI_TEXT_QUIZ, 600},
    {UI_TEXT_TIMER_PRESET_45MIN, UI_TEXT_CLASS, 2700}
};

static const char *teaching_timer_state_text(teaching_timer_state_t state)
{
    switch (state)
    {
    case TEACHING_TIMER_RUNNING:
        return ui_text(UI_TEXT_RUNNING);
    case TEACHING_TIMER_PAUSED:
        return ui_text(UI_TEXT_PAUSED);
    case TEACHING_TIMER_FINISHED:
        return ui_text(UI_TEXT_FINISHED);
    case TEACHING_TIMER_READY:
    default:
        return ui_text(UI_TEXT_READY);
    }
}

static const char *teaching_timer_state_name(teaching_timer_state_t state)
{
    switch (state)
    {
    case TEACHING_TIMER_RUNNING:
        return "RUNNING";
    case TEACHING_TIMER_PAUSED:
        return "PAUSED";
    case TEACHING_TIMER_FINISHED:
        return "FINISHED";
    case TEACHING_TIMER_READY:
    default:
        return "READY";
    }
}

static void teaching_timer_refresh(teaching_timer_ctx_t *ctx)
{
    rt_int32_t minutes;
    rt_int32_t seconds;
    char time_text[8];

    if (ctx == RT_NULL)
    {
        return;
    }

    minutes = ctx->remaining_sec / 60;
    seconds = ctx->remaining_sec % 60;
    rt_snprintf(time_text, sizeof(time_text), "%02d:%02d", (int)minutes, (int)seconds);
    lv_label_set_text(ctx->time_label, time_text);
    lv_label_set_text(ctx->time_shadow_label, time_text);
    lv_obj_align(ctx->time_label, LV_ALIGN_CENTER, 0, -18);
    lv_obj_align_to(ctx->time_shadow_label, ctx->time_label, LV_ALIGN_OUT_BOTTOM_MID, 0, 18);
    lv_label_set_text(ctx->status_label, teaching_timer_state_text(ctx->state));
    lv_label_set_text(ctx->scene_label, ui_text(ctx->scene_id));
    lv_label_set_text(ctx->start_btn_label,
                      (ctx->state == TEACHING_TIMER_PAUSED) ? ui_text(UI_TEXT_RESUME) : ui_text(UI_TEXT_START));

    if (ctx->state == TEACHING_TIMER_FINISHED)
    {
        lv_obj_set_style_text_color(ctx->time_label, lv_color_hex(0xB91C1C), 0);
        lv_obj_set_style_text_color(ctx->time_shadow_label, lv_color_hex(0xB91C1C), 0);
    }
    else if (ctx->state == TEACHING_TIMER_RUNNING)
    {
        lv_obj_set_style_text_color(ctx->time_label, lv_color_hex(0x166534), 0);
        lv_obj_set_style_text_color(ctx->time_shadow_label, lv_color_hex(0x166534), 0);
    }
    else
    {
        lv_obj_set_style_text_color(ctx->time_label, lv_color_hex(0x102A43), 0);
        lv_obj_set_style_text_color(ctx->time_shadow_label, lv_color_hex(0x486581), 0);
    }

    lv_obj_invalidate(ctx->root);
}

static void teaching_timer_pause_tick(teaching_timer_ctx_t *ctx)
{
    if (ctx->tick_timer != RT_NULL)
    {
        lv_timer_pause(ctx->tick_timer);
    }
}

static void teaching_timer_resume_tick(teaching_timer_ctx_t *ctx)
{
    if (ctx->tick_timer != RT_NULL)
    {
        lv_timer_resume(ctx->tick_timer);
        lv_timer_reset(ctx->tick_timer);
    }
}

static void teaching_timer_start(teaching_timer_ctx_t *ctx)
{
    if (ctx == RT_NULL)
    {
        return;
    }

    if (ctx->remaining_sec <= 0)
    {
        ctx->remaining_sec = ctx->duration_sec;
    }

    ctx->state = TEACHING_TIMER_RUNNING;
    teaching_timer_resume_tick(ctx);
    teaching_timer_refresh(ctx);
}

static void teaching_timer_pause(teaching_timer_ctx_t *ctx)
{
    if (ctx == RT_NULL || ctx->state != TEACHING_TIMER_RUNNING)
    {
        return;
    }

    ctx->state = TEACHING_TIMER_PAUSED;
    teaching_timer_pause_tick(ctx);
    teaching_timer_refresh(ctx);
}

static void teaching_timer_reset(teaching_timer_ctx_t *ctx)
{
    if (ctx == RT_NULL)
    {
        return;
    }

    ctx->remaining_sec = ctx->duration_sec;
    ctx->state = TEACHING_TIMER_READY;
    teaching_timer_pause_tick(ctx);
    teaching_timer_refresh(ctx);
}

static void teaching_timer_set_duration(teaching_timer_ctx_t *ctx, rt_int32_t seconds, ui_text_id_t scene_id)
{
    if (ctx == RT_NULL)
    {
        return;
    }

    if (seconds < TEACHING_TIMER_MIN_SECONDS)
    {
        seconds = TEACHING_TIMER_MIN_SECONDS;
    }

    ctx->duration_sec = seconds;
    ctx->remaining_sec = seconds;
    ctx->scene_id = scene_id;
    ctx->state = TEACHING_TIMER_READY;
    teaching_timer_pause_tick(ctx);
    teaching_timer_refresh(ctx);
}

static void teaching_timer_adjust(teaching_timer_ctx_t *ctx, rt_int32_t delta)
{
    rt_int32_t old_duration;

    if (ctx == RT_NULL)
    {
        return;
    }

    old_duration = ctx->duration_sec;
    ctx->duration_sec += delta;
    if (ctx->duration_sec < TEACHING_TIMER_MIN_SECONDS)
    {
        ctx->duration_sec = TEACHING_TIMER_MIN_SECONDS;
    }

    if (ctx->state == TEACHING_TIMER_RUNNING)
    {
        ctx->remaining_sec += ctx->duration_sec - old_duration;
        if (ctx->remaining_sec < 0)
        {
            ctx->remaining_sec = 0;
        }

        if (ctx->remaining_sec == 0)
        {
            ctx->state = TEACHING_TIMER_FINISHED;
            teaching_timer_pause_tick(ctx);
        }
    }
    else
    {
        ctx->remaining_sec = ctx->duration_sec;
        if (ctx->state == TEACHING_TIMER_FINISHED)
        {
            ctx->state = TEACHING_TIMER_READY;
        }
    }

    teaching_timer_refresh(ctx);
}

static lv_obj_t *teaching_timer_create_button(lv_obj_t *parent,
                                              const char *text,
                                              lv_event_cb_t cb,
                                              void *user_data,
                                              lv_obj_t **label_out)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_t *label = lv_label_create(btn);

    lv_obj_set_size(btn, 112, 44);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x93C5FD), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x60A5FA), LV_STATE_PRESSED);
    lv_obj_set_style_pad_left(btn, 0, 0);
    lv_obj_set_style_pad_right(btn, 0, 0);
    lv_label_set_text(label, text);
    ui_language_apply_font(label);
    lv_obj_set_style_text_color(label, lv_color_hex(0x0F172A), 0);
    lv_obj_center(label);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user_data);

    if (label_out != RT_NULL)
    {
        *label_out = label;
    }

    return btn;
}

static void teaching_timer_start_event_cb(lv_event_t *e)
{
    teaching_timer_ctx_t *ctx = (teaching_timer_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    teaching_timer_start(ctx);
}

static void teaching_timer_pause_event_cb(lv_event_t *e)
{
    teaching_timer_ctx_t *ctx = (teaching_timer_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    teaching_timer_pause(ctx);
}

static void teaching_timer_reset_event_cb(lv_event_t *e)
{
    teaching_timer_ctx_t *ctx = (teaching_timer_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    teaching_timer_reset(ctx);
}

static void teaching_timer_adjust_event_cb(lv_event_t *e)
{
    teaching_timer_ctx_t *ctx = (teaching_timer_ctx_t *)lv_event_get_user_data(e);
    rt_int32_t delta = (rt_int32_t)(intptr_t)lv_obj_get_user_data(lv_event_get_current_target(e));

    if (ctx == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    teaching_timer_adjust(ctx, delta);
}

static void teaching_timer_preset_event_cb(lv_event_t *e)
{
    const teaching_timer_preset_t *preset = (const teaching_timer_preset_t *)lv_event_get_user_data(e);
    teaching_timer_ctx_t *ctx;

    if (preset == RT_NULL || lv_event_get_code(e) != LV_EVENT_CLICKED)
    {
        return;
    }

    ctx = (teaching_timer_ctx_t *)lv_obj_get_user_data(lv_obj_get_parent(lv_event_get_current_target(e)));
    if (ctx == RT_NULL)
    {
        return;
    }

    teaching_timer_set_duration(ctx, preset->seconds, preset->scene_id);
}

static void teaching_timer_tick_cb(lv_timer_t *timer)
{
    teaching_timer_ctx_t *ctx = (teaching_timer_ctx_t *)timer->user_data;

    if (ctx == RT_NULL || ctx->state != TEACHING_TIMER_RUNNING)
    {
        return;
    }

    if (ctx->remaining_sec > 0)
    {
        ctx->remaining_sec--;
    }

    if (ctx->remaining_sec <= 0)
    {
        ctx->remaining_sec = 0;
        ctx->state = TEACHING_TIMER_FINISHED;
        teaching_timer_pause_tick(ctx);
    }

    teaching_timer_refresh(ctx);
}

static void teaching_timer_delete_event_cb(lv_event_t *e)
{
    teaching_timer_ctx_t *ctx = (teaching_timer_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL)
    {
        if (ctx->tick_timer != RT_NULL)
        {
            lv_timer_del(ctx->tick_timer);
            ctx->tick_timer = RT_NULL;
        }
        rt_free(ctx);
    }
}

lv_obj_t *lv_teaching_timer_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    teaching_timer_ctx_t *ctx;
    lv_obj_t *header;
    lv_obj_t *title;
    lv_obj_t *timer_panel;
    lv_obj_t *control_row;
    lv_obj_t *adjust_row;
    lv_obj_t *preset_row;
    lv_obj_t *label;
    lv_obj_t *btn;
    rt_uint8_t i;

    if (parent == RT_NULL)
    {
        return RT_NULL;
    }

    ctx = (teaching_timer_ctx_t *)rt_malloc(sizeof(*ctx));
    if (ctx == RT_NULL)
    {
        return RT_NULL;
    }
    memset(ctx, 0, sizeof(*ctx));

    ctx->duration_sec = TEACHING_TIMER_DEFAULT_SECONDS;
    ctx->remaining_sec = TEACHING_TIMER_DEFAULT_SECONDS;
    ctx->state = TEACHING_TIMER_READY;
    ctx->scene_id = UI_TEXT_THINK_TIME;

    ctx->root = lv_obj_create(parent);
    lv_obj_set_size(ctx->root, width, height);
    lv_obj_clear_flag(ctx->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->root, 0, 0);
    lv_obj_set_style_border_width(ctx->root, 0, 0);
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(ctx->root, 12, 0);
    lv_obj_set_user_data(ctx->root, ctx);
    lv_obj_add_event_cb(ctx->root, teaching_timer_delete_event_cb, LV_EVENT_DELETE, ctx);

    header = lv_obj_create(ctx->root);
    lv_obj_set_size(header, TEACHING_TIMER_CENTER_WIDTH, 56);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(header, 0, 0);

    title = lv_label_create(header);
    ui_language_apply_font(title);
    lv_label_set_text(title, ui_text(UI_TEXT_CLASS_TIMER));
    lv_obj_set_style_text_color(title, lv_color_hex(0x102A43), 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 0, 2);

    ctx->scene_label = lv_label_create(header);
    ui_language_apply_font(ctx->scene_label);
    lv_obj_set_style_text_color(ctx->scene_label, lv_color_hex(0x486581), 0);
    lv_obj_align(ctx->scene_label, LV_ALIGN_TOP_LEFT, 0, 30);

    ctx->status_label = lv_label_create(header);
    ui_language_apply_font(ctx->status_label);
    lv_obj_set_style_text_color(ctx->status_label, lv_color_hex(0x1D4ED8), 0);
    lv_obj_align(ctx->status_label, LV_ALIGN_TOP_RIGHT, -8, 12);

    timer_panel = lv_obj_create(ctx->root);
    lv_obj_set_size(timer_panel, 560, 156);
    lv_obj_align(timer_panel, LV_ALIGN_TOP_MID, 0, 60);
    lv_obj_clear_flag(timer_panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(timer_panel, 8, 0);
    lv_obj_set_style_border_width(timer_panel, 1, 0);
    lv_obj_set_style_border_color(timer_panel, lv_color_hex(0xD9E2EC), 0);
    lv_obj_set_style_bg_color(timer_panel, lv_color_white(), 0);

    ctx->time_label = lv_label_create(timer_panel);
    lv_obj_set_style_text_font(ctx->time_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_letter_space(ctx->time_label, 2, 0);
    lv_obj_align(ctx->time_label, LV_ALIGN_CENTER, 0, -6);

    ctx->time_shadow_label = lv_label_create(timer_panel);
    lv_obj_set_style_text_font(ctx->time_shadow_label, LV_FONT_DEFAULT, 0);
    lv_obj_set_style_text_letter_space(ctx->time_shadow_label, 3, 0);

    control_row = lv_obj_create(ctx->root);
    lv_obj_set_size(control_row, TEACHING_TIMER_CENTER_WIDTH, 44);
    lv_obj_align(control_row, LV_ALIGN_TOP_MID, 0, 226);
    lv_obj_clear_flag(control_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(control_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(control_row, 0, 0);
    lv_obj_set_style_pad_all(control_row, 0, 0);
    lv_obj_set_style_pad_column(control_row, 10, 0);
    lv_obj_set_flex_flow(control_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(control_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    teaching_timer_create_button(control_row, ui_text(UI_TEXT_START), teaching_timer_start_event_cb, ctx, &ctx->start_btn_label);
    teaching_timer_create_button(control_row, ui_text(UI_TEXT_PAUSE), teaching_timer_pause_event_cb, ctx, RT_NULL);
    teaching_timer_create_button(control_row, ui_text(UI_TEXT_RESET), teaching_timer_reset_event_cb, ctx, RT_NULL);

    adjust_row = lv_obj_create(ctx->root);
    lv_obj_set_size(adjust_row, TEACHING_TIMER_CENTER_WIDTH, 44);
    lv_obj_align(adjust_row, LV_ALIGN_TOP_MID, 0, 276);
    lv_obj_clear_flag(adjust_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(adjust_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(adjust_row, 0, 0);
    lv_obj_set_style_pad_all(adjust_row, 0, 0);
    lv_obj_set_style_pad_column(adjust_row, 10, 0);
    lv_obj_set_flex_flow(adjust_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(adjust_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    btn = teaching_timer_create_button(adjust_row, "-10s", teaching_timer_adjust_event_cb, ctx, RT_NULL);
    lv_obj_set_user_data(btn, (void *)(intptr_t)-TEACHING_TIMER_ADJUST_SECONDS);

    btn = teaching_timer_create_button(adjust_row, "+10s", teaching_timer_adjust_event_cb, ctx, RT_NULL);
    lv_obj_set_user_data(btn, (void *)(intptr_t)TEACHING_TIMER_ADJUST_SECONDS);

    btn = teaching_timer_create_button(adjust_row, "-1min", teaching_timer_adjust_event_cb, ctx, RT_NULL);
    lv_obj_set_user_data(btn, (void *)(intptr_t)-TEACHING_TIMER_ADJUST_MINUTE);

    btn = teaching_timer_create_button(adjust_row, "+1min", teaching_timer_adjust_event_cb, ctx, RT_NULL);
    lv_obj_set_user_data(btn, (void *)(intptr_t)TEACHING_TIMER_ADJUST_MINUTE);

    preset_row = lv_obj_create(ctx->root);
    lv_obj_set_size(preset_row, TEACHING_TIMER_CENTER_WIDTH, 112);
    lv_obj_align(preset_row, LV_ALIGN_TOP_MID, 0, 326);
    lv_obj_clear_flag(preset_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(preset_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(preset_row, 0, 0);
    lv_obj_set_style_pad_all(preset_row, 0, 0);
    lv_obj_set_style_pad_row(preset_row, 8, 0);
    lv_obj_set_style_pad_column(preset_row, 10, 0);
    lv_obj_set_flex_flow(preset_row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(preset_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_user_data(preset_row, ctx);

    for (i = 0; i < sizeof(timer_presets) / sizeof(timer_presets[0]); i++)
    {
        btn = lv_btn_create(preset_row);
        lv_coord_t preset_width = (TEACHING_TIMER_CENTER_WIDTH - 20) / TEACHING_TIMER_PRESET_COLUMNS;
        lv_obj_set_size(btn, preset_width, 44);
        lv_obj_set_style_radius(btn, 8, 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(0xD9E2EC), 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0xE0F2FE), 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0xBAE6FD), LV_STATE_PRESSED);
        lv_obj_add_event_cb(btn, teaching_timer_preset_event_cb, LV_EVENT_CLICKED, (void *)&timer_presets[i]);

        label = lv_label_create(btn);
        ui_language_apply_font(label);
        lv_label_set_text(label, ui_text(timer_presets[i].label_id));
        lv_obj_set_style_text_color(label, lv_color_hex(0x0C4A6E), 0);
        lv_obj_center(label);
    }

    ctx->tick_timer = lv_timer_create(teaching_timer_tick_cb, 1000, ctx);
    teaching_timer_pause_tick(ctx);
    teaching_timer_refresh(ctx);

    return ctx->root;
}

void lv_teaching_timer_control(lv_obj_t *timer, lv_teaching_timer_cmd_t cmd, rt_int32_t value)
{
    teaching_timer_ctx_t *ctx;

    if (timer == RT_NULL)
    {
        return;
    }

    ctx = (teaching_timer_ctx_t *)lv_obj_get_user_data(timer);
    if (ctx == RT_NULL)
    {
        return;
    }

    switch (cmd)
    {
    case LV_TEACHING_TIMER_CMD_START:
        teaching_timer_start(ctx);
        break;

    case LV_TEACHING_TIMER_CMD_PAUSE:
        teaching_timer_pause(ctx);
        break;

    case LV_TEACHING_TIMER_CMD_RESET:
        teaching_timer_reset(ctx);
        break;

    case LV_TEACHING_TIMER_CMD_ADJUST:
        teaching_timer_adjust(ctx, value);
        break;

    case LV_TEACHING_TIMER_CMD_SET_DURATION:
        teaching_timer_set_duration(ctx, value, UI_TEXT_THINK_TIME);
        break;

    default:
        break;
    }
}

rt_bool_t lv_teaching_timer_get_status(lv_obj_t *timer, lv_teaching_timer_status_t *status)
{
    teaching_timer_ctx_t *ctx;

    if (timer == RT_NULL || status == RT_NULL)
    {
        return RT_FALSE;
    }

    ctx = (teaching_timer_ctx_t *)lv_obj_get_user_data(timer);
    if (ctx == RT_NULL)
    {
        return RT_FALSE;
    }

    status->state_name = teaching_timer_state_name(ctx->state);
    status->remaining_sec = ctx->remaining_sec;
    status->duration_sec = ctx->duration_sec;
    return RT_TRUE;
}
