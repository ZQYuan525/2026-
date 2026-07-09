#include "ui_router.h"
#include <rtthread.h>
#include <rtdevice.h>
#include <string.h>

#define UART_CMD_DEVICE_NAME "uart7"
#define UART_CMD_THREAD_STACK_SIZE 1024
#define UART_CMD_THREAD_PRIORITY 18
#define UART_CMD_THREAD_TICK 10
#define UART_CMD_LINE_MAX 160
#define UART_CMD_NET_PREFIX "DATA:NET:"
#define UART_CMD_WB_PREFIX "CMD:WB:"
#define UART_CMD_TIMER_PREFIX "CMD:TIMER:"
#define UART_CMD_QUIZ_PREFIX "DATA:QUIZ:"
#define UART_CMD_BRIGHTNESS_PREFIX "CMD:BRIGHTNESS:"

typedef struct
{
    const char *text;
    ui_page_t page;
} uart_cmd_page_map_t;

typedef struct
{
    const char *text;
    ui_timer_cmd_t cmd;
} uart_cmd_timer_map_t;

static const uart_cmd_page_map_t page_cmd_map[] =
{
    {"CMD:PAGE:HOME", UI_PAGE_HOME},
    {"CMD:PAGE:WHITEBOARD", UI_PAGE_WHITEBOARD},
    {"CMD:PAGE:LESSON", UI_PAGE_LESSON},
    {"CMD:PAGE:TIMER", UI_PAGE_TIMER},
    {"CMD:PAGE:QUIZ", UI_PAGE_QUIZ},
    {"CMD:PAGE:SETTING", UI_PAGE_SETTINGS},
    {"CMD:PAGE:SETTINGS", UI_PAGE_SETTINGS},
    {"CMD:PAGE:PREV", UI_PAGE_PREV},
    {"CMD:PAGE:NEXT", UI_PAGE_NEXT},
    {"CMD:PAGE:HOME_OPEN", UI_PAGE_HOME_OPEN},
    {"CMD:PAGE:HOME_PREV", UI_PAGE_HOME_PREV},
    {"CMD:PAGE:HOME_NEXT", UI_PAGE_HOME_NEXT}
};

static const uart_cmd_timer_map_t timer_cmd_map[] =
{
    {"START", UI_TIMER_CMD_START},
    {"PAUSE", UI_TIMER_CMD_PAUSE},
    {"RESET", UI_TIMER_CMD_RESET}
};

static rt_device_t uart_cmd_dev;
static struct rt_semaphore uart_cmd_rx_sem;
static char uart_cmd_line[UART_CMD_LINE_MAX];
static rt_size_t uart_cmd_line_len;
static lv_quiz_data_t uart_cmd_quiz_data;

static rt_err_t uart_cmd_rx_ind(rt_device_t dev, rt_size_t size)
{
    RT_UNUSED(dev);
    RT_UNUSED(size);

    rt_sem_release(&uart_cmd_rx_sem);
    return RT_EOK;
}

static void uart_cmd_write(const char *text)
{
    if (uart_cmd_dev != RT_NULL && text != RT_NULL)
    {
        rt_device_write(uart_cmd_dev, 0, text, rt_strlen(text));
    }
}

static rt_bool_t uart_cmd_parse_page(const char *cmd, ui_page_t *page)
{
    rt_uint8_t i;

    if (cmd == RT_NULL || page == RT_NULL)
    {
        return RT_FALSE;
    }

    for (i = 0; i < sizeof(page_cmd_map) / sizeof(page_cmd_map[0]); i++)
    {
        if (rt_strcmp(cmd, page_cmd_map[i].text) == 0)
        {
            *page = page_cmd_map[i].page;
            return RT_TRUE;
        }
    }

    return RT_FALSE;
}

static rt_bool_t uart_cmd_parse_int(const char *text, rt_int32_t *value)
{
    rt_int32_t result = 0;

    if (text == RT_NULL || value == RT_NULL || *text == '\0')
    {
        return RT_FALSE;
    }

    while (*text != '\0')
    {
        if (*text < '0' || *text > '9')
        {
            return RT_FALSE;
        }

        result = result * 10 + (*text - '0');
        text++;
    }

    *value = result;
    return RT_TRUE;
}

