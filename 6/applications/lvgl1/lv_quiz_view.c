/*
 * Choice question display page.
 */

#include "lv_quiz_view.h"
#include "ui_language.h"
#include <string.h>

#define QUIZ_CENTER_WIDTH       720
#define QUIZ_HEADER_HEIGHT      64
#define QUIZ_OPTION_WIDTH       330
#define QUIZ_OPTION_HEIGHT      78

typedef struct
{
    lv_obj_t *root;
    lv_obj_t *title_label;
    lv_obj_t *state_label;
    lv_obj_t *option_labels[4];
    lv_obj_t *count_labels[4];
    lv_obj_t *answer_label;
    lv_quiz_data_t data;
} quiz_view_ctx_t;

static quiz_view_ctx_t *quiz_view_get_ctx(lv_obj_t *view)
{
    if (view == RT_NULL)
    {
        return RT_NULL;
    }

    return (quiz_view_ctx_t *)lv_obj_get_user_data(view);
}

static lv_obj_t *quiz_create_option(lv_obj_t *parent,
                                    lv_coord_t x,
                                    lv_coord_t y,
                                    lv_obj_t **text_label,
                                    lv_obj_t **count_label)
{
    lv_obj_t *box = lv_obj_create(parent);

    lv_obj_set_size(box, QUIZ_OPTION_WIDTH, QUIZ_OPTION_HEIGHT);
    lv_obj_set_pos(box, x, y);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(box, 8, 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_border_color(box, lv_color_hex(0xCBD5E1), 0);
    lv_obj_set_style_bg_color(box, lv_color_white(), 0);
    lv_obj_set_style_pad_all(box, 12, 0);

    *text_label = lv_label_create(box);
    ui_language_apply_font(*text_label);
    lv_obj_set_width(*text_label, QUIZ_OPTION_WIDTH - 92);
    lv_label_set_long_mode(*text_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(*text_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(*text_label, LV_ALIGN_LEFT_MID, 0, 0);

    *count_label = lv_label_create(box);
    ui_language_apply_font(*count_label);
    lv_obj_set_style_text_color(*count_label, lv_color_hex(0x1D4ED8), 0);
    lv_obj_align(*count_label, LV_ALIGN_RIGHT_MID, 0, 0);

    return box;
}

static void quiz_refresh(quiz_view_ctx_t *ctx)
{
    static const char option_names[] = {'A', 'B', 'C', 'D'};
    rt_uint8_t i;

    if (ctx == RT_NULL)
    {
        return;
    }

    if (ctx->data.active == RT_FALSE)
    {
        lv_label_set_text(ctx->title_label, "No question");
        lv_label_set_text(ctx->state_label, "Waiting");
        for (i = 0; i < 4; i++)
        {
            lv_label_set_text_fmt(ctx->option_labels[i], "%c.", option_names[i]);
            lv_label_set_text(ctx->count_labels[i], "");
        }
        lv_label_set_text(ctx->answer_label, "");
        return;
    }

    lv_label_set_text(ctx->title_label, ctx->data.title);
    if (ctx->data.show_result == RT_TRUE)
    {
        lv_label_set_text(ctx->state_label, "Result");
    }
    else
    {
        lv_label_set_text_fmt(ctx->state_label, "Remaining: %ds", (int)ctx->data.remaining_sec);
    }

    for (i = 0; i < 4; i++)
    {
        lv_label_set_text_fmt(ctx->option_labels[i],
                              "%c. %s",
                              option_names[i],
                              ctx->data.options[i]);
        if (ctx->data.show_result == RT_TRUE)
        {
            lv_label_set_text_fmt(ctx->count_labels[i], "%d", (int)ctx->data.counts[i]);
        }
        else
        {
            lv_label_set_text(ctx->count_labels[i], "");
        }
    }

    if (ctx->data.show_result == RT_TRUE)
    {
        lv_label_set_text_fmt(ctx->answer_label,
                              "Correct answer: %s",
                              ctx->data.answer[0] != '\0' ? ctx->data.answer : "--");
    }
    else
    {
        lv_label_set_text(ctx->answer_label, "Answer hidden until result");
    }
}

static void quiz_view_delete_event_cb(lv_event_t *e)
{
    quiz_view_ctx_t *ctx = (quiz_view_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL)
    {
        rt_free(ctx);
    }
}

lv_obj_t *lv_quiz_view_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    quiz_view_ctx_t *ctx;
    lv_obj_t *header;
    lv_obj_t *content;
    lv_obj_t *title;

    if (parent == RT_NULL)
    {
        return RT_NULL;
    }

    ctx = (quiz_view_ctx_t *)rt_malloc(sizeof(*ctx));
    if (ctx == RT_NULL)
    {
        return RT_NULL;
    }
    memset(ctx, 0, sizeof(*ctx));

    ctx->root = lv_obj_create(parent);
    lv_obj_set_size(ctx->root, width, height);
    lv_obj_clear_flag(ctx->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->root, 0, 0);
    lv_obj_set_style_border_width(ctx->root, 0, 0);
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(ctx->root, 0, 0);
    lv_obj_set_user_data(ctx->root, ctx);
    lv_obj_add_event_cb(ctx->root, quiz_view_delete_event_cb, LV_EVENT_DELETE, ctx);

    header = lv_obj_create(ctx->root);
    lv_obj_set_size(header, QUIZ_CENTER_WIDTH, QUIZ_HEADER_HEIGHT);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0xDBEAFE), 0);
    lv_obj_set_style_pad_left(header, 24, 0);
    lv_obj_set_style_pad_right(header, 24, 0);

    title = lv_label_create(header);
    ui_language_apply_font(title);
    lv_label_set_text(title, "课堂答题");
    lv_obj_set_style_text_color(title, lv_color_hex(0x0F172A), 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 0, 0);

    ctx->state_label = lv_label_create(header);
    ui_language_apply_font(ctx->state_label);
    lv_obj_set_style_text_color(ctx->state_label, lv_color_hex(0x1D4ED8), 0);
    lv_obj_align(ctx->state_label, LV_ALIGN_RIGHT_MID, 0, 0);

    content = lv_obj_create(ctx->root);
    lv_obj_set_size(content, QUIZ_CENTER_WIDTH, height - QUIZ_HEADER_HEIGHT);
    lv_obj_align(content, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(content, 0, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_bg_color(content, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_pad_all(content, 0, 0);

    ctx->title_label = lv_label_create(content);
    ui_language_apply_font(ctx->title_label);
    lv_obj_set_width(ctx->title_label, QUIZ_CENTER_WIDTH - 56);
    lv_label_set_long_mode(ctx->title_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(ctx->title_label, lv_color_hex(0x102A43), 0);
    lv_obj_align(ctx->title_label, LV_ALIGN_TOP_LEFT, 28, 24);

    quiz_create_option(content, 28, 132, &ctx->option_labels[0], &ctx->count_labels[0]);
    quiz_create_option(content, 362, 132, &ctx->option_labels[1], &ctx->count_labels[1]);
    quiz_create_option(content, 28, 226, &ctx->option_labels[2], &ctx->count_labels[2]);
    quiz_create_option(content, 362, 226, &ctx->option_labels[3], &ctx->count_labels[3]);

    ctx->answer_label = lv_label_create(content);
    ui_language_apply_font(ctx->answer_label);
    lv_obj_set_style_text_color(ctx->answer_label, lv_color_hex(0xB91C1C), 0);
    lv_obj_align(ctx->answer_label, LV_ALIGN_BOTTOM_MID, 0, -28);

    quiz_refresh(ctx);
    return ctx->root;
}

void lv_quiz_view_update(lv_obj_t *view, const lv_quiz_data_t *data)
{
    quiz_view_ctx_t *ctx = quiz_view_get_ctx(view);

    if (ctx == RT_NULL || data == RT_NULL)
    {
        return;
    }

    memcpy(&ctx->data, data, sizeof(ctx->data));
    quiz_refresh(ctx);
}
