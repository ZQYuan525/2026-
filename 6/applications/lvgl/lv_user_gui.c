/*
 * Teaching projection system demo entry.
 */

#include <lvgl.h>
#include "lv_teaching_app.h"

void lv_user_gui_init(void)
{
    lv_obj_t *scr = lv_scr_act();

    lv_obj_clean(scr);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0xD9E2EC), 0);

    (void)lv_teaching_app_create(scr, 800, 480);
}
