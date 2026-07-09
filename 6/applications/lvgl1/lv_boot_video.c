/*
 * Startup animation for the teaching projection system.
 */

#include "lv_boot_video.h"
#include "lv_boot_assets.h"
#include <rtthread.h>
#include <string.h>

#define BOOT_VIDEO_CONTENT_WIDTH   600
#define BOOT_VIDEO_CONTENT_HEIGHT  480
#define BOOT_VIDEO_PERIOD_MS       40
#define BOOT_VIDEO_FLASH_END_MS    1480
#define BOOT_VIDEO_SWITCH_MS       1720
#define BOOT_VIDEO_TOTAL_MS        3400

typedef struct
{
    lv_obj_t *root;
    lv_obj_t *content;
    lv_obj_t *frame;
    lv_obj_t *bolt_a;
    lv_obj_t *bolt_b;
    lv_obj_t *bolt_c;
    lv_timer_t *timer;
    lv_coord_t width;
    lv_coord_t height;
    rt_uint16_t elapsed_ms;
    rt_bool_t switched;
} boot_video_ctx_t;

static const lv_point_t bolt_a_points[] = {{420, 164}, {456, 196}, {438, 196}, {476, 236}};
static const lv_point_t bolt_b_points[] = {{420, 238}, {462, 238}, {442, 274}, {488, 274}};
static const lv_point_t bolt_c_points[] = {{148, 168}, {116, 202}, {136, 202}, {98, 240}};
static lv_obj_t *boot_video_create_bolt(lv_obj_t *parent, const lv_point_t *points, rt_uint16_t count);

static void boot_video_set_line_opa(lv_obj_t *line, lv_opa_t opa)
{
    if (line != RT_NULL)
    {
        lv_obj_set_style_line_opa(line, opa, 0);
        lv_obj_set_style_shadow_opa(line, opa > LV_OPA_50 ? LV_OPA_60 : LV_OPA_20, 0);
    }
}

static void boot_video_free_event_cb(lv_event_t *e)
{
    boot_video_ctx_t *ctx = (boot_video_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL)
    {
        return;
    }

    if (ctx->timer != RT_NULL)
    {
        lv_timer_del(ctx->timer);
        ctx->timer = RT_NULL;
    }

    rt_free(ctx);
}

static void boot_video_delete_ready_cb(lv_anim_t *a)
{
    lv_obj_t *root = (lv_obj_t *)a->var;

    if (root != RT_NULL)
    {
        lv_obj_del(root);
    }
}

static void boot_video_set_opa(void *obj, int32_t value)
{
    lv_obj_set_style_opa((lv_obj_t *)obj, (lv_opa_t)value, 0);
}

