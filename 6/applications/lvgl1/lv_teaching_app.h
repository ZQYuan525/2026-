#ifndef LV_TEACHING_APP_H
#define LV_TEACHING_APP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>
#include <rtthread.h>
#include "lv_teaching_home.h"
#include "lv_teaching_timer.h"
#include "lv_whiteboard.h"
#include "lv_quiz_view.h"

lv_obj_t *lv_teaching_app_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height);
void lv_teaching_app_show_home(lv_obj_t *app);
void lv_teaching_app_show_home_feature(lv_obj_t *app, lv_teaching_feature_id_t feature);
void lv_teaching_app_home_open(lv_obj_t *app);
void lv_teaching_app_home_prev(lv_obj_t *app);
void lv_teaching_app_home_next(lv_obj_t *app);
void lv_teaching_app_home_prev_page(lv_obj_t *app);
void lv_teaching_app_home_next_page(lv_obj_t *app);
void lv_teaching_app_set_selected_feature(lv_obj_t *app, lv_teaching_feature_id_t feature);
lv_teaching_feature_id_t lv_teaching_app_get_selected_feature(lv_obj_t *app);
void lv_teaching_app_open_feature(lv_obj_t *app, lv_teaching_feature_id_t feature);
void lv_teaching_app_courseware_prev(lv_obj_t *app);
void lv_teaching_app_courseware_next(lv_obj_t *app);
void lv_teaching_app_whiteboard_clear(lv_obj_t *app);
void lv_teaching_app_whiteboard_set_tool(lv_obj_t *app, lv_whiteboard_tool_t tool);
void lv_teaching_app_whiteboard_set_pen_width(lv_obj_t *app, lv_coord_t width);
void lv_teaching_app_whiteboard_set_pen_color(lv_obj_t *app, lv_color_t color);
void lv_teaching_app_whiteboard_set_eraser_width(lv_obj_t *app, lv_coord_t width);
void lv_teaching_app_whiteboard_remote_draw(lv_obj_t *app, lv_whiteboard_draw_type_t type, lv_coord_t x, lv_coord_t y);
void lv_teaching_app_timer_control(lv_obj_t *app, lv_teaching_timer_cmd_t cmd, rt_int32_t value);
rt_bool_t lv_teaching_app_get_timer_status(lv_obj_t *app, lv_teaching_timer_status_t *status);
void lv_teaching_app_update_quiz(lv_obj_t *app, const lv_quiz_data_t *data);
void lv_teaching_app_set_brightness(lv_obj_t *app, rt_uint8_t level);
void lv_teaching_app_update_status(lv_obj_t *app, const lv_teaching_home_status_t *status);
void lv_teaching_app_set_control_net(lv_obj_t *app, const char *mode, const char *ip, rt_bool_t connected);
rt_bool_t lv_teaching_app_get_courseware_page(lv_obj_t *app, rt_int32_t *current_page, rt_int32_t *total_pages);

#ifdef __cplusplus
}
#endif

#endif
