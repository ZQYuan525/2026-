#include "ui_router.h"
#include "lv_teaching_app.h"
#include <rthw.h>
#include <rtthread.h>
#include <string.h>

#define UI_WHITEBOARD_DRAW_QUEUE_SIZE 64
#define UI_WHITEBOARD_DRAW_BATCH_MAX  24

typedef struct
{
    ui_whiteboard_draw_type_t type;
    rt_int16_t x;
    rt_int16_t y;
} ui_whiteboard_draw_event_t;

static lv_obj_t *ui_app;
static volatile rt_bool_t ui_switch_pending = RT_FALSE;
static volatile ui_page_t ui_pending_page = UI_PAGE_HOME;
static ui_page_t ui_current_page = UI_PAGE_HOME;
static volatile rt_bool_t ui_network_pending = RT_FALSE;
static volatile rt_bool_t ui_pending_net_connected = RT_FALSE;
static volatile rt_bool_t ui_whiteboard_pending = RT_FALSE;
static volatile ui_whiteboard_cmd_t ui_pending_whiteboard_cmd = UI_WHITEBOARD_CMD_NONE;
static volatile rt_int32_t ui_pending_whiteboard_value = 0;
static volatile rt_bool_t ui_timer_pending = RT_FALSE;
static volatile ui_timer_cmd_t ui_pending_timer_cmd = UI_TIMER_CMD_START;
static volatile rt_int32_t ui_pending_timer_value = 0;
static volatile rt_bool_t ui_quiz_pending = RT_FALSE;
static volatile rt_bool_t ui_pending_quiz_open = RT_FALSE;
static lv_quiz_data_t ui_pending_quiz_data;
static volatile rt_bool_t ui_brightness_pending = RT_FALSE;
static volatile rt_uint8_t ui_pending_brightness_level = 10;
static rt_int32_t ui_courseware_current_page = 0;
static rt_int32_t ui_courseware_total_pages = 0;
static char ui_timer_state_name[12] = "READY";
static rt_int32_t ui_timer_remaining_sec = 0;
static rt_int32_t ui_timer_duration_sec = 0;
static rt_uint8_t ui_home_feature_index = 0;
static volatile rt_uint8_t ui_whiteboard_draw_head = 0;
static volatile rt_uint8_t ui_whiteboard_draw_tail = 0;
static ui_whiteboard_draw_event_t ui_whiteboard_draw_queue[UI_WHITEBOARD_DRAW_QUEUE_SIZE];
static char ui_pending_net_mode[8] = "AP";
static char ui_pending_net_ip[16] = "192.168.4.1";

static const lv_teaching_feature_id_t ui_home_features[] =
{
    LV_TEACHING_FEATURE_WHITEBOARD,
    LV_TEACHING_FEATURE_COURSEWARE,
    LV_TEACHING_FEATURE_TIMER,
    LV_TEACHING_FEATURE_QUIZ,
    LV_TEACHING_FEATURE_SETTINGS
};

static const char *ui_router_page_name(ui_page_t page)
{
    switch (page)
    {
    case UI_PAGE_HOME:
        return "HOME";
    case UI_PAGE_WHITEBOARD:
        return "WHITEBOARD";
    case UI_PAGE_LESSON:
        return "LESSON";
    case UI_PAGE_TIMER:
        return "TIMER";
    case UI_PAGE_QUIZ:
        return "QUIZ";
    case UI_PAGE_SETTINGS:
        return "SETTINGS";
    default:
        return "UNKNOWN";
    }
}

static ui_page_t ui_router_feature_page(lv_teaching_feature_id_t feature)
{
    switch (feature)
    {
    case LV_TEACHING_FEATURE_WHITEBOARD:
        return UI_PAGE_WHITEBOARD;
    case LV_TEACHING_FEATURE_COURSEWARE:
        return UI_PAGE_LESSON;
    case LV_TEACHING_FEATURE_TIMER:
        return UI_PAGE_TIMER;
    case LV_TEACHING_FEATURE_QUIZ:
        return UI_PAGE_QUIZ;
    case LV_TEACHING_FEATURE_SETTINGS:
        return UI_PAGE_SETTINGS;
    default:
        return UI_PAGE_HOME;
    }
}

static void ui_router_set_home_feature(lv_teaching_feature_id_t feature)
{
    rt_uint8_t i;

    for (i = 0; i < sizeof(ui_home_features) / sizeof(ui_home_features[0]); i++)
    {
        if (ui_home_features[i] == feature)
        {
            ui_home_feature_index = i;
            lv_teaching_app_set_selected_feature(ui_app, feature);
            return;
        }
    }
}

