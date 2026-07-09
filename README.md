# 2026 嵌赛工程：可交互式投影仪

本仓库存放一套可交互式教学投影仪原型工程，包含 STM32H750/RT-Thread 显示控制端和 ESP32/Arduino Web 控制端两部分。系统通过 ESP32 建立 Wi-Fi 热点和网页控制台，向 STM32 端发送串口指令，实现页面切换、课件浏览、电子白板、计时器、课堂答题和学生账号管理等功能。

## 功能概览

- 教学主页：提供功能入口和页面导航。
- 课件展示：从 SD 卡读取课件页面并在屏幕端显示。
- 电子白板：支持画笔、橡皮、清屏、颜色和线宽控制。
- 计时器：支持开始、暂停、复位、加减时间和预设时长。
- 课堂答题：教师端发题，学生端提交答案，教师端查看统计和历史。
- 无线控制：ESP32 开启 `TeachProjector` 热点，浏览器访问控制页面。
- 串口联动：ESP32 与 STM32 通过 UART 传递控制命令、状态和答题数据。

## 仓库结构

```text
.
├── 6/                 # STM32H750 + RT-Thread + LVGL 主控显示工程
│   ├── applications/  # UI、白板、课件、答题、串口命令等应用代码
│   ├── board/         # 板级配置、CubeMX 配置、链接脚本
│   ├── libraries/     # 外设、TouchGFX、Persimmon 等库
│   ├── packages/      # LVGL、触摸驱动等 RT-Thread 软件包
│   └── rt-thread/     # RT-Thread 内核与组件
├── esp32dev/          # ESP32 PlatformIO/Arduino Web 控制端
│   ├── src/main.cpp   # Wi-Fi AP、HTTP 服务、教师端/学生端页面、串口协议
│   └── platformio.ini # ESP32 开发板和编译配置
└── .gitignore         # 仓库级忽略规则
```

## 硬件与通信

### STM32 显示控制端

- 目标平台：STM32H750 系列开发板工程。
- 软件栈：RT-Thread、LVGL、板级驱动和外设库。
- 主要职责：显示 UI、处理触摸/白板、加载课件、维护计时器和答题页面。
- 串口命令接收：`uart7`，代码位于 `6/applications/lvgl1/uart_cmd.c`。

### ESP32 Web 控制端

- 目标平台：`esp32dev`。
- 软件栈：PlatformIO、Arduino framework、`WebServer`、`WiFi`。
- 默认热点：`TeachProjector`。
- 默认热点密码：`12345678`。
- 教师端默认 PIN：`1234`。
- 默认访问地址：`http://192.168.4.1/`。
- 学生端页面：`http://192.168.4.1/student`。

> 注意：默认密码和 PIN 写在 `esp32dev/src/main.cpp` 中，只适合比赛演示和本地调试；正式使用前应修改。

## 串口协议摘要

ESP32 向 STM32 发送文本命令，STM32 处理后返回 `ACK` 或状态数据。

| 功能 | 示例命令 |
| --- | --- |
| 页面切换 | `CMD:PAGE:HOME`、`CMD:PAGE:WHITEBOARD`、`CMD:PAGE:LESSON`、`CMD:PAGE:TIMER`、`CMD:PAGE:QUIZ` |
| 翻页/主页导航 | `CMD:PAGE:PREV`、`CMD:PAGE:NEXT`、`CMD:PAGE:HOME_PREV`、`CMD:PAGE:HOME_NEXT`、`CMD:PAGE:HOME_OPEN` |
| 计时器 | `CMD:TIMER:START`、`CMD:TIMER:PAUSE`、`CMD:TIMER:RESET`、`CMD:TIMER:ADJUST:10`、`CMD:TIMER:SET:300` |
| 白板工具 | `CMD:WB:PEN`、`CMD:WB:ERASER`、`CMD:WB:CLEAR`、`CMD:WB:PEN_WIDTH:4`、`CMD:WB:COLOR:1D4ED8` |
| 白板绘制 | `CMD:WB:B:x:y`、`CMD:WB:M:x:y`、`CMD:WB:E:x:y` |
| 亮度 | `CMD:BRIGHTNESS:SET:0` 到 `CMD:BRIGHTNESS:SET:10` |
| 状态查询 | `CMD:STATUS` |
| 网络状态 | `DATA:NET:AP:192.168.4.1` |
| 答题数据 | `DATA:QUIZ:*` |

