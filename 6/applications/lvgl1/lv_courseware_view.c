#include "lv_courseware_view.h"
#include "ui_language.h"
#include <rtthread.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>

#define COURSEWARE_MANIFEST_PATH "/sdcard/courseware/lesson01/manifest.txt"
#define COURSEWARE_PAGE_PATH_FMT "/sdcard/courseware/lesson01/page_%03d.rgb565"
#define COURSEWARE_PAGE_WIDTH 800
#define COURSEWARE_PAGE_HEIGHT 480
#define COURSEWARE_PAGE_SIZE (COURSEWARE_PAGE_WIDTH * COURSEWARE_PAGE_HEIGHT * 2)
#define COURSEWARE_DISPLAY_WIDTH 600
#define COURSEWARE_DISPLAY_HEIGHT 360
#define COURSEWARE_DISPLAY_ZOOM ((COURSEWARE_DISPLAY_WIDTH * LV_IMG_ZOOM_NONE) / COURSEWARE_PAGE_WIDTH)
#define COURSEWARE_DISPLAY_Y_OFFSET (-8)
#define COURSEWARE_MANIFEST_BUF_SIZE 256

typedef enum
{
    COURSEWARE_OK = 0,
    COURSEWARE_ERR_NOT_FOUND,
    COURSEWARE_ERR_INVALID_MANIFEST,
    COURSEWARE_ERR_INVALID_PAGE,
    COURSEWARE_ERR_READ
} courseware_result_t;

typedef struct
{
    lv_obj_t *root;
    lv_obj_t *canvas;
    lv_obj_t *prev_btn;
    lv_obj_t *next_btn;
    lv_obj_t *page_label;
    lv_obj_t *status_label;
    lv_color_t *page_buf;
    rt_int32_t current_page;
    rt_int32_t total_pages;
} courseware_view_ctx_t;

static volatile rt_int32_t courseware_status_current_page;
static volatile rt_int32_t courseware_status_total_pages;

static courseware_result_t courseware_read_page(const char *path, lv_color_t *buffer, rt_size_t buffer_size)
{
    struct stat st;
    int fd;
    int read_len;
    int total = 0;
    rt_uint8_t *write_ptr = (rt_uint8_t *)buffer;

    if (stat(path, &st) != 0)
    {
        return COURSEWARE_ERR_NOT_FOUND;
    }

    if (st.st_size != COURSEWARE_PAGE_SIZE || buffer_size < COURSEWARE_PAGE_SIZE)
    {
        return COURSEWARE_ERR_INVALID_PAGE;
    }

    fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        return COURSEWARE_ERR_NOT_FOUND;
    }

    while (total < COURSEWARE_PAGE_SIZE)
    {
        read_len = read(fd, write_ptr + total, COURSEWARE_PAGE_SIZE - total);
        if (read_len <= 0)
        {
            close(fd);
            return COURSEWARE_ERR_READ;
        }

        total += read_len;
    }

    close(fd);
    return COURSEWARE_OK;
}

static rt_int32_t courseware_parse_positive_int(const char *text)
{
    rt_int32_t value = 0;

    while (*text >= '0' && *text <= '9')
    {
        value = value * 10 + (*text - '0');
        text++;
    }

    return value;
}

static const char *courseware_find_value(const char *manifest, const char *key)
{
    const char *value = strstr(manifest, key);

    if (value == RT_NULL)
    {
        return RT_NULL;
    }

    return value + strlen(key);
}

static courseware_result_t courseware_read_manifest(rt_int32_t *page_count)
{
    char manifest[COURSEWARE_MANIFEST_BUF_SIZE];
    int fd;
    int read_len;
    const char *width;
    const char *height;
    const char *format;
    const char *pages;
    rt_int32_t parsed_pages;

    fd = open(COURSEWARE_MANIFEST_PATH, O_RDONLY);
    if (fd < 0)
    {
        return COURSEWARE_ERR_NOT_FOUND;
    }

    read_len = read(fd, manifest, sizeof(manifest) - 1);
    close(fd);

    if (read_len <= 0)
    {
        return COURSEWARE_ERR_READ;
    }

    manifest[read_len] = '\0';
    width = courseware_find_value(manifest, "width=");
    height = courseware_find_value(manifest, "height=");
    format = courseware_find_value(manifest, "format=");
    pages = courseware_find_value(manifest, "pages=");

    if (width == RT_NULL || height == RT_NULL || format == RT_NULL || pages == RT_NULL)
    {
        return COURSEWARE_ERR_INVALID_MANIFEST;
    }

    if (courseware_parse_positive_int(width) != COURSEWARE_PAGE_WIDTH ||
        courseware_parse_positive_int(height) != COURSEWARE_PAGE_HEIGHT ||
        strncmp(format, "rgb565le", 8) != 0)
    {
        return COURSEWARE_ERR_INVALID_MANIFEST;
    }

    parsed_pages = courseware_parse_positive_int(pages);
    if (parsed_pages <= 0)
    {
        return COURSEWARE_ERR_INVALID_MANIFEST;
    }

    *page_count = parsed_pages;
    return COURSEWARE_OK;
}