static lv_teaching_feature_id_t ui_router_step_home_feature(rt_int8_t delta)
{
    rt_int16_t index;
    rt_int16_t count = (rt_int16_t)(sizeof(ui_home_features) / sizeof(ui_home_features[0]));

    index = (rt_int16_t)ui_home_feature_index + delta;
    if (index < 0)
    {
        index = count - 1;
    }
    else if (index >= count)
    {
        index = 0;
    }

    ui_home_feature_index = (rt_uint8_t)index;
    return ui_home_features[ui_home_feature_index];
}

static lv_teaching_feature_id_t ui_router_current_home_feature(void)
{
    if (ui_home_feature_index >= sizeof(ui_home_features) / sizeof(ui_home_features[0]))
    {
        ui_home_feature_index = 0;
    }

    return ui_home_features[ui_home_feature_index];
}

static rt_bool_t ui_router_pop_whiteboard_draw(ui_whiteboard_draw_event_t *event)
{
    rt_base_t level;

    if (event == RT_NULL)
    {
        return RT_FALSE;
    }

    level = rt_hw_interrupt_disable();
    if (ui_whiteboard_draw_tail == ui_whiteboard_draw_head)
    {
        rt_hw_interrupt_enable(level);
        return RT_FALSE;
    }

    *event = ui_whiteboard_draw_queue[ui_whiteboard_draw_tail];
    ui_whiteboard_draw_tail = (rt_uint8_t)((ui_whiteboard_draw_tail + 1) % UI_WHITEBOARD_DRAW_QUEUE_SIZE);
    rt_hw_interrupt_enable(level);
    return RT_TRUE;
}

static lv_whiteboard_draw_type_t ui_router_to_lv_whiteboard_draw_type(ui_whiteboard_draw_type_t type)
{
    switch (type)
    {
    case UI_WHITEBOARD_DRAW_BEGIN:
        return LV_WHITEBOARD_DRAW_BEGIN;

    case UI_WHITEBOARD_DRAW_MOVE:
        return LV_WHITEBOARD_DRAW_MOVE;

    case UI_WHITEBOARD_DRAW_END:
        return LV_WHITEBOARD_DRAW_END;

    default:
        return LV_WHITEBOARD_DRAW_END;
    }
}

static lv_teaching_timer_cmd_t ui_router_to_lv_timer_cmd(ui_timer_cmd_t cmd)
{
    switch (cmd)
    {
    case UI_TIMER_CMD_PAUSE:
        return LV_TEACHING_TIMER_CMD_PAUSE;

    case UI_TIMER_CMD_RESET:
        return LV_TEACHING_TIMER_CMD_RESET;

    case UI_TIMER_CMD_ADJUST:
        return LV_TEACHING_TIMER_CMD_ADJUST;

    case UI_TIMER_CMD_SET_DURATION:
        return LV_TEACHING_TIMER_CMD_SET_DURATION;

    case UI_TIMER_CMD_START:
    default:
        return LV_TEACHING_TIMER_CMD_START;
    }
}

static void ui_router_refresh_status_cache(void)
{
    lv_teaching_timer_status_t timer_status;
    rt_int32_t courseware_current_page = 0;
    rt_int32_t courseware_total_pages = 0;
    rt_base_t level;

    if (ui_app == RT_NULL)
    {
        return;
    }

    if (ui_current_page == UI_PAGE_LESSON)
    {
        (void)lv_teaching_app_get_courseware_page(ui_app,
                                                  &courseware_current_page,
                                                  &courseware_total_pages);
    }

    level = rt_hw_interrupt_disable();
    ui_courseware_current_page = courseware_current_page;
    ui_courseware_total_pages = courseware_total_pages;
    rt_hw_interrupt_enable(level);

    if (lv_teaching_app_get_timer_status(ui_app, &timer_status) == RT_FALSE)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    rt_strncpy(ui_timer_state_name, timer_status.state_name, sizeof(ui_timer_state_name) - 1);
    ui_timer_state_name[sizeof(ui_timer_state_name) - 1] = '\0';
    ui_timer_remaining_sec = timer_status.remaining_sec;
    ui_timer_duration_sec = timer_status.duration_sec;
    rt_hw_interrupt_enable(level);
}