static rt_bool_t uart_cmd_parse_hex_color(const char *text, rt_int32_t *value)
{
    rt_int32_t result = 0;
    rt_uint8_t i;

    if (text == RT_NULL || value == RT_NULL)
    {
        return RT_FALSE;
    }

    for (i = 0; i < 6; i++)
    {
        char ch = text[i];
        rt_int32_t nibble;

        if (ch >= '0' && ch <= '9')
        {
            nibble = ch - '0';
        }
        else if (ch >= 'A' && ch <= 'F')
        {
            nibble = ch - 'A' + 10;
        }
        else if (ch >= 'a' && ch <= 'f')
        {
            nibble = ch - 'a' + 10;
        }
        else
        {
            return RT_FALSE;
        }

        result = (result << 4) | nibble;
    }

    if (text[6] != '\0')
    {
        return RT_FALSE;
    }

    *value = result;
    return RT_TRUE;
}

static rt_bool_t uart_cmd_parse_whiteboard(const char *cmd,
                                           ui_whiteboard_cmd_t *whiteboard_cmd,
                                           rt_int32_t *value)
{
    const char *payload;

    if (rt_strncmp(cmd, UART_CMD_WB_PREFIX, rt_strlen(UART_CMD_WB_PREFIX)) != 0)
    {
        return RT_FALSE;
    }

    payload = cmd + rt_strlen(UART_CMD_WB_PREFIX);
    *value = 0;

    if (rt_strcmp(payload, "OPEN") == 0)
    {
        *whiteboard_cmd = UI_WHITEBOARD_CMD_OPEN;
        return RT_TRUE;
    }

    if (rt_strcmp(payload, "PEN") == 0)
    {
        *whiteboard_cmd = UI_WHITEBOARD_CMD_PEN;
        return RT_TRUE;
    }

    if (rt_strcmp(payload, "ERASER") == 0)
    {
        *whiteboard_cmd = UI_WHITEBOARD_CMD_ERASER;
        return RT_TRUE;
    }

    if (rt_strcmp(payload, "CLEAR") == 0)
    {
        *whiteboard_cmd = UI_WHITEBOARD_CMD_CLEAR;
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "PEN_WIDTH:", 10) == 0 &&
        uart_cmd_parse_int(payload + 10, value) == RT_TRUE)
    {
        *whiteboard_cmd = UI_WHITEBOARD_CMD_PEN_WIDTH;
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "ERASER_WIDTH:", 13) == 0 &&
        uart_cmd_parse_int(payload + 13, value) == RT_TRUE)
    {
        *whiteboard_cmd = UI_WHITEBOARD_CMD_ERASER_WIDTH;
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "COLOR:", 6) == 0 &&
        uart_cmd_parse_hex_color(payload + 6, value) == RT_TRUE)
    {
        *whiteboard_cmd = UI_WHITEBOARD_CMD_PEN_COLOR;
        return RT_TRUE;
    }

    return RT_FALSE;
}

static rt_bool_t uart_cmd_parse_whiteboard_draw(char *cmd,
                                                ui_whiteboard_draw_type_t *type,
                                                rt_int16_t *x,
                                                rt_int16_t *y)
{
    char *payload;
    char *x_text;
    char *y_text;
    char *split;
    rt_int32_t x_value;
    rt_int32_t y_value;

    if (rt_strncmp(cmd, UART_CMD_WB_PREFIX, rt_strlen(UART_CMD_WB_PREFIX)) != 0)
    {
        return RT_FALSE;
    }

    payload = cmd + rt_strlen(UART_CMD_WB_PREFIX);
    if ((payload[0] != 'B' && payload[0] != 'M' && payload[0] != 'E') || payload[1] != ':')
    {
        return RT_FALSE;
    }

    x_text = payload + 2;
    split = strchr(x_text, ':');
    if (split == RT_NULL)
    {
        return RT_FALSE;
    }

    *split = '\0';
    y_text = split + 1;
    if (uart_cmd_parse_int(x_text, &x_value) == RT_FALSE ||
        uart_cmd_parse_int(y_text, &y_value) == RT_FALSE)
    {
        return RT_FALSE;
    }

    if (x_value > 32767 || y_value > 32767)
    {
        return RT_FALSE;
    }

    if (payload[0] == 'B')
    {
        *type = UI_WHITEBOARD_DRAW_BEGIN;
    }
    else if (payload[0] == 'M')
    {
        *type = UI_WHITEBOARD_DRAW_MOVE;
    }
    else
    {
        *type = UI_WHITEBOARD_DRAW_END;
    }

    *x = (rt_int16_t)x_value;
    *y = (rt_int16_t)y_value;
    return RT_TRUE;
}

