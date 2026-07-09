#ifndef LV_TEACHING_APP_H
#define LV_TEACHING_APP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>
#include "lv_teaching_home.h"

lv_obj_t *lv_teaching_app_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height);
void lv_teaching_app_show_home(lv_obj_t *app);
void lv_teaching_app_open_feature(lv_obj_t *app, lv_teaching_feature_id_t feature);
void lv_teaching_app_update_status(lv_obj_t *app, const lv_teaching_home_status_t *status);

#ifdef __cplusplus
}
#endif

#endif