static void ui_router_timer_cb(lv_timer_t *timer)
{
    ui_page_t page;
    ui_whiteboard_cmd_t whiteboard_cmd;
    rt_int32_t whiteboard_value;
    ui_timer_cmd_t timer_cmd;
    rt_int32_t timer_value;
    lv_quiz_data_t quiz_data;
    rt_bool_t quiz_open;
    rt_uint8_t brightness_level;
    ui_whiteboard_draw_event_t draw_event;
    rt_uint8_t draw_count = 0;
    char mode[sizeof(ui_pending_net_mode)];
    char ip[sizeof(ui_pending_net_ip)];
    rt_bool_t connected;

    RT_UNUSED(timer);

    if (ui_network_pending == RT_TRUE)
    {
        rt_base_t level = rt_hw_interrupt_disable();
        rt_strncpy(mode, ui_pending_net_mode, sizeof(mode) - 1);
        mode[sizeof(mode) - 1] = '\0';
        rt_strncpy(ip, ui_pending_net_ip, sizeof(ip) - 1);
        ip[sizeof(ip) - 1] = '\0';
        connected = ui_pending_net_connected;
        ui_network_pending = RT_FALSE;
        rt_hw_interrupt_enable(level);

        lv_teaching_app_set_control_net(ui_app, mode, ip, connected);
    }

    if (ui_whiteboard_pending == RT_TRUE)
    {
        rt_base_t level = rt_hw_interrupt_disable();
        whiteboard_cmd = ui_pending_whiteboard_cmd;
        whiteboard_value = ui_pending_whiteboard_value;
        ui_whiteboard_pending = RT_FALSE;
        rt_hw_interrupt_enable(level);

        switch (whiteboard_cmd)
        {
        case UI_WHITEBOARD_CMD_OPEN:
            lv_teaching_app_open_feature(ui_app, LV_TEACHING_FEATURE_WHITEBOARD);
            ui_current_page = UI_PAGE_WHITEBOARD;
            break;

        case UI_WHITEBOARD_CMD_PEN:
            lv_teaching_app_whiteboard_set_tool(ui_app, LV_WHITEBOARD_TOOL_PEN);
            ui_current_page = UI_PAGE_WHITEBOARD;
            break;

        case UI_WHITEBOARD_CMD_ERASER:
            lv_teaching_app_whiteboard_set_tool(ui_app, LV_WHITEBOARD_TOOL_ERASER);
            ui_current_page = UI_PAGE_WHITEBOARD;
            break;

        case UI_WHITEBOARD_CMD_CLEAR:
            lv_teaching_app_whiteboard_clear(ui_app);
            ui_current_page = UI_PAGE_WHITEBOARD;
            break;

        case UI_WHITEBOARD_CMD_PEN_WIDTH:
            lv_teaching_app_whiteboard_set_pen_width(ui_app, (lv_coord_t)whiteboard_value);
            ui_current_page = UI_PAGE_WHITEBOARD;
            break;

        case UI_WHITEBOARD_CMD_ERASER_WIDTH:
            lv_teaching_app_whiteboard_set_eraser_width(ui_app, (lv_coord_t)whiteboard_value);
            ui_current_page = UI_PAGE_WHITEBOARD;
            break;

        case UI_WHITEBOARD_CMD_PEN_COLOR:
            lv_teaching_app_whiteboard_set_pen_color(ui_app, lv_color_hex((uint32_t)whiteboard_value));
            ui_current_page = UI_PAGE_WHITEBOARD;
            break;

        default:
            break;
        }
    }

    if (ui_timer_pending == RT_TRUE)
    {
        rt_base_t level = rt_hw_interrupt_disable();
        timer_cmd = ui_pending_timer_cmd;
        timer_value = ui_pending_timer_value;
        ui_timer_pending = RT_FALSE;
        rt_hw_interrupt_enable(level);

        lv_teaching_app_timer_control(ui_app, ui_router_to_lv_timer_cmd(timer_cmd), timer_value);
        ui_current_page = UI_PAGE_TIMER;
    }

    if (ui_quiz_pending == RT_TRUE)
    {
        rt_base_t level = rt_hw_interrupt_disable();
        memcpy(&quiz_data, &ui_pending_quiz_data, sizeof(quiz_data));
        quiz_open = ui_pending_quiz_open;
        ui_quiz_pending = RT_FALSE;
        rt_hw_interrupt_enable(level);

        lv_teaching_app_update_quiz(ui_app, &quiz_data);
        if (quiz_open == RT_TRUE)
        {
            lv_teaching_app_open_feature(ui_app, LV_TEACHING_FEATURE_QUIZ);
            ui_current_page = UI_PAGE_QUIZ;
        }
    }

    if (ui_brightness_pending == RT_TRUE)
    {
        rt_base_t level = rt_hw_interrupt_disable();
        brightness_level = ui_pending_brightness_level;
        ui_brightness_pending = RT_FALSE;
        rt_hw_interrupt_enable(level);

        lv_teaching_app_set_brightness(ui_app, brightness_level);
    }

    while (draw_count < UI_WHITEBOARD_DRAW_BATCH_MAX &&
           ui_router_pop_whiteboard_draw(&draw_event) == RT_TRUE)
    {
        lv_teaching_app_whiteboard_remote_draw(ui_app,
                                               ui_router_to_lv_whiteboard_draw_type(draw_event.type),
                                               (lv_coord_t)draw_event.x,
                                               (lv_coord_t)draw_event.y);
        ui_current_page = UI_PAGE_WHITEBOARD;
        draw_count++;
    }

    ui_router_refresh_status_cache();

    rt_base_t level = rt_hw_interrupt_disable();
    if (ui_switch_pending == RT_FALSE)
    {
        rt_hw_interrupt_enable(level);
        return;
    }

    page = ui_pending_page;
    ui_switch_pending = RT_FALSE;
    rt_hw_interrupt_enable(level);
    ui_switch_page(page);
    ui_router_refresh_status_cache();
}