static void courseware_update_controls(courseware_view_ctx_t *ctx, const char *status)
{
    if (ctx == RT_NULL)
    {
        return;
    }

    if (ctx->page_label != RT_NULL)
    {
        lv_label_set_text_fmt(ctx->page_label,
                              "%d / %d",
                              (int)ctx->current_page,
                              (int)ctx->total_pages);
    }

    if (ctx->status_label != RT_NULL)
    {
        lv_label_set_text(ctx->status_label, status);
    }

    if (ctx->prev_btn != RT_NULL)
    {
        if (ctx->current_page <= 1)
        {
            lv_obj_add_state(ctx->prev_btn, LV_STATE_DISABLED);
        }
        else
        {
            lv_obj_clear_state(ctx->prev_btn, LV_STATE_DISABLED);
        }
    }

    if (ctx->next_btn != RT_NULL)
    {
        if (ctx->current_page >= ctx->total_pages)
        {
            lv_obj_add_state(ctx->next_btn, LV_STATE_DISABLED);
        }
        else
        {
            lv_obj_clear_state(ctx->next_btn, LV_STATE_DISABLED);
        }
    }
}

static courseware_result_t courseware_load_page(courseware_view_ctx_t *ctx, rt_int32_t page_index)
{
    char path[96];
    courseware_result_t result;

    if (ctx == RT_NULL || ctx->page_buf == RT_NULL || page_index < 1 || page_index > ctx->total_pages)
    {
        return COURSEWARE_ERR_INVALID_PAGE;
    }

    rt_snprintf(path, sizeof(path), COURSEWARE_PAGE_PATH_FMT, (int)page_index);
    result = courseware_read_page(path, ctx->page_buf, COURSEWARE_PAGE_SIZE);
    if (result != COURSEWARE_OK)
    {
        courseware_status_current_page = 0;
        courseware_status_total_pages = 0;
        if (result == COURSEWARE_ERR_INVALID_PAGE)
        {
            courseware_update_controls(ctx, ui_text(UI_TEXT_INVALID_PAGE_FILE));
        }
        else
        {
            courseware_update_controls(ctx, ui_text(UI_TEXT_READ_PAGE_FAILED));
        }

        return result;
    }

    ctx->current_page = page_index;
    courseware_status_current_page = ctx->current_page;
    courseware_status_total_pages = ctx->total_pages;
    if (ctx->canvas != RT_NULL)
    {
        lv_obj_invalidate(ctx->canvas);
    }

    courseware_update_controls(ctx, ui_text(UI_TEXT_COURSEWARE_READY));
    return COURSEWARE_OK;
}

static void courseware_view_show_error(lv_obj_t *parent, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_label_set_text(label, text);
    ui_language_apply_font(label);
    lv_obj_set_style_text_color(label, lv_color_hex(0x9B1C1C), 0);
    lv_obj_center(label);
}

static void courseware_view_delete_event_cb(lv_event_t *e)
{
    courseware_view_ctx_t *ctx = (courseware_view_ctx_t *)lv_event_get_user_data(e);

    if (ctx == RT_NULL)
    {
        return;
    }

    if (ctx->page_buf != RT_NULL)
    {
        rt_free(ctx->page_buf);
        ctx->page_buf = RT_NULL;
    }

    rt_free(ctx);
}

static void courseware_prev_event_cb(lv_event_t *e)
{
    courseware_view_ctx_t *ctx = (courseware_view_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL && lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        (void)courseware_load_page(ctx, ctx->current_page - 1);
    }
}

static void courseware_next_event_cb(lv_event_t *e)
{
    courseware_view_ctx_t *ctx = (courseware_view_ctx_t *)lv_event_get_user_data(e);

    if (ctx != RT_NULL && lv_event_get_code(e) == LV_EVENT_CLICKED)
    {
        (void)courseware_load_page(ctx, ctx->current_page + 1);
    }
}

static lv_obj_t *courseware_create_nav_btn(lv_obj_t *parent,
                                           const char *text,
                                           lv_event_cb_t event_cb,
                                           courseware_view_ctx_t *ctx)
{
    lv_obj_t *btn = lv_btn_create(parent);
    lv_obj_t *label;

    lv_obj_set_size(btn, 112, 40);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x93C5FD), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x60A5FA), LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0xE2E8F0), LV_STATE_DISABLED);
    lv_obj_set_style_border_width(btn, 0, 0);
    lv_obj_add_event_cb(btn, event_cb, LV_EVENT_CLICKED, ctx);

    label = lv_label_create(btn);
    lv_label_set_text(label, text);
    ui_language_apply_font(label);
    lv_obj_set_style_text_color(label, lv_color_hex(0x0F172A), 0);
    lv_obj_center(label);

    return btn;
}

