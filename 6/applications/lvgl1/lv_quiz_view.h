#ifndef LV_QUIZ_VIEW_H
#define LV_QUIZ_VIEW_H

#ifdef __cplusplus
extern "C" {
#endif

#include <lvgl.h>
#include <rtthread.h>

#define LV_QUIZ_TEXT_MAX        128
#define LV_QUIZ_OPTION_MAX      96

typedef struct
{
    rt_uint32_t id;
    char title[LV_QUIZ_TEXT_MAX];
    char options[4][LV_QUIZ_OPTION_MAX];
    char answer[4];
    rt_int32_t counts[4];
    rt_int32_t remaining_sec;
    rt_bool_t active;
    rt_bool_t show_result;
} lv_quiz_data_t;

lv_obj_t *lv_quiz_view_create(lv_obj_t *parent, lv_coord_t width, lv_coord_t height);
void lv_quiz_view_update(lv_obj_t *view, const lv_quiz_data_t *data);

#ifdef __cplusplus
}
#endif

#endif
