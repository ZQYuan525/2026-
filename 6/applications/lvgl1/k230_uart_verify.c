#include "ui_router.h"
#include <board.h>
#include <rtthread.h>
#include <rtdevice.h>
#include <string.h>

#define K230_UART_DEVICE_NAME "uart4"
#define K230_UART_THREAD_STACK_SIZE 1024
#define K230_UART_THREAD_PRIORITY 19
#define K230_UART_THREAD_TICK 10
#define K230_UART_LINE_MAX 64

static rt_device_t k230_uart_dev;
static struct rt_semaphore k230_uart_rx_sem;
static char k230_uart_line[K230_UART_LINE_MAX];
static rt_size_t k230_uart_line_len;
static rt_bool_t k230_uart_started;

static rt_bool_t k230_uart_poll_hw_char(char *ch)
{
    if (ch == RT_NULL)
    {
        return RT_FALSE;
    }

    if ((UART4->ISR & USART_ISR_RXNE_RXFNE) == 0U)
    {
        return RT_FALSE;
    }

    *ch = (char)(UART4->RDR & 0xFFU);
    return RT_TRUE;
}

static rt_err_t k230_uart_rx_ind(rt_device_t dev, rt_size_t size)
{
    RT_UNUSED(dev);
    RT_UNUSED(size);

    rt_sem_release(&k230_uart_rx_sem);
    return RT_EOK;
}

static void k230_uart_write(const char *text)
{
    if (k230_uart_dev != RT_NULL && text != RT_NULL)
    {
        rt_device_write(k230_uart_dev, 0, text, rt_strlen(text));
    }
}

static rt_bool_t k230_uart_match_token(const char *line, const char *token)
{
    if (line == RT_NULL || token == RT_NULL)
    {
        return RT_FALSE;
    }

    return rt_strstr(line, token) != RT_NULL ? RT_TRUE : RT_FALSE;
}

static rt_bool_t k230_parse_btn(const char *line, int *x, int *y)
{
    const char *p;
    int val;

    if (line == RT_NULL || x == RT_NULL || y == RT_NULL)
        return RT_FALSE;

    p = rt_strstr(line, "BTN:");
    if (p == RT_NULL)
        return RT_FALSE;

    p += 4;
    val = 0;
    while (*p >= '0' && *p <= '9')
        val = val * 10 + (*p++ - '0');
    *x = val;

    if (*p != ',')
        return RT_FALSE;
    p++;

    val = 0;
    while (*p >= '0' && *p <= '9')
        val = val * 10 + (*p++ - '0');
    *y = val;

    return RT_TRUE;
}

static ui_page_t k230_btn_to_page(int x, int y)
{
    /* 底部快捷栏区域 (y > 420) → 回主界面 */
    if (y > 420)
        return UI_PAGE_HOME;

    /* 主卡片实际位置: x=130~670, y=118~358, 放宽后:
       左侧空白 x < 200  → 轮播上一个
       右侧空白 x > 600  → 轮播下一个
       卡片区域           → 打开当前选中功能 */
    if (x < 200)
        return UI_PAGE_HOME_PREV;
    if (x > 600)
        return UI_PAGE_HOME_NEXT;
    return UI_PAGE_HOME_OPEN;
}

