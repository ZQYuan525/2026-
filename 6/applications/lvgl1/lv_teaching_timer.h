#ifndef LV_TEACHING_TIMER_H
#define LV_TEACHING_TIMER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>
#include <rtthread.h>

typedef enum
{
    LV_TEACHING_TIMER_CMD_START = 0,
    LV_TEACHING_TIMER_CMD_PAUSE,
    LV_TEACHING_TIMER_CMD_RESET,
    LV_TEACHING_TIMER_CMD_ADJUST,
    LV_TEACHING_TIMER_CMD_SET_DURATION
} lv_teaching_timer_cmd_t;

typedef struct
{
    const char *state_name;
    rt_int32_t remaining_sec;
    rt_int32_t duration_sec;
} lv_teaching_timer_status_t;

lv_obj_t *lv_teaching_timer_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height);
void lv_teaching_timer_control(lv_obj_t *timer, lv_teaching_timer_cmd_t cmd, rt_int32_t value);
rt_bool_t lv_teaching_timer_get_status(lv_obj_t *timer, lv_teaching_timer_status_t *status);

#ifdef __cplusplus
}
#endif

#endif