static rt_bool_t uart_cmd_parse_timer(const char *cmd, ui_timer_cmd_t *timer_cmd, rt_int32_t *value)
{
    const char *payload;

    if (rt_strncmp(cmd, UART_CMD_TIMER_PREFIX, rt_strlen(UART_CMD_TIMER_PREFIX)) != 0)
    {
        return RT_FALSE;
    }

    payload = cmd + rt_strlen(UART_CMD_TIMER_PREFIX);
    *value = 0;

    for (rt_uint8_t i = 0; i < sizeof(timer_cmd_map) / sizeof(timer_cmd_map[0]); i++)
    {
        if (rt_strcmp(payload, timer_cmd_map[i].text) == 0)
        {
            *timer_cmd = timer_cmd_map[i].cmd;
            return RT_TRUE;
        }
    }

    if (rt_strncmp(payload, "ADJUST:", 7) == 0)
    {
        const char *number = payload + 7;
        rt_int32_t sign = 1;

        if (*number == '-')
        {
            sign = -1;
            number++;
        }
        else if (*number == '+')
        {
            number++;
        }

        if (uart_cmd_parse_int(number, value) == RT_FALSE)
        {
            return RT_FALSE;
        }

        *value *= sign;
        *timer_cmd = UI_TIMER_CMD_ADJUST;
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "SET:", 4) == 0 &&
        uart_cmd_parse_int(payload + 4, value) == RT_TRUE)
    {
        *timer_cmd = UI_TIMER_CMD_SET_DURATION;
        return RT_TRUE;
    }

    return RT_FALSE;
}

static rt_bool_t uart_cmd_parse_brightness(const char *cmd, rt_uint8_t *level)
{
    const char *payload;
    rt_int32_t value;

    if (level == RT_NULL ||
        rt_strncmp(cmd, UART_CMD_BRIGHTNESS_PREFIX, rt_strlen(UART_CMD_BRIGHTNESS_PREFIX)) != 0)
    {
        return RT_FALSE;
    }

    payload = cmd + rt_strlen(UART_CMD_BRIGHTNESS_PREFIX);
    if (rt_strncmp(payload, "SET:", 4) != 0 ||
        uart_cmd_parse_int(payload + 4, &value) == RT_FALSE)
    {
        return RT_FALSE;
    }

    if (value > 10)
    {
        value = 10;
    }
    *level = (rt_uint8_t)value;
    return RT_TRUE;
}

static rt_bool_t uart_cmd_parse_net_data(char *line)
{
    char *payload;
    char *comma;
    char *connected_text;
    rt_bool_t connected = RT_FALSE;

    if (rt_strncmp(line, UART_CMD_NET_PREFIX, rt_strlen(UART_CMD_NET_PREFIX)) != 0)
    {
        return RT_FALSE;
    }

    payload = line + rt_strlen(UART_CMD_NET_PREFIX);
    comma = strchr(payload, ',');
    if (comma == RT_NULL || comma == payload || comma[1] == '\0')
    {
        return RT_TRUE;
    }

    *comma = '\0';
    connected_text = strchr(comma + 1, ',');
    if (connected_text != RT_NULL)
    {
        *connected_text = '\0';
        connected_text++;
        connected = (rt_strcmp(connected_text, "1") == 0 ||
                     rt_strcmp(connected_text, "CONNECTED") == 0 ||
                     rt_strcmp(connected_text, "connected") == 0) ? RT_TRUE : RT_FALSE;
    }

    ui_router_update_network(payload, comma + 1, connected);
    return RT_TRUE;
}

static void uart_cmd_copy_text(char *dst, rt_size_t dst_size, const char *src)
{
    if (dst == RT_NULL || dst_size == 0)
    {
        return;
    }

    if (src == RT_NULL)
    {
        dst[0] = '\0';
        return;
    }

    rt_strncpy(dst, src, dst_size - 1);
    dst[dst_size - 1] = '\0';
}

static rt_bool_t uart_cmd_parse_quiz_result(char *payload)
{
    char *answer;
    char *counts[4];
    rt_uint8_t i;

    answer = payload;
    counts[0] = strchr(answer, ':');
    if (counts[0] == RT_NULL)
    {
        return RT_FALSE;
    }
    *counts[0] = '\0';
    counts[0]++;

    for (i = 1; i < 4; i++)
    {
        counts[i] = strchr(counts[i - 1], ':');
        if (counts[i] == RT_NULL)
        {
            return RT_FALSE;
        }
        *counts[i] = '\0';
        counts[i]++;
    }

    uart_cmd_copy_text(uart_cmd_quiz_data.answer,
                       sizeof(uart_cmd_quiz_data.answer),
                       answer);
    for (i = 0; i < 4; i++)
    {
        rt_int32_t value = 0;
        if (uart_cmd_parse_int(counts[i], &value) == RT_FALSE)
        {
            return RT_FALSE;
        }
        uart_cmd_quiz_data.counts[i] = value;
    }

    uart_cmd_quiz_data.active = RT_TRUE;
    uart_cmd_quiz_data.show_result = RT_TRUE;
    ui_request_quiz_update(&uart_cmd_quiz_data, RT_TRUE);
    return RT_TRUE;
}

