#include "ui_language.h"

static ui_language_t current_language = UI_LANGUAGE_ZH;

static const char *const ui_text_en[UI_TEXT_COUNT] =
{
    [UI_TEXT_HOME_TITLE] = "Teaching Projection System",
    [UI_TEXT_WHITEBOARD] = "Whiteboard",
    [UI_TEXT_WHITEBOARD_SUBTITLE] = "Free writing",
    [UI_TEXT_COURSEWARE] = "Courseware",
    [UI_TEXT_COURSEWARE_SUBTITLE] = "Lesson files",
    [UI_TEXT_SETTINGS] = "Settings",
    [UI_TEXT_SETTINGS_SUBTITLE] = "System config",
    [UI_TEXT_TIMER] = "Timer",
    [UI_TEXT_TIMER_SUBTITLE] = "Class timing",
    [UI_TEXT_HOME] = "Home",
    [UI_TEXT_LANGUAGE] = "Language",
    [UI_TEXT_CHINESE] = "Chinese",
    [UI_TEXT_ENGLISH] = "English",
    [UI_TEXT_SCREEN_BRIGHTNESS] = "Screen brightness",
    [UI_TEXT_BRIGHTNESS_VALUE] = "Current level: %d",
    [UI_TEXT_QRCODE_CONTROL] = "QRCode Control",
    [UI_TEXT_QRCODE] = "QRCode",
    [UI_TEXT_HELP] = "Help",
    [UI_TEXT_SLEEP] = "Sleep",
    [UI_TEXT_OPEN_RECENT] = "Open Recent",
    [UI_TEXT_QUICK_START] = "Quick Start",
    [UI_TEXT_RECENT_USE] = "Recent use:",
    [UI_TEXT_WIFI_CONNECTED] = "WiFi Connected",
    [UI_TEXT_WIFI_OFFLINE] = "WiFi Offline",
    [UI_TEXT_ONLINE] = "Online",
    [UI_TEXT_OFFLINE] = "Offline",
    [UI_TEXT_CLASS_TIMER] = "Class Timer",
    [UI_TEXT_READY] = "Ready",
    [UI_TEXT_RUNNING] = "Running",
    [UI_TEXT_PAUSED] = "Paused",
    [UI_TEXT_FINISHED] = "Finished",
    [UI_TEXT_START] = "Start",
    [UI_TEXT_RESUME] = "Resume",
    [UI_TEXT_PAUSE] = "Pause",
    [UI_TEXT_RESET] = "Reset",
    [UI_TEXT_THINK_TIME] = "Think Time",
    [UI_TEXT_ANSWER_TIME] = "Answer Time",
    [UI_TEXT_DISCUSSION] = "Discussion",
    [UI_TEXT_PRACTICE] = "Practice",
    [UI_TEXT_QUIZ] = "Quiz",
    [UI_TEXT_CLASS] = "Class",
    [UI_TEXT_TIMER_PRESET_30S] = "30s Think",
    [UI_TEXT_TIMER_PRESET_60S] = "60s Answer",
    [UI_TEXT_TIMER_PRESET_3MIN] = "3min Discuss",
    [UI_TEXT_TIMER_PRESET_5MIN] = "5min Practice",
    [UI_TEXT_TIMER_PRESET_10MIN] = "10min Quiz",
    [UI_TEXT_TIMER_PRESET_45MIN] = "45min Class",
    [UI_TEXT_TOUCH_WHITEBOARD] = "Touch Whiteboard",
    [UI_TEXT_PEN] = "Pen",
    [UI_TEXT_ERASER] = "Eraser",
    [UI_TEXT_CLEAR] = "Clear",
    [UI_TEXT_PEN_SETTINGS] = "Pen Settings",
    [UI_TEXT_ERASER_SETTINGS] = "Eraser Settings",
    [UI_TEXT_BRUSH_WIDTH] = "Brush Width",
    [UI_TEXT_WIDTH_VALUE] = "Width: %d px",
    [UI_TEXT_PEN_COLOR] = "Pen Color",
    [UI_TEXT_ERASER_PREVIEW] = "Eraser Preview",
    [UI_TEXT_PEN_DRAWING] = "Pen drawing | %d px",
    [UI_TEXT_ERASING] = "Erasing | %d px",
    [UI_TEXT_PEN_STATUS] = "Pen %d px | Long press Pen for size/color",
    [UI_TEXT_ERASER_STATUS] = "Eraser %d px | Long press Eraser for size",
    [UI_TEXT_NO_COURSEWARE] = "No courseware found",
    [UI_TEXT_INVALID_MANIFEST] = "Invalid manifest",
    [UI_TEXT_INVALID_PAGE_FILE] = "Invalid page file",
    [UI_TEXT_READ_PAGE_FAILED] = "Read page failed",
    [UI_TEXT_COURSEWARE_ALLOC_FAILED] = "Courseware memory alloc failed",
    [UI_TEXT_COURSEWARE_READY] = "Ready",
    [UI_TEXT_PREV] = "Prev",
    [UI_TEXT_NEXT] = "Next"
};

