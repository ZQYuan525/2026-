/*
 * Teaching projection system demo entry.
 */

#include <lvgl.h>
#include "lv_teaching_app.h"
#include "lv_boot_video.h"
#include "ui_router.h"

int k230_uart_verify_start(void);

void lv_user_gui_init(void)
{
    lv_obj_t *scr = lv_scr_act();

    lv_obj_clean(scr);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0xF8FAFC), 0);

    ui_router_init(lv_teaching_app_create(scr, 800, 480));
    lv_boot_video_play(scr, 800, 480);
    k230_uart_verify_start();
}