static void courseware_create_controls(courseware_view_ctx_t *ctx)
{
    lv_obj_t *bar;

    bar = lv_obj_create(ctx->root);
    lv_obj_set_size(bar, 392, 56);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(bar, 8, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_color(bar, lv_color_hex(0xBFDBFE), 0);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0xEFF6FF), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(bar, 8, 0);

    ctx->prev_btn = courseware_create_nav_btn(bar,
                                              LV_SYMBOL_LEFT " 上一页",
                                              courseware_prev_event_cb,
                                              ctx);
    lv_obj_align(ctx->prev_btn, LV_ALIGN_LEFT_MID, 0, 0);

    ctx->page_label = lv_label_create(bar);
    ui_language_apply_font(ctx->page_label);
    lv_obj_set_style_text_color(ctx->page_label, lv_color_hex(0x0F172A), 0);
    lv_obj_align(ctx->page_label, LV_ALIGN_CENTER, 0, -7);

    ctx->status_label = lv_label_create(bar);
    ui_language_apply_font(ctx->status_label);
    lv_obj_set_style_text_color(ctx->status_label, lv_color_hex(0x475569), 0);
    lv_obj_align(ctx->status_label, LV_ALIGN_CENTER, 0, 11);

    ctx->next_btn = courseware_create_nav_btn(bar,
                                              "下一页 " LV_SYMBOL_RIGHT,
                                              courseware_next_event_cb,
                                              ctx);
    lv_obj_align(ctx->next_btn, LV_ALIGN_RIGHT_MID, 0, 0);
}

lv_obj_t *lv_courseware_view_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height)
{
    courseware_view_ctx_t *ctx;
    courseware_result_t result;

    if (parent == RT_NULL)
    {
        return RT_NULL;
    }

    ctx = (courseware_view_ctx_t *)rt_malloc(sizeof(*ctx));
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
    lv_obj_add_event_cb(ctx->root, courseware_view_delete_event_cb, LV_EVENT_DELETE, ctx);

    ctx->current_page = 1;
    result = courseware_read_manifest(&ctx->total_pages);
    if (result != COURSEWARE_OK)
    {
        courseware_status_current_page = 0;
        courseware_status_total_pages = 0;
        if (result == COURSEWARE_ERR_NOT_FOUND)
        {
            courseware_view_show_error(ctx->root, ui_text(UI_TEXT_NO_COURSEWARE));
        }
        else
        {
            courseware_view_show_error(ctx->root, ui_text(UI_TEXT_INVALID_MANIFEST));
        }

        return ctx->root;
    }

    ctx->page_buf = (lv_color_t *)rt_malloc(COURSEWARE_PAGE_SIZE);
    if (ctx->page_buf == RT_NULL)
    {
        courseware_view_show_error(ctx->root, ui_text(UI_TEXT_COURSEWARE_ALLOC_FAILED));
        return ctx->root;
    }

    ctx->canvas = lv_canvas_create(ctx->root);
    lv_canvas_set_buffer(ctx->canvas,
                         ctx->page_buf,
                         COURSEWARE_PAGE_WIDTH,
                         COURSEWARE_PAGE_HEIGHT,
                         LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_size(ctx->canvas, COURSEWARE_DISPLAY_WIDTH, COURSEWARE_DISPLAY_HEIGHT);
    lv_img_set_zoom(ctx->canvas, COURSEWARE_DISPLAY_ZOOM);
    lv_obj_clear_flag(ctx->canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(ctx->canvas, 0, 0);
    lv_obj_set_style_border_width(ctx->canvas, 0, 0);
    lv_obj_align(ctx->canvas, LV_ALIGN_CENTER, 0, COURSEWARE_DISPLAY_Y_OFFSET);

    courseware_create_controls(ctx);
    result = courseware_load_page(ctx, 1);
    if (result != COURSEWARE_OK)
    {
        if (result == COURSEWARE_ERR_INVALID_PAGE)
        {
            courseware_view_show_error(ctx->root, ui_text(UI_TEXT_INVALID_PAGE_FILE));
        }
        else
        {
            courseware_view_show_error(ctx->root, ui_text(UI_TEXT_READ_PAGE_FAILED));
        }
    }

    return ctx->root;
}

void lv_courseware_view_prev(lv_obj_t *courseware)
{
    courseware_view_ctx_t *ctx;

    if (courseware == RT_NULL)
    {
        return;
    }

    ctx = (courseware_view_ctx_t *)lv_obj_get_user_data(courseware);
    if (ctx != RT_NULL)
    {
        (void)courseware_load_page(ctx, ctx->current_page - 1);
    }
}

void lv_courseware_view_next(lv_obj_t *courseware)
{
    courseware_view_ctx_t *ctx;

    if (courseware == RT_NULL)
    {
        return;
    }

    ctx = (courseware_view_ctx_t *)lv_obj_get_user_data(courseware);
    if (ctx != RT_NULL)
    {
        (void)courseware_load_page(ctx, ctx->current_page + 1);
    }
}

rt_bool_t lv_courseware_view_get_page(lv_obj_t *courseware, rt_int32_t *current_page, rt_int32_t *total_pages)
{
    RT_UNUSED(courseware);

    if (courseware_status_total_pages <= 0)
    {
        return RT_FALSE;
    }

    if (current_page != RT_NULL)
    {
        *current_page = courseware_status_current_page;
    }

    if (total_pages != RT_NULL)
    {
        *total_pages = courseware_status_total_pages;
    }

    return RT_TRUE;
}
