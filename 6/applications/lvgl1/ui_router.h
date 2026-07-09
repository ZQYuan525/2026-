#ifndef UI_ROUTER_H
#define UI_ROUTER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>
#include <rtthread.h>
#include "lv_quiz_view.h"

typedef enum
{
    UI_PAGE_HOME = 0,
    UI_PAGE_WHITEBOARD,
    UI_PAGE_LESSON,
    UI_PAGE_TIMER,
    UI_PAGE_QUIZ,
    UI_PAGE_SETTINGS,
    UI_PAGE_PREV,
    UI_PAGE_NEXT,
    UI_PAGE_HOME_OPEN,
    UI_PAGE_HOME_PREV,
    UI_PAGE_HOME_NEXT
} ui_page_t;

typedef struct
{
    const char *page_name;
    rt_int32_t home_current;
    rt_int32_t home_total;
    rt_int32_t courseware_current_page;
    rt_int32_t courseware_total_pages;
    char timer_state_name[12];
    rt_int32_t timer_remaining_sec;
    rt_int32_t timer_duration_sec;
} ui_status_t;

typedef enum
{
    UI_WHITEBOARD_CMD_NONE = 0,
    UI_WHITEBOARD_CMD_OPEN,
    UI_WHITEBOARD_CMD_PEN,
    UI_WHITEBOARD_CMD_ERASER,
    UI_WHITEBOARD_CMD_CLEAR,
    UI_WHITEBOARD_CMD_PEN_WIDTH,
    UI_WHITEBOARD_CMD_ERASER_WIDTH,
    UI_WHITEBOARD_CMD_PEN_COLOR
} ui_whiteboard_cmd_t;

typedef enum
{
    UI_WHITEBOARD_DRAW_BEGIN = 0,
    UI_WHITEBOARD_DRAW_MOVE,
    UI_WHITEBOARD_DRAW_END
} ui_whiteboard_draw_type_t;

typedef enum
{
    UI_TIMER_CMD_START = 0,
    UI_TIMER_CMD_PAUSE,
    UI_TIMER_CMD_RESET,
    UI_TIMER_CMD_ADJUST,
    UI_TIMER_CMD_SET_DURATION
} ui_timer_cmd_t;

void ui_router_init(lv_obj_t *app);
void ui_switch_page(ui_page_t page);
void ui_request_switch_page(ui_page_t page);
void ui_request_whiteboard_cmd(ui_whiteboard_cmd_t cmd, rt_int32_t value);
rt_bool_t ui_request_whiteboard_draw(ui_whiteboard_draw_type_t type, rt_int16_t x, rt_int16_t y);
void ui_request_timer_cmd(ui_timer_cmd_t cmd, rt_int32_t value);
void ui_request_quiz_update(const lv_quiz_data_t *data, rt_bool_t open_page);
void ui_request_brightness_level(rt_uint8_t level);
void ui_router_get_status(ui_status_t *status);
void ui_router_update_network(const char *mode, const char *ip, rt_bool_t connected);

#ifdef __cplusplus
}
#endif

#endif
