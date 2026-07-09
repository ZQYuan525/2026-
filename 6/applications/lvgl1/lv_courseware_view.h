#ifndef LV_COURSEWARE_VIEW_H
#define LV_COURSEWARE_VIEW_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>

lv_obj_t *lv_courseware_view_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height);
void lv_courseware_view_prev(lv_obj_t *courseware);
void lv_courseware_view_next(lv_obj_t *courseware);
rt_bool_t lv_courseware_view_get_page(lv_obj_t *courseware, rt_int32_t *current_page, rt_int32_t *total_pages);

#ifdef __cplusplus
}
#endif

#endif