static void k230_uart_handle_line(const char *line)
{
    int btn_x, btn_y;
    ui_page_t page;
    const char *page_name;

    if (line == RT_NULL)
    {
        return;
    }

    k230_uart_write("DBG:");
    k230_uart_write(line);
    k230_uart_write("\r\n");

    if (k230_parse_btn(line, &btn_x, &btn_y) == RT_TRUE)
    {
        page = k230_btn_to_page(btn_x, btn_y);
        ui_request_switch_page(page);
        page_name = "UNKNOWN";
        switch (page)
        {
        case UI_PAGE_HOME:       page_name = "HOME";       break;
        case UI_PAGE_WHITEBOARD: page_name = "WHITEBOARD"; break;
        case UI_PAGE_LESSON:     page_name = "LESSON";     break;
        case UI_PAGE_SETTINGS:   page_name = "SETTINGS";   break;
        case UI_PAGE_TIMER:      page_name = "TIMER";      break;
        case UI_PAGE_QUIZ:       page_name = "QUIZ";       break;
        case UI_PAGE_HOME_OPEN:  page_name = "HOME_OPEN";  break;
        case UI_PAGE_HOME_PREV:  page_name = "HOME_PREV";  break;
        case UI_PAGE_HOME_NEXT:  page_name = "HOME_NEXT";  break;
        default: break;
        }
        k230_uart_write("ACK:PAGE:");
        k230_uart_write(page_name);
        k230_uart_write("\r\n");
        return;
    }

    if (k230_uart_match_token(line, "DOWN") == RT_TRUE ||
        k230_uart_match_token(line, "WHITEBOARD") == RT_TRUE)
    {
        ui_request_switch_page(UI_PAGE_WHITEBOARD);
        k230_uart_write("ACK:PAGE:WHITEBOARD\r\n");
        return;
    }

    if (k230_uart_match_token(line, "UP") == RT_TRUE ||
        k230_uart_match_token(line, "HOME") == RT_TRUE)
    {
        ui_request_switch_page(UI_PAGE_HOME);
        k230_uart_write("ACK:PAGE:HOME\r\n");
        return;
    }
}

static void k230_uart_push_char(char ch)
{
    if (ch == '\r' || ch == '\n')
    {
        k230_uart_line[k230_uart_line_len] = '\0';
        if (k230_uart_line_len > 0)
        {
            k230_uart_handle_line(k230_uart_line);
        }
        k230_uart_line_len = 0;
        return;
    }

    if (k230_uart_line_len >= sizeof(k230_uart_line) - 1)
    {
        k230_uart_line_len = 0;
        return;
    }

    k230_uart_line[k230_uart_line_len++] = ch;
    k230_uart_line[k230_uart_line_len] = '\0';

    if (k230_uart_match_token(k230_uart_line, "DOWN") == RT_TRUE ||
        k230_uart_match_token(k230_uart_line, "UP") == RT_TRUE ||
        k230_uart_match_token(k230_uart_line, "WHITEBOARD") == RT_TRUE ||
        k230_uart_match_token(k230_uart_line, "HOME") == RT_TRUE)
    {
        k230_uart_handle_line(k230_uart_line);
        k230_uart_line_len = 0;
        k230_uart_line[0] = '\0';
    }
}

static void k230_uart_thread_entry(void *parameter)
{
    char ch;

    RT_UNUSED(parameter);

    while (1)
    {
        while (k230_uart_poll_hw_char(&ch) == RT_TRUE)
        {
            k230_uart_push_char(ch);
        }

        while (rt_device_read(k230_uart_dev, 0, &ch, 1) == 1)
        {
            k230_uart_push_char(ch);
        }

        rt_sem_take(&k230_uart_rx_sem, rt_tick_from_millisecond(10));
    }
}

int k230_uart_verify_start(void)
{
    rt_thread_t tid;

    if (k230_uart_started == RT_TRUE)
    {
        return RT_EOK;
    }

    k230_uart_dev = rt_device_find(K230_UART_DEVICE_NAME);
    if (k230_uart_dev == RT_NULL)
    {
        rt_kprintf("k230_uart: %s not found\r\n", K230_UART_DEVICE_NAME);
        return -RT_ERROR;
    }

    rt_sem_init(&k230_uart_rx_sem, "k230rx", 0, RT_IPC_FLAG_FIFO);
    if (rt_device_open(k230_uart_dev, RT_DEVICE_FLAG_INT_RX | RT_DEVICE_FLAG_RDWR) != RT_EOK)
    {
        rt_kprintf("k230_uart: open %s failed\r\n", K230_UART_DEVICE_NAME);
        return -RT_ERROR;
    }
    rt_device_set_rx_indicate(k230_uart_dev, k230_uart_rx_ind);
    k230_uart_write("K230_UART4_READY\r\n");

    tid = rt_thread_create("k230uart",
                           k230_uart_thread_entry,
                           RT_NULL,
                           K230_UART_THREAD_STACK_SIZE,
                           K230_UART_THREAD_PRIORITY,
                           K230_UART_THREAD_TICK);
    if (tid == RT_NULL)
    {
        return -RT_ERROR;
    }

    k230_uart_started = RT_TRUE;
    rt_thread_startup(tid);
    return RT_EOK;
}
