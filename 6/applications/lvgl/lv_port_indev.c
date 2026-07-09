
  /**
   * @file lv_port_indev_templ.c
   *
   */

  /*Copy this file as "lv_port_indev.c" and set this value to "1" to enable content*/
  #if 1

  /*********************
   *      INCLUDES
   *********************/
  #include "lv_port_indev.h"

  /*********************
   *      DEFINES
   *********************/

  /**********************
   *      TYPEDEFS
   **********************/

  /**********************
   *  STATIC PROTOTYPES
   **********************/
  static void touchpad_init(void);
  static void touchpad_read(lv_indev_drv_t * indev_drv, lv_indev_data_t * data);

  /**********************
   *  STATIC VARIABLES
   **********************/
  static lv_coord_t touchpad_x;
  static lv_coord_t touchpad_y;
  static lv_indev_state_t touchpad_state = LV_INDEV_STATE_REL;

  /**********************
   *      MACROS
   **********************/

  /**********************
   *   GLOBAL FUNCTIONS
   **********************/

  void lv_port_indev_init(void)
  {
      static lv_indev_drv_t indev_drv;

      touchpad_init();

      lv_indev_drv_init(&indev_drv);
      indev_drv.type = LV_INDEV_TYPE_POINTER;
      indev_drv.read_cb = touchpad_read;
      lv_indev_drv_register(&indev_drv);
  }

  void lv_port_indev_input(lv_coord_t x, lv_coord_t y, lv_indev_state_t state)
  {
      touchpad_x = x;
      touchpad_y = y;
      touchpad_state = state;
  }

  /**********************
   *   STATIC FUNCTIONS
   **********************/

  /*------------------
   * Touchpad
   * -----------------*/

  /*Initialize your touchpad*/
  static void touchpad_init(void)
  {
      touchpad_x = 0;
      touchpad_y = 0;
      touchpad_state = LV_INDEV_STATE_REL;
  }

  /*Will be called by the library to read the touchpad*/
  static void touchpad_read(lv_indev_drv_t * indev_drv, lv_indev_data_t * data)
  {
      (void)indev_drv;
      data->point.x = touchpad_x;
      data->point.y = touchpad_y;
      data->state = touchpad_state;
  }

  #else /*Enable this file at the top*/

  /*This dummy typedef exists purely to silence -Wpedantic.*/
  typedef int keep_pedantic_happy;
  #endif