void ui_router_init(lv_obj_t *app)
{
    ui_app = app;
    lv_timer_create(ui_router_timer_cb, 20, RT_NULL);
}

void ui_switch_page(ui_page_t page)
{
    if (ui_app == RT_NULL)
    {
        return;
    }

    switch (page)
    {
    case UI_PAGE_HOME:
        lv_teaching_app_show_home(ui_app);
        ui_current_page = UI_PAGE_HOME;
        break;

    case UI_PAGE_WHITEBOARD:
        ui_router_set_home_feature(LV_TEACHING_FEATURE_WHITEBOARD);
        lv_teaching_app_open_feature(ui_app, LV_TEACHING_FEATURE_WHITEBOARD);
        ui_current_page = UI_PAGE_WHITEBOARD;
        break;

    case UI_PAGE_LESSON:
        ui_router_set_home_feature(LV_TEACHING_FEATURE_COURSEWARE);
        lv_teaching_app_open_feature(ui_app, LV_TEACHING_FEATURE_COURSEWARE);
        ui_current_page = UI_PAGE_LESSON;
        break;

    case UI_PAGE_TIMER:
        ui_router_set_home_feature(LV_TEACHING_FEATURE_TIMER);
        lv_teaching_app_open_feature(ui_app, LV_TEACHING_FEATURE_TIMER);
        ui_current_page = UI_PAGE_TIMER;
        break;

    case UI_PAGE_QUIZ:
        ui_router_set_home_feature(LV_TEACHING_FEATURE_QUIZ);
        lv_teaching_app_open_feature(ui_app, LV_TEACHING_FEATURE_QUIZ);
        ui_current_page = UI_PAGE_QUIZ;
        break;

    case UI_PAGE_SETTINGS:
        ui_router_set_home_feature(LV_TEACHING_FEATURE_SETTINGS);
        lv_teaching_app_open_feature(ui_app, LV_TEACHING_FEATURE_SETTINGS);
        ui_current_page = UI_PAGE_SETTINGS;
        break;

    case UI_PAGE_PREV:
        lv_teaching_app_courseware_prev(ui_app);
        break;

    case UI_PAGE_NEXT:
        lv_teaching_app_courseware_next(ui_app);
        break;

    case UI_PAGE_HOME_OPEN:
        lv_teaching_app_open_feature(ui_app, ui_router_current_home_feature());
        ui_current_page = ui_router_feature_page(ui_router_current_home_feature());
        break;

    case UI_PAGE_HOME_PREV:
        lv_teaching_app_show_home_feature(ui_app, ui_router_step_home_feature(-1));
        ui_current_page = UI_PAGE_HOME;
        break;

    case UI_PAGE_HOME_NEXT:
        lv_teaching_app_show_home_feature(ui_app, ui_router_step_home_feature(1));
        ui_current_page = UI_PAGE_HOME;
        break;

    default:
        break;
    }
}

void ui_request_switch_page(ui_page_t page)
{
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    ui_pending_page = page;
    ui_switch_pending = RT_TRUE;
    rt_hw_interrupt_enable(level);
}

void ui_request_whiteboard_cmd(ui_whiteboard_cmd_t cmd, rt_int32_t value)
{
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    ui_pending_whiteboard_cmd = cmd;
    ui_pending_whiteboard_value = value;
    ui_whiteboard_pending = RT_TRUE;
    rt_hw_interrupt_enable(level);
}