static void boot_video_start_close(boot_video_ctx_t *ctx)
{
    lv_anim_t anim;

    if (ctx->timer != RT_NULL)
    {
        lv_timer_del(ctx->timer);
        ctx->timer = RT_NULL;
    }

    lv_anim_init(&anim);
    lv_anim_set_var(&anim, ctx->root);
    lv_anim_set_values(&anim, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_time(&anim, 360);
    lv_anim_set_path_cb(&anim, lv_anim_path_ease_in);
    lv_anim_set_exec_cb(&anim, boot_video_set_opa);
    lv_anim_set_ready_cb(&anim, boot_video_delete_ready_cb);
    lv_anim_start(&anim);
}

static void boot_video_apply_jump(boot_video_ctx_t *ctx)
{
    rt_uint16_t phase = ctx->elapsed_ms - BOOT_VIDEO_FLASH_END_MS;

    if (phase < 80U)
    {
        lv_img_set_zoom(ctx->frame, 268);
        lv_obj_align(ctx->frame, LV_ALIGN_CENTER, 0, -4);
    }
    else if (phase < 160U)
    {
        lv_img_set_zoom(ctx->frame, 248);
        lv_obj_align(ctx->frame, LV_ALIGN_CENTER, 0, 3);
    }
    else
    {
        lv_img_set_zoom(ctx->frame, LV_IMG_ZOOM_NONE);
        lv_obj_center(ctx->frame);
    }
}

static void boot_video_show_first_frame(boot_video_ctx_t *ctx)
{
    if (ctx == RT_NULL || ctx->frame != RT_NULL)
    {
        return;
    }

    ctx->elapsed_ms = 0;

    ctx->frame = lv_img_create(ctx->content);
    lv_img_set_src(ctx->frame, &img_boot_frame_1);
    lv_obj_center(ctx->frame);

    ctx->bolt_a = boot_video_create_bolt(ctx->content, bolt_a_points, sizeof(bolt_a_points) / sizeof(bolt_a_points[0]));
    ctx->bolt_b = boot_video_create_bolt(ctx->content, bolt_b_points, sizeof(bolt_b_points) / sizeof(bolt_b_points[0]));
    ctx->bolt_c = boot_video_create_bolt(ctx->content, bolt_c_points, sizeof(bolt_c_points) / sizeof(bolt_c_points[0]));
}
static void boot_video_switch_to_second_frame(boot_video_ctx_t *ctx)
{
    if (ctx->switched == RT_TRUE)
    {
        return;
    }

    ctx->switched = RT_TRUE;
    lv_img_set_zoom(ctx->frame, LV_IMG_ZOOM_NONE);
    lv_obj_center(ctx->frame);

    lv_img_set_src(ctx->frame, &img_boot_frame_2);
    lv_obj_invalidate(ctx->frame);

    lv_obj_add_flag(ctx->bolt_a, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ctx->bolt_b, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ctx->bolt_c, LV_OBJ_FLAG_HIDDEN);
}

static void boot_video_timer_cb(lv_timer_t *timer)
{
    boot_video_ctx_t *ctx = (boot_video_ctx_t *)timer->user_data;
    lv_opa_t flash_opa;
    rt_uint16_t flash_phase;

    if (ctx == RT_NULL)
    {
        return;
    }

    ctx->elapsed_ms += BOOT_VIDEO_PERIOD_MS;

    if (ctx->frame == RT_NULL)
    {
        boot_video_show_first_frame(ctx);
        if (ctx->frame == RT_NULL)
        {
            return;
        }
    }

    if (ctx->elapsed_ms < BOOT_VIDEO_FLASH_END_MS)
    {
        flash_phase = ctx->elapsed_ms % 320U;
        flash_opa = (flash_phase < 90U || (flash_phase > 150U && flash_phase < 210U)) ? LV_OPA_COVER : LV_OPA_20;
        boot_video_set_line_opa(ctx->bolt_a, flash_opa);
        boot_video_set_line_opa(ctx->bolt_b, flash_phase < 180U ? LV_OPA_30 : LV_OPA_COVER);
        boot_video_set_line_opa(ctx->bolt_c, flash_phase < 120U ? LV_OPA_COVER : LV_OPA_20);
    }
    else if (ctx->elapsed_ms < BOOT_VIDEO_SWITCH_MS)
    {
        boot_video_apply_jump(ctx);
    }
    else
    {
        boot_video_switch_to_second_frame(ctx);
    }

    if (ctx->elapsed_ms >= BOOT_VIDEO_TOTAL_MS)
    {
        boot_video_start_close(ctx);
    }
}

static lv_obj_t *boot_video_create_bolt(lv_obj_t *parent, const lv_point_t *points, rt_uint16_t count)
{
    lv_obj_t *line = lv_line_create(parent);

    lv_line_set_points(line, points, count);
    lv_obj_set_style_line_width(line, 5, 0);
    lv_obj_set_style_line_rounded(line, true, 0);
    lv_obj_set_style_line_color(line, lv_color_hex(0xDFFBFF), 0);
    lv_obj_set_style_line_opa(line, LV_OPA_COVER, 0);
    lv_obj_set_style_shadow_width(line, 18, 0);
    lv_obj_set_style_shadow_color(line, lv_color_hex(0x38BDF8), 0);
    lv_obj_set_style_shadow_opa(line, LV_OPA_60, 0);

    return line;
}

void lv_boot_video_play(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    boot_video_ctx_t *ctx;

    if (parent == RT_NULL)
    {
        return;
    }

    ctx = (boot_video_ctx_t *)rt_malloc(sizeof(boot_video_ctx_t));
    if (ctx == RT_NULL)
    {
        return;
    }
    memset(ctx, 0, sizeof(*ctx));
    ctx->width = width;
    ctx->height = height;

    ctx->root = lv_obj_create(parent);
    lv_obj_set_size(ctx->root, width, height);
    lv_obj_clear_flag(ctx->root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->root, 0, 0);
    lv_obj_set_style_border_width(ctx->root, 0, 0);
    lv_obj_set_style_pad_all(ctx->root, 0, 0);
    lv_obj_set_style_bg_color(ctx->root, lv_color_hex(0xF8FAFC), 0);
    lv_obj_set_style_opa(ctx->root, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(ctx->root, boot_video_free_event_cb, LV_EVENT_DELETE, ctx);

    ctx->content = lv_obj_create(ctx->root);
    lv_obj_set_size(ctx->content, BOOT_VIDEO_CONTENT_WIDTH, height);
    lv_obj_align(ctx->content, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(ctx->content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ctx->content, 0, 0);
    lv_obj_set_style_border_width(ctx->content, 0, 0);
    lv_obj_set_style_pad_all(ctx->content, 0, 0);
    lv_obj_set_style_bg_color(ctx->content, lv_color_hex(0xF8FAFC), 0);

    boot_video_show_first_frame(ctx);

    ctx->timer = lv_timer_create(boot_video_timer_cb, BOOT_VIDEO_PERIOD_MS, ctx);
}