## 课件文件约定

STM32 端课件读取逻辑位于 `6/applications/lvgl1/lv_courseware_view.c` 和 `courseware_verify.c`。默认从 SD 卡路径读取：

```text
/sdcard/courseware/lesson01/
```

课件清单文件：

```text
/sdcard/courseware/lesson01/manifest.txt
```

页面文件约定为 800 x 480、RGB565 原始数据，单页大小为：

```text
800 * 480 * 2 = 768000 bytes
```

`manifest.txt` 至少需要包含页面数量，例如：

```text
pages=5
```

## 编译与烧录

### STM32 工程

`6/` 目录包含 RT-Thread Studio/Eclipse 工程文件、Keil 工程文件和 SCons 配置。可按本地开发环境选择方式打开：

- RT-Thread Studio/Eclipse：打开 `6/.project`。
- Keil MDK：打开 `6/project.uvprojx`。
- SCons：在 `6/` 目录按 RT-Thread 工程方式构建。

烧录方式取决于你的开发板和调试器配置，常见方式是 ST-Link 或 Keil/RT-Thread Studio 自带下载流程。

### ESP32 工程

进入 `esp32dev/` 目录，使用 PlatformIO 编译和烧录：

```bash
pio run
pio run -t upload
pio device monitor -b 115200
```

如果使用 VS Code + PlatformIO 插件，也可以直接打开 `esp32dev/` 并选择 `esp32dev` 环境构建。

## 使用流程

1. 烧录 STM32 显示控制端固件。
2. 烧录 ESP32 Web 控制端固件。
3. 将 ESP32 与 STM32 按工程串口配置连接。
4. 给设备上电，等待 ESP32 创建 `TeachProjector` 热点。
5. 手机或电脑连接该热点，访问 `http://192.168.4.1/`。
6. 教师端输入 PIN `1234` 登录控制台。
7. 学生端访问 `http://192.168.4.1/student`，使用教师端创建的账号登录答题。

## 重要源码入口

| 文件 | 说明 |
| --- | --- |
| `esp32dev/src/main.cpp` | ESP32 热点、HTTP 路由、网页 UI、学生/教师接口、串口命令发送 |
| `6/applications/lvgl1/uart_cmd.c` | STM32 端串口命令解析与状态回传 |
| `6/applications/lvgl1/ui_router.c` | STM32 端页面路由和功能调度 |
| `6/applications/lvgl1/lv_teaching_app.c` | 教学 UI 主应用 |
| `6/applications/lvgl1/lv_teaching_home.c` | 教学主页 |
| `6/applications/lvgl1/lv_whiteboard.c` | 白板显示与绘制逻辑 |
| `6/applications/lvgl1/lv_teaching_timer.c` | 计时器页面 |
| `6/applications/lvgl1/lv_quiz_view.c` | 答题页面显示 |
| `6/applications/lvgl1/lv_courseware_view.c` | SD 卡课件读取与显示 |
| `6/applications/lvgl1/courseware_verify.c` | 课件文件校验命令 |

## 版本库说明

仓库已忽略常见构建产物和 IDE 缓存，例如：

- `build/`
- `Debug/`
- `.pio/`
- `.vs/`
- 固件产物：`*.bin`、`*.elf`、`*.hex`、`*.map` 等

如果需要复现构建，请使用源码和本地工具链重新生成这些产物。

## 注意事项

- 当前工程面向比赛演示场景，默认 Wi-Fi 密码和教师 PIN 不应直接用于正式环境。
- STM32 和 ESP32 的 UART 引脚、波特率和硬件连接需要与代码保持一致。
- 课件文件必须满足固定尺寸和格式，否则 STM32 端会判定无效。
- 仓库包含第三方库和中间件，请遵循各组件原始许可证要求。
