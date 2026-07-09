
  /**
   * @file lv_port_disp.c
   */

  #if 1

  /*********************
   *      INCLUDES
   *********************/
  #include "lv_port_disp.h"
  #include <lvgl.h>
  #include <rtthread.h>
  #include <rtdevice.h>
  #include <string.h>

  /*********************
   *      DEFINES
   *********************/
  #ifndef MY_DISP_HOR_RES
  #define MY_DISP_HOR_RES    800
  #endif

  #ifndef MY_DISP_VER_RES
  #define MY_DISP_VER_RES    480
  #endif

  #ifndef LVGL_DRAW_BUF_LINES
  #define LVGL_DRAW_BUF_LINES 10
  #endif

  /**********************
   *  STATIC PROTOTYPES
   **********************/
  static void disp_init(void);
  static void disp_flush(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t
  *color_p);
  static void disp_accumulate_area(const lv_area_t *area);
  static void disp_reset_dirty_area(void);

  /**********************
   *  STATIC VARIABLES
   **********************/
  static rt_device_t lcd_dev = RT_NULL;
  static struct rt_device_graphic_info lcd_info;
  static lv_disp_draw_buf_t draw_buf_dsc;
  static lv_color_t draw_buf_1[MY_DISP_HOR_RES * LVGL_DRAW_BUF_LINES];
  static rt_bool_t disp_flush_enabled = RT_TRUE;
  static rt_bool_t dirty_valid = RT_FALSE;
  static struct rt_device_rect_info dirty_rect;

  /**********************
   *   GLOBAL FUNCTIONS
   **********************/
  void lv_port_disp_init(void)
  {
      static lv_disp_drv_t disp_drv;

      disp_init();

      lv_disp_draw_buf_init(&draw_buf_dsc,
                            draw_buf_1,
                            RT_NULL,
                            lcd_info.width * LVGL_DRAW_BUF_LINES);

      lv_disp_drv_init(&disp_drv);
      disp_drv.hor_res = lcd_info.width;
      disp_drv.ver_res = lcd_info.height;
      disp_drv.flush_cb = disp_flush;
      disp_drv.draw_buf = &draw_buf_dsc;

      lv_disp_drv_register(&disp_drv);
  }

  void disp_enable_update(void)
  {
      disp_flush_enabled = RT_TRUE;
  }

  void disp_disable_update(void)
  {
      disp_flush_enabled = RT_FALSE;
  }

  /**********************
   *   STATIC FUNCTIONS
   **********************/
  static void disp_init(void)
  {
      rt_err_t err;

      lcd_dev = rt_device_find("lcd");
      RT_ASSERT(lcd_dev != RT_NULL);

      err = rt_device_open(lcd_dev, RT_DEVICE_FLAG_RDWR);
      RT_ASSERT(err == RT_EOK);

      err = rt_device_control(lcd_dev, RTGRAPHIC_CTRL_GET_INFO, &lcd_info);
      RT_ASSERT(err == RT_EOK);

      RT_ASSERT(lcd_info.framebuffer != RT_NULL);
      RT_ASSERT(lcd_info.width == MY_DISP_HOR_RES);
      RT_ASSERT(lcd_info.height == MY_DISP_VER_RES);
      RT_ASSERT(lcd_info.bits_per_pixel == 16);
  }

  static void disp_accumulate_area(const lv_area_t *area)
  {
      rt_int32_t x1;
      rt_int32_t y1;
      rt_int32_t x2;
      rt_int32_t y2;

      if (!dirty_valid)
      {
          dirty_rect.x = (rt_uint16_t)area->x1;
          dirty_rect.y = (rt_uint16_t)area->y1;
          dirty_rect.width = (rt_uint16_t)(area->x2 - area->x1 + 1);
          dirty_rect.height = (rt_uint16_t)(area->y2 - area->y1 + 1);
          dirty_valid = RT_TRUE;
          return;
      }

      x1 = dirty_rect.x < area->x1 ? dirty_rect.x : area->x1;
      y1 = dirty_rect.y < area->y1 ? dirty_rect.y : area->y1;
      x2 = (dirty_rect.x + dirty_rect.width - 1) > area->x2 ? (dirty_rect.x +
  dirty_rect.width - 1) : area->x2;
      y2 = (dirty_rect.y + dirty_rect.height - 1) > area->y2 ? (dirty_rect.y +
  dirty_rect.height - 1) : area->y2;

      dirty_rect.x = (rt_uint16_t)x1;
      dirty_rect.y = (rt_uint16_t)y1;
      dirty_rect.width = (rt_uint16_t)(x2 - x1 + 1);
      dirty_rect.height = (rt_uint16_t)(y2 - y1 + 1);
  }

  static void disp_reset_dirty_area(void)
  {
      dirty_valid = RT_FALSE;
      memset(&dirty_rect, 0, sizeof(dirty_rect));
  }

  static void disp_flush(lv_disp_drv_t *disp_drv, const lv_area_t *area, lv_color_t
  *color_p)
  {
      lv_color_t *fb = (lv_color_t *)lcd_info.framebuffer;
      rt_uint16_t width;
      rt_uint16_t height;
      rt_uint16_t y;
      rt_err_t err;

      width = (rt_uint16_t)(area->x2 - area->x1 + 1);
      height = (rt_uint16_t)(area->y2 - area->y1 + 1);

      for (y = 0; y < height; y++)
      {
          memcpy(&fb[(area->y1 + y) * lcd_info.width + area->x1],
                 color_p,
                 width * sizeof(lv_color_t));
          color_p += width;
      }

      disp_accumulate_area(area);

      if (lv_disp_flush_is_last(disp_drv))
      {
          if (disp_flush_enabled == RT_TRUE && dirty_valid == RT_TRUE)
          {
              err = rt_device_control(lcd_dev, RTGRAPHIC_CTRL_RECT_UPDATE, &dirty_rect);
              RT_ASSERT(err == RT_EOK);
          }

          disp_reset_dirty_area();
      }

      lv_disp_flush_ready(disp_drv);
  }

  #else

  typedef int keep_pedantic_happy;

  #endif