static rt_bool_t uart_cmd_parse_quiz_data(char *line)
{
    char *payload;

    if (rt_strncmp(line, UART_CMD_QUIZ_PREFIX, rt_strlen(UART_CMD_QUIZ_PREFIX)) != 0)
    {
        return RT_FALSE;
    }

    payload = line + rt_strlen(UART_CMD_QUIZ_PREFIX);
    if (rt_strncmp(payload, "BEGIN:", 6) == 0)
    {
        char *id_text = payload + 6;
        char *duration_text = strchr(id_text, ':');
        rt_int32_t id = 0;
        rt_int32_t duration = 0;

        if (duration_text == RT_NULL)
        {
            return RT_TRUE;
        }
        *duration_text = '\0';
        duration_text++;
        if (uart_cmd_parse_int(id_text, &id) == RT_TRUE)
        {
            uart_cmd_quiz_data.id = (rt_uint32_t)id;
        }
        if (uart_cmd_parse_int(duration_text, &duration) == RT_TRUE)
        {
            uart_cmd_quiz_data.remaining_sec = duration;
        }
        uart_cmd_quiz_data.active = RT_TRUE;
        uart_cmd_quiz_data.show_result = RT_FALSE;
        memset(uart_cmd_quiz_data.counts, 0, sizeof(uart_cmd_quiz_data.counts));
        uart_cmd_quiz_data.answer[0] = '\0';
        ui_request_quiz_update(&uart_cmd_quiz_data, RT_FALSE);
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "TITLE:", 6) == 0)
    {
        uart_cmd_copy_text(uart_cmd_quiz_data.title,
                           sizeof(uart_cmd_quiz_data.title),
                           payload + 6);
        ui_request_quiz_update(&uart_cmd_quiz_data, RT_FALSE);
        return RT_TRUE;
    }

    if (payload[0] >= 'A' && payload[0] <= 'D' && payload[1] == ':')
    {
        uart_cmd_copy_text(uart_cmd_quiz_data.options[payload[0] - 'A'],
                           sizeof(uart_cmd_quiz_data.options[0]),
                           payload + 2);
        ui_request_quiz_update(&uart_cmd_quiz_data, RT_FALSE);
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "ANSWER:", 7) == 0)
    {
        uart_cmd_copy_text(uart_cmd_quiz_data.answer,
                           sizeof(uart_cmd_quiz_data.answer),
                           payload + 7);
        ui_request_quiz_update(&uart_cmd_quiz_data, RT_FALSE);
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "TIME:", 5) == 0)
    {
        rt_int32_t remaining = 0;
        if (uart_cmd_parse_int(payload + 5, &remaining) == RT_TRUE)
        {
            uart_cmd_quiz_data.remaining_sec = remaining;
            ui_request_quiz_update(&uart_cmd_quiz_data, RT_FALSE);
        }
        return RT_TRUE;
    }

    if (rt_strncmp(payload, "RESULT:", 7) == 0)
    {
        return uart_cmd_parse_quiz_result(payload + 7);
    }

    if (rt_strcmp(payload, "CLEAR") == 0)
    {
        memset(&uart_cmd_quiz_data, 0, sizeof(uart_cmd_quiz_data));
        ui_request_quiz_update(&uart_cmd_quiz_data, RT_FALSE);
        return RT_TRUE;
    }

    return RT_TRUE;
}

static void uart_cmd_write_status_ack(const char *prefix)
{
    ui_status_t status;
    char ack[128];

    ui_router_get_status(&status);
    rt_snprintf(ack,
                sizeof(ack),
                "%s;PAGE=%s;HOME=%d/%d;COURSE=%d/%d;TIMER=%s,%d,%d\r\n",
                prefix,
                status.page_name,
                (int)status.home_current,
                (int)status.home_total,
                (int)status.courseware_current_page,
                (int)status.courseware_total_pages,
                status.timer_state_name,
                (int)status.timer_remaining_sec,
                (int)status.timer_duration_sec);
    uart_cmd_write(ack);
}

