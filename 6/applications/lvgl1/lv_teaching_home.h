#ifndef LV_TEACHING_HOME_H
#define LV_TEACHING_HOME_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>
#include <rtthread.h>

typedef enum
{
    LV_TEACHING_FEATURE_WHITEBOARD = 0,
    LV_TEACHING_FEATURE_COURSEWARE,
    LV_TEACHING_FEATURE_SETTINGS,
    LV_TEACHING_FEATURE_TIMER,
    LV_TEACHING_FEATURE_QUIZ,
    LV_TEACHING_FEATURE_NONE
} lv_teaching_feature_id_t;

typedef enum
{
    LV_TEACHING_HOME_ACTION_OPEN = 0,
    LV_TEACHING_HOME_ACTION_OPEN_RECENT,
    LV_TEACHING_HOME_ACTION_QUICK_START,
    LV_TEACHING_HOME_ACTION_SHORTCUT_QRCODE,
    LV_TEACHING_HOME_ACTION_SHORTCUT_HELP,
    LV_TEACHING_HOME_ACTION_SHORTCUT_SLEEP
} lv_teaching_home_action_t;

typedef struct
{
    char recent_lesson[64];
    char network_name[32];
    char control_url[40];
    char control_net_mode[8];
    rt_uint8_t brightness_level;
    rt_bool_t network_connected;
} lv_teaching_home_status_t;

typedef void (*lv_teaching_home_action_cb_t)(lv_teaching_home_action_t action,
                                             lv_teaching_feature_id_t feature,
                                             void *user_data);

void lv_teaching_home_default_status(lv_teaching_home_status_t *status);
lv_obj_t *lv_teaching_home_create(lv_obj_t *parent,
                                  lv_coord_t width,
                                  lv_coord_t height,
                                  const lv_teaching_home_status_t *status,
                                  lv_teaching_home_action_cb_t action_cb,
                                  void *user_data);

void lv_teaching_home_update_status(lv_obj_t *home, const lv_teaching_home_status_t *status);
void lv_teaching_home_set_selected_feature(lv_obj_t *home, lv_teaching_feature_id_t feature);

#ifdef __cplusplus
}
#endif

#endif