static const char *const ui_text_zh[UI_TEXT_COUNT] =
{
    [UI_TEXT_HOME_TITLE] = "教学投影系统",
    [UI_TEXT_WHITEBOARD] = "白板",
    [UI_TEXT_WHITEBOARD_SUBTITLE] = "自由书写",
    [UI_TEXT_COURSEWARE] = "课件",
    [UI_TEXT_COURSEWARE_SUBTITLE] = "课程文件",
    [UI_TEXT_SETTINGS] = "设置",
    [UI_TEXT_SETTINGS_SUBTITLE] = "系统配置",
    [UI_TEXT_TIMER] = "计时器",
    [UI_TEXT_TIMER_SUBTITLE] = "课堂计时",
    [UI_TEXT_HOME] = "主页",
    [UI_TEXT_LANGUAGE] = "界面语言",
    [UI_TEXT_CHINESE] = "中文",
    [UI_TEXT_ENGLISH] = "English",
    [UI_TEXT_SCREEN_BRIGHTNESS] = "屏幕亮度",
    [UI_TEXT_BRIGHTNESS_VALUE] = "当前亮度：%d",
    [UI_TEXT_QRCODE_CONTROL] = "扫码控制",
    [UI_TEXT_QRCODE] = "二维码",
    [UI_TEXT_HELP] = "帮助",
    [UI_TEXT_SLEEP] = "休眠",
    [UI_TEXT_OPEN_RECENT] = "打开最近",
    [UI_TEXT_QUICK_START] = "快速开始",
    [UI_TEXT_RECENT_USE] = "最近使用：",
    [UI_TEXT_WIFI_CONNECTED] = "WiFi 已连接",
    [UI_TEXT_WIFI_OFFLINE] = "WiFi 离线",
    [UI_TEXT_ONLINE] = "在线",
    [UI_TEXT_OFFLINE] = "离线",
    [UI_TEXT_CLASS_TIMER] = "课堂计时器",
    [UI_TEXT_READY] = "就绪",
    [UI_TEXT_RUNNING] = "运行中",
    [UI_TEXT_PAUSED] = "已暂停",
    [UI_TEXT_FINISHED] = "已结束",
    [UI_TEXT_START] = "开始",
    [UI_TEXT_RESUME] = "继续",
    [UI_TEXT_PAUSE] = "暂停",
    [UI_TEXT_RESET] = "重置",
    [UI_TEXT_THINK_TIME] = "思考时间",
    [UI_TEXT_ANSWER_TIME] = "答题时间",
    [UI_TEXT_DISCUSSION] = "讨论",
    [UI_TEXT_PRACTICE] = "练习",
    [UI_TEXT_QUIZ] = "测验",
    [UI_TEXT_CLASS] = "课堂",
    [UI_TEXT_TIMER_PRESET_30S] = "30秒思考",
    [UI_TEXT_TIMER_PRESET_60S] = "60秒答题",
    [UI_TEXT_TIMER_PRESET_3MIN] = "3分钟讨论",
    [UI_TEXT_TIMER_PRESET_5MIN] = "5分钟练习",
    [UI_TEXT_TIMER_PRESET_10MIN] = "10分钟测验",
    [UI_TEXT_TIMER_PRESET_45MIN] = "45分钟课堂",
    [UI_TEXT_TOUCH_WHITEBOARD] = "触控白板",
    [UI_TEXT_PEN] = "画笔",
    [UI_TEXT_ERASER] = "橡皮",
    [UI_TEXT_CLEAR] = "清空",
    [UI_TEXT_PEN_SETTINGS] = "画笔设置",
    [UI_TEXT_ERASER_SETTINGS] = "橡皮设置",
    [UI_TEXT_BRUSH_WIDTH] = "笔刷宽度",
    [UI_TEXT_WIDTH_VALUE] = "宽度：%d px",
    [UI_TEXT_PEN_COLOR] = "画笔颜色",
    [UI_TEXT_ERASER_PREVIEW] = "橡皮预览",
    [UI_TEXT_PEN_DRAWING] = "画笔书写 | %d px",
    [UI_TEXT_ERASING] = "正在擦除 | %d px",
    [UI_TEXT_PEN_STATUS] = "画笔 %d px | 长按画笔调节大小/颜色",
    [UI_TEXT_ERASER_STATUS] = "橡皮 %d px | 长按橡皮调节大小",
    [UI_TEXT_NO_COURSEWARE] = "未找到课件",
    [UI_TEXT_INVALID_MANIFEST] = "课件清单无效",
    [UI_TEXT_INVALID_PAGE_FILE] = "页面文件无效",
    [UI_TEXT_READ_PAGE_FAILED] = "读取页面失败",
    [UI_TEXT_COURSEWARE_ALLOC_FAILED] = "课件内存分配失败",
    [UI_TEXT_COURSEWARE_READY] = "就绪",
    [UI_TEXT_PREV] = "上一页",
    [UI_TEXT_NEXT] = "下一页"
};

void ui_language_set(ui_language_t language)
{
    RT_UNUSED(language);
    current_language = UI_LANGUAGE_ZH;
}

ui_language_t ui_language_get(void)
{
    return current_language;
}

rt_bool_t ui_language_is_chinese(void)
{
    return (current_language == UI_LANGUAGE_ZH) ? RT_TRUE : RT_FALSE;
}

void ui_language_toggle(void)
{
    current_language = UI_LANGUAGE_ZH;
}

const char *ui_text(ui_text_id_t id)
{
    if (id < 0 || id >= UI_TEXT_COUNT)
    {
        return "";
    }

    RT_UNUSED(ui_text_en);
    return ui_text_zh[id];
}

void ui_language_apply_font(lv_obj_t *obj)
{
    if (obj == RT_NULL)
    {
        return;
    }

    lv_obj_set_style_text_font(obj, LV_FONT_DEFAULT, 0);
}