rt_bool_t ui_request_whiteboard_draw(ui_whiteboard_draw_type_t type, rt_int16_t x, rt_int16_t y)
{
    rt_base_t level;
    rt_uint8_t next_head;

    level = rt_hw_interrupt_disable();
    next_head = (rt_uint8_t)((ui_whiteboard_draw_head + 1) % UI_WHITEBOARD_DRAW_QUEUE_SIZE);
    if (next_head == ui_whiteboard_draw_tail)
    {
        ui_whiteboard_draw_tail = (rt_uint8_t)((ui_whiteboard_draw_tail + 1) % UI_WHITEBOARD_DRAW_QUEUE_SIZE);
    }

    ui_whiteboard_draw_queue[ui_whiteboard_draw_head].type = type;
    ui_whiteboard_draw_queue[ui_whiteboard_draw_head].x = x;
    ui_whiteboard_draw_queue[ui_whiteboard_draw_head].y = y;
    ui_whiteboard_draw_head = next_head;
    rt_hw_interrupt_enable(level);

    return RT_TRUE;
}

void ui_request_timer_cmd(ui_timer_cmd_t cmd, rt_int32_t value)
{
    rt_base_t level;

    level = rt_hw_interrupt_disable();
    ui_pending_timer_cmd = cmd;
    ui_pending_timer_value = value;
    ui_timer_pending = RT_TRUE;
    rt_hw_interrupt_enable(level);
}

void ui_request_quiz_update(const lv_quiz_data_t *data, rt_bool_t open_page)
{
    rt_base_t level;

    if (data == RT_NULL)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    memcpy(&ui_pending_quiz_data, data, sizeof(ui_pending_quiz_data));
    ui_pending_quiz_open = open_page;
    ui_quiz_pending = RT_TRUE;
    rt_hw_interrupt_enable(level);
}

void ui_request_brightness_level(rt_uint8_t level)
{
    rt_base_t irq_level;

    if (level > 10)
    {
        level = 10;
    }

    irq_level = rt_hw_interrupt_disable();
    ui_pending_brightness_level = level;
    ui_brightness_pending = RT_TRUE;
    rt_hw_interrupt_enable(irq_level);
}

void ui_router_get_status(ui_status_t *status)
{
    rt_int32_t current_page = 0;
    rt_int32_t total_pages = 0;
    char timer_state_name[sizeof(ui_timer_state_name)];
    rt_int32_t timer_remaining_sec;
    rt_int32_t timer_duration_sec;
    rt_base_t level;

    if (status == RT_NULL)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    current_page = ui_courseware_current_page;
    total_pages = ui_courseware_total_pages;
    rt_strncpy(timer_state_name, ui_timer_state_name, sizeof(timer_state_name) - 1);
    timer_state_name[sizeof(timer_state_name) - 1] = '\0';
    timer_remaining_sec = ui_timer_remaining_sec;
    timer_duration_sec = ui_timer_duration_sec;
    rt_hw_interrupt_enable(level);

    status->page_name = ui_router_page_name(ui_current_page);
    status->home_current = (rt_int32_t)ui_home_feature_index + 1;
    status->home_total = (rt_int32_t)(sizeof(ui_home_features) / sizeof(ui_home_features[0]));
    status->courseware_current_page = current_page;
    status->courseware_total_pages = total_pages;
    rt_strncpy(status->timer_state_name, timer_state_name, sizeof(status->timer_state_name) - 1);
    status->timer_state_name[sizeof(status->timer_state_name) - 1] = '\0';
    status->timer_remaining_sec = timer_remaining_sec;
    status->timer_duration_sec = timer_duration_sec;
}

void ui_router_update_network(const char *mode, const char *ip, rt_bool_t connected)
{
    rt_base_t level;

    if (mode == RT_NULL || ip == RT_NULL)
    {
        return;
    }

    level = rt_hw_interrupt_disable();
    rt_strncpy(ui_pending_net_mode, mode, sizeof(ui_pending_net_mode) - 1);
    ui_pending_net_mode[sizeof(ui_pending_net_mode) - 1] = '\0';
    rt_strncpy(ui_pending_net_ip, ip, sizeof(ui_pending_net_ip) - 1);
    ui_pending_net_ip[sizeof(ui_pending_net_ip) - 1] = '\0';
    ui_pending_net_connected = connected;
    ui_network_pending = RT_TRUE;
    rt_hw_interrupt_enable(level);
}
