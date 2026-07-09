#ifndef LV_WHITEBOARD_H
#define LV_WHITEBOARD_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>

typedef enum
{
    LV_WHITEBOARD_TOOL_PEN = 0,
    LV_WHITEBOARD_TOOL_ERASER
} lv_whiteboard_tool_t;

typedef enum
{
    LV_WHITEBOARD_DRAW_BEGIN = 0,
    LV_WHITEBOARD_DRAW_MOVE,
    LV_WHITEBOARD_DRAW_END
} lv_whiteboard_draw_type_t;

lv_obj_t *lv_whiteboard_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height);
void lv_whiteboard_clear(lv_obj_t *whiteboard);
void lv_whiteboard_set_tool(lv_obj_t *whiteboard, lv_whiteboard_tool_t tool);
void lv_whiteboard_set_pen_style(lv_obj_t *whiteboard, lv_coord_t width, lv_color_t color);
void lv_whiteboard_set_eraser_width(lv_obj_t *whiteboard, lv_coord_t width);
void lv_whiteboard_remote_draw(lv_obj_t *whiteboard, lv_whiteboard_draw_type_t type, lv_coord_t x, lv_coord_t y);

#ifdef __cplusplus
}
#endif

#endif