static void uart_cmd_handle_line(char *line)
{
    ui_page_t page;
    ui_whiteboard_cmd_t whiteboard_cmd;
    rt_int32_t whiteboard_value;
    ui_whiteboard_draw_type_t draw_type;
    rt_int16_t draw_x;
    rt_int16_t draw_y;
    ui_timer_cmd_t timer_cmd;
    rt_int32_t timer_value;
    rt_uint8_t brightness_level;

    if (uart_cmd_parse_net_data(line) == RT_TRUE)
    {
        return;
    }

    if (uart_cmd_parse_quiz_data(line) == RT_TRUE)
    {
        return;
    }

    if (rt_strcmp(line, "CMD:STATUS") == 0)
    {
        uart_cmd_write_status_ack("ACK:STATUS");
        return;
    }

    if (uart_cmd_parse_page(line, &page) == RT_TRUE)
    {
        ui_request_switch_page(page);
        rt_thread_mdelay(30);
        uart_cmd_write_status_ack("ACK:PAGE");
    }
    else if (uart_cmd_parse_whiteboard_draw(line, &draw_type, &draw_x, &draw_y) == RT_TRUE)
    {
        ui_request_whiteboard_draw(draw_type, draw_x, draw_y);
        uart_cmd_write("ACK:WB:DRAW\r\n");
    }
    else if (uart_cmd_parse_whiteboard(line, &whiteboard_cmd, &whiteboard_value) == RT_TRUE)
    {
        ui_request_whiteboard_cmd(whiteboard_cmd, whiteboard_value);
        rt_thread_mdelay(30);
        uart_cmd_write_status_ack("ACK:WB");
    }
    else if (uart_cmd_parse_timer(line, &timer_cmd, &timer_value) == RT_TRUE)
    {
        ui_request_timer_cmd(timer_cmd, timer_value);
        rt_thread_mdelay(30);
        uart_cmd_write_status_ack("ACK:TIMER");
    }
    else if (uart_cmd_parse_brightness(line, &brightness_level) == RT_TRUE)
    {
        ui_request_brightness_level(brightness_level);
        rt_thread_mdelay(30);
        uart_cmd_write_status_ack("ACK:BRIGHTNESS");
    }
    else
    {
        uart_cmd_write("ERR:UNKNOWN_CMD\r\n");
    }
}

static void uart_cmd_push_char(char ch)
{
    if (ch == '\r' || ch == '\n')
    {
        uart_cmd_line[uart_cmd_line_len] = '\0';
        if (uart_cmd_line_len > 0)
        {
            uart_cmd_handle_line(uart_cmd_line);
        }
        uart_cmd_line_len = 0;
        return;
    }

    if (uart_cmd_line_len >= sizeof(uart_cmd_line) - 1)
    {
        uart_cmd_line_len = 0;
        uart_cmd_write("ERR:UNKNOWN_CMD\r\n");
        return;
    }

    uart_cmd_line[uart_cmd_line_len++] = ch;
    uart_cmd_line[uart_cmd_line_len] = '\0';
}

static void uart_cmd_thread_entry(void *parameter)
{
    char ch;

    RT_UNUSED(parameter);

    while (1)
    {
        while (rt_device_read(uart_cmd_dev, 0, &ch, 1) == 1)
        {
            uart_cmd_push_char(ch);
        }

        rt_sem_take(&uart_cmd_rx_sem, RT_WAITING_FOREVER);
    }
}

static int uart_cmd_init(void)
{
    rt_thread_t tid;

    uart_cmd_dev = rt_device_find(UART_CMD_DEVICE_NAME);
    if (uart_cmd_dev == RT_NULL)
    {
        rt_kprintf("uart_cmd: %s not found\r\n", UART_CMD_DEVICE_NAME);
        return -RT_ERROR;
    }

    rt_sem_init(&uart_cmd_rx_sem, "ucmdrx", 0, RT_IPC_FLAG_FIFO);
    rt_device_open(uart_cmd_dev, RT_DEVICE_FLAG_INT_RX);
    rt_device_set_rx_indicate(uart_cmd_dev, uart_cmd_rx_ind);

    tid = rt_thread_create("uartcmd",
                           uart_cmd_thread_entry,
                           RT_NULL,
                           UART_CMD_THREAD_STACK_SIZE,
                           UART_CMD_THREAD_PRIORITY,
                           UART_CMD_THREAD_TICK);
    if (tid == RT_NULL)
    {
        return -RT_ERROR;
    }

    rt_thread_startup(tid);
    return RT_EOK;
}
INIT_APP_EXPORT(uart_cmd_init);
