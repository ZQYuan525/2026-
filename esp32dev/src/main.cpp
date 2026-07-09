#include <Arduino.h>
#include <esp_system.h>
#include <WebServer.h>
#include <WiFi.h>

namespace {
constexpr uint32_t ART_BAUD = 115200;
constexpr int ART_UART_RX_PIN = 3;
constexpr int ART_UART_TX_PIN = 1;
constexpr uint32_t ACK_TIMEOUT_MS = 1200;
constexpr uint32_t ONLINE_TIMEOUT_MS = 3000;
constexpr uint32_t AUTH_TIMEOUT_MS = 10UL * 60UL * 1000UL;
constexpr uint32_t STUDENT_AUTH_TIMEOUT_MS = 30UL * 60UL * 1000UL;
constexpr uint32_t STUDENT_ONLINE_TIMEOUT_MS = 10000;
constexpr uint32_t NET_REPORT_INTERVAL_MS = 5000;
constexpr int WHITEBOARD_DRAW_WIDTH = 600;
constexpr int WHITEBOARD_DRAW_HEIGHT = 315;
constexpr int MAX_STUDENTS = 20;
constexpr int MAX_ANSWERS = 20;
constexpr int MAX_QUESTION_HISTORY = 12;
constexpr size_t MAX_TEXT_LEN = 96;

constexpr const char *AP_SSID = "TeachProjector";
constexpr const char *AP_PASSWORD = "12345678";
constexpr const char *CONTROL_PIN = "1234";

IPAddress ap_ip(192, 168, 4, 1);
IPAddress ap_gateway(192, 168, 4, 1);
IPAddress ap_subnet(255, 255, 255, 0);

HardwareSerial &ART_UART = Serial;
WebServer server(80);

struct CommandItem {
  const char *key;
  const char *command;
  const char *success_text;
};

struct DeviceStatus {
  bool online = false;
  String page = "UNKNOWN";
  int course_current = 0;
  int course_total = 0;
  String timer_state = "READY";
  int timer_remaining = 0;
  int timer_duration = 0;
  String last_ack = "";
  uint32_t last_response_ms = 0;
};

struct StudentAccount {
  bool used = false;
  String username;
  String password;
  String token;
  uint32_t last_seen_ms = 0;
  uint32_t token_active_ms = 0;
};

struct ChoiceQuestion {
  bool active = false;
  uint32_t id = 0;
  String title;
  String option_a;
  String option_b;
  String option_c;
  String option_d;
  String answer;
  bool show_answer = false;
  uint32_t duration_sec = 60;
  uint32_t start_ms = 0;
};

struct StudentAnswer {
  bool used = false;
  String username;
  uint32_t question_id = 0;
  String choice;
  uint32_t submit_ms = 0;
};

DeviceStatus device_status;
StudentAccount students[MAX_STUDENTS];
StudentAnswer answers[MAX_ANSWERS];
ChoiceQuestion question_history[MAX_QUESTION_HISTORY];
StudentAnswer answer_history[MAX_QUESTION_HISTORY][MAX_ANSWERS];
ChoiceQuestion current_question;
String auth_token;
uint32_t auth_last_active_ms = 0;
uint32_t last_net_report_ms = 0;
uint32_t last_quiz_report_ms = 0;
uint32_t next_question_id = 1;
uint32_t history_version = 1;
int current_history_index = -1;

const CommandItem PAGE_COMMANDS[] = {
    {"home", "CMD:PAGE:HOME", "已切换到主页"},
    {"whiteboard", "CMD:PAGE:WHITEBOARD", "已切换到白板"},
    {"lesson", "CMD:PAGE:LESSON", "已切换到教案"},
    {"timer", "CMD:PAGE:TIMER", "已切换到计时器"},
    {"quiz", "CMD:PAGE:QUIZ", "已切换到答题页"},
    {"settings", "CMD:PAGE:SETTINGS", "已切换到设置"},
};

const CommandItem ACTION_COMMANDS[] = {
    {"prev", "CMD:PAGE:PREV", "已执行上一页"},
    {"next", "CMD:PAGE:NEXT", "已执行下一页"},
    {"home_prev", "CMD:PAGE:HOME_PREV", "主页已选上一项"},
    {"home_next", "CMD:PAGE:HOME_NEXT", "主页已选下一项"},
    {"home_open", "CMD:PAGE:HOME_OPEN", "已打开主页当前功能"},
    {"timer_start", "CMD:TIMER:START", "计时器开始"},
    {"timer_pause", "CMD:TIMER:PAUSE", "计时器暂停"},
    {"timer_reset", "CMD:TIMER:RESET", "计时器复位"},
    {"timer_minus_10", "CMD:TIMER:ADJUST:-10", "计时器减少 10 秒"},
    {"timer_plus_10", "CMD:TIMER:ADJUST:10", "计时器增加 10 秒"},
    {"timer_minus_60", "CMD:TIMER:ADJUST:-60", "计时器减少 1 分钟"},
    {"timer_plus_60", "CMD:TIMER:ADJUST:60", "计时器增加 1 分钟"},
    {"timer_set_30", "CMD:TIMER:SET:30", "计时器设为 30 秒"},
    {"timer_set_60", "CMD:TIMER:SET:60", "计时器设为 1 分钟"},
    {"timer_set_180", "CMD:TIMER:SET:180", "计时器设为 3 分钟"},
    {"timer_set_300", "CMD:TIMER:SET:300", "计时器设为 5 分钟"},
    {"timer_set_600", "CMD:TIMER:SET:600", "计时器设为 10 分钟"},
    {"brightness_0", "CMD:BRIGHTNESS:SET:0", "亮度设为 0"},
    {"brightness_1", "CMD:BRIGHTNESS:SET:1", "亮度设为 1"},
    {"brightness_2", "CMD:BRIGHTNESS:SET:2", "亮度设为 2"},
    {"brightness_3", "CMD:BRIGHTNESS:SET:3", "亮度设为 3"},
    {"brightness_4", "CMD:BRIGHTNESS:SET:4", "亮度设为 4"},
    {"brightness_5", "CMD:BRIGHTNESS:SET:5", "亮度设为 5"},
    {"brightness_6", "CMD:BRIGHTNESS:SET:6", "亮度设为 6"},
    {"brightness_7", "CMD:BRIGHTNESS:SET:7", "亮度设为 7"},
    {"brightness_8", "CMD:BRIGHTNESS:SET:8", "亮度设为 8"},
    {"brightness_9", "CMD:BRIGHTNESS:SET:9", "亮度设为 9"},
    {"brightness_10", "CMD:BRIGHTNESS:SET:10", "亮度设为 10"},
    {"wb_open", "CMD:WB:OPEN", "已进入白板"},
    {"wb_pen", "CMD:WB:PEN", "已切换画笔"},
    {"wb_eraser", "CMD:WB:ERASER", "已切换橡皮"},
    {"wb_clear", "CMD:WB:CLEAR", "已清空白板"},
    {"wb_pen_2", "CMD:WB:PEN_WIDTH:2", "画笔宽度 2 px"},
    {"wb_pen_4", "CMD:WB:PEN_WIDTH:4", "画笔宽度 4 px"},
    {"wb_pen_8", "CMD:WB:PEN_WIDTH:8", "画笔宽度 8 px"},
    {"wb_pen_14", "CMD:WB:PEN_WIDTH:14", "画笔宽度 14 px"},
    {"wb_eraser_16", "CMD:WB:ERASER_WIDTH:16", "橡皮宽度 16 px"},
    {"wb_eraser_28", "CMD:WB:ERASER_WIDTH:28", "橡皮宽度 28 px"},
    {"wb_eraser_40", "CMD:WB:ERASER_WIDTH:40", "橡皮宽度 40 px"},
    {"wb_black", "CMD:WB:COLOR:101828", "画笔颜色：黑"},
    {"wb_red", "CMD:WB:COLOR:E03131", "画笔颜色：红"},
    {"wb_blue", "CMD:WB:COLOR:1D4ED8", "画笔颜色：蓝"},
    {"wb_green", "CMD:WB:COLOR:16A34A", "画笔颜色：绿"},
    {"wb_yellow", "CMD:WB:COLOR:CA8A04", "画笔颜色：黄"},
};

const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>TeachProjector</title>
  <style>
    * {
      box-sizing: border-box;
    }
    body {
      margin: 0;
      font-family: Arial, "Microsoft YaHei", sans-serif;
      background: #000;
      color: #0f172a;
    }
    main {
      width: min(600px, 100vw);
      min-height: 100vh;
      margin: 0 auto;
      padding: 0 24px 24px;
      background: #eef3f8;
    }
    h1 {
      margin: 0 -24px 24px;
      padding: 18px 24px;
      min-height: 72px;
      background: #0f172a;
      color: #fff;
      font-size: 24px;
      font-weight: 700;
      line-height: 36px;
    }
    .grid {
      display: grid;
      grid-template-columns: 1fr;
      gap: 12px;
    }
    .toolbar-panel {
      display: none;
      margin-top: 18px;
      padding: 16px;
      border: 1px solid #d9e2ec;
      border-radius: 8px;
      background: #fff;
    }
    .page-switch-panel {
      display: block;
      margin-top: 0;
      margin-bottom: 18px;
      background: #eff6ff;
      border-color: #bfdbfe;
    }
    .toolbar-title {
      margin: 0 0 12px;
      color: #0f172a;
      font-size: 18px;
      font-weight: 700;
    }
    .tool-group {
      margin-top: 14px;
    }
    .tool-group-title {
      margin: 0 0 8px;
      color: #475569;
      font-size: 14px;
      font-weight: 600;
    }
    .brightness-row {
      display: flex;
      align-items: center;
      gap: 12px;
    }
    #brightnessSlider {
      flex: 1;
      width: auto;
      min-height: 48px;
      margin: 0;
      padding: 0;
      accent-color: #2563eb;
    }
    #brightnessValue {
      min-width: 56px;
      color: #0f172a;
      font-size: 20px;
      font-weight: 700;
      text-align: right;
    }
    .compact-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
    }
    .page-switch-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 10px;
    }
    .color-grid {
      display: grid;
      grid-template-columns: repeat(5, 1fr);
      gap: 10px;
    }
    button {
      width: 100%;
      min-height: 52px;
      border: 0;
      border-radius: 8px;
      background: #1e3a8a;
      color: #fff;
      font-size: 18px;
      font-weight: 600;
      box-shadow: none;
      cursor: pointer;
      touch-action: manipulation;
    }
    button:active {
      background: #172554;
    }
    button:disabled {
      opacity: 0.65;
      cursor: not-allowed;
    }
    .page-switch-button {
      background: #dbeafe;
      color: #0f172a;
    }
    .page-switch-button:active,
    .page-switch-button.active {
      background: #2563eb;
      color: #fff;
    }
    .secondary-button {
      background: #e2e8f0;
      color: #0f172a;
    }
    .secondary-button:active {
      background: #cbd5e1;
    }
    .danger-button {
      background: #b91c1c;
    }
    .danger-button:active {
      background: #7f1d1d;
    }
    .color-button {
      min-height: 48px;
      border: 2px solid #cbd5e1;
      font-size: 0;
    }
    .color-black { background: #101828; }
    .color-red { background: #e03131; }
    .color-blue { background: #1d4ed8; }
    .color-green { background: #16a34a; }
    .color-yellow { background: #ca8a04; }
    .draw-surface {
      width: 100%;
      margin-bottom: 14px;
      padding: 8px;
      border: 1px solid #d9e2ec;
      border-radius: 8px;
      background: #eef3f8;
    }
    #drawCanvas {
      display: block;
      width: 100%;
      aspect-ratio: 600 / 315;
      border: 1px solid #cbd5e1;
      border-radius: 8px;
      background: #fff;
      touch-action: none;
    }
    #status {
      min-height: 28px;
      margin-top: 18px;
      font-size: 16px;
      line-height: 1.5;
    }
    .status-panel {
      margin-top: 18px;
      padding: 16px;
      border: 1px solid #d9e2ec;
      border-radius: 8px;
      background: #fff;
    }
    .form-panel {
      margin-top: 18px;
      padding: 16px;
      border: 1px solid #d9e2ec;
      border-radius: 8px;
      background: #fff;
    }
    .form-title {
      margin: 0 0 12px;
      color: #0f172a;
      font-size: 18px;
      font-weight: 700;
    }
    .student-list,
    .answer-list {
      display: grid;
      gap: 8px;
      margin-top: 12px;
    }
    .list-item {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 10px;
      padding: 10px 0;
      border-bottom: 1px solid #e2e8f0;
      font-size: 15px;
    }
    .list-item:last-child {
      border-bottom: 0;
    }
    .inline-button {
      width: auto;
      min-height: 36px;
      padding: 0 12px;
      font-size: 14px;
    }
    .badge {
      display: inline-block;
      min-width: 48px;
      text-align: right;
      font-weight: 700;
    }
    .online { color: #15803d; }
    .offline { color: #b91c1c; }
    .status-row {
      display: flex;
      justify-content: space-between;
      gap: 12px;
      padding: 8px 0;
      font-size: 15px;
      border-bottom: 1px solid #e2e8f0;
    }
    .status-row:last-child {
      border-bottom: 0;
    }
    .status-row span:first-child {
      color: #64748b;
    }
    .status-row span:last-child {
      text-align: right;
      font-weight: 600;
    }
    #loginView {
      display: block;
    }
    #consoleView {
      display: none;
    }
    .login-panel {
      margin: 48px auto 0;
      padding: 20px;
      border: 1px solid #d9e2ec;
      border-radius: 8px;
      background: #fff;
    }
    label {
      display: block;
      margin-bottom: 8px;
      color: #334155;
      font-size: 16px;
      font-weight: 600;
    }
    input {
      box-sizing: border-box;
      width: 100%;
      min-height: 48px;
      margin-bottom: 12px;
      padding: 0 12px;
      border: 1px solid #cbd5e1;
      border-radius: 8px;
      background: #fff;
      color: #0f172a;
      font-size: 18px;
    }
    textarea,
    select {
      box-sizing: border-box;
      width: 100%;
      min-height: 48px;
      margin-bottom: 12px;
      padding: 10px 12px;
      border: 1px solid #cbd5e1;
      border-radius: 8px;
      background: #fff;
      color: #0f172a;
      font-size: 16px;
      font-family: inherit;
    }
    #loginStatus {
      min-height: 24px;
      margin-top: 12px;
      color: #475569;
      font-size: 15px;
    }
    @media (min-width: 480px) {
      .grid {
        grid-template-columns: 1fr 1fr;
      }
    }
    @media (max-width: 599px) {
      main {
        width: 100vw;
      }
      h1 {
        min-height: 64px;
        line-height: 28px;
      }
    }
  </style>
</head>
<body>
  <main>
    <h1>TeachProjector</h1>
    <div id="loginView" class="login-panel">
      <label for="pinInput">请输入控制 PIN</label>
      <input id="pinInput" type="password" inputmode="numeric" autocomplete="off">
      <button id="loginButton">登录</button>
      <div id="loginStatus">等待登录</div>
    </div>
    <div id="consoleView">
      <div id="pageSwitchTools" class="toolbar-panel page-switch-panel">
        <p class="toolbar-title">界面切换</p>
        <div class="page-switch-grid">
          <button class="page-switch-button" data-page="HOME" data-url="/cmd?page=home">主页</button>
          <button class="page-switch-button" data-page="WHITEBOARD" id="whiteboardButton" data-url="/cmd?action=wb_open">白板</button>
          <button class="page-switch-button" data-page="LESSON" data-url="/cmd?page=lesson">课件</button>
          <button class="page-switch-button" data-page="TIMER" id="timerButton" data-url="/cmd?page=timer">计时器</button>
          <button class="page-switch-button" data-page="QUIZ" data-url="/cmd?page=quiz">答题页</button>
          <button class="page-switch-button" data-page="SETTINGS" data-url="/cmd?page=settings">设置</button>
        </div>
      </div>
      <div class="toolbar-panel page-switch-panel">
        <p class="toolbar-title">主页卡片切换</p>
        <div class="compact-grid">
          <button data-url="/cmd?action=home_prev" class="secondary-button">上一项</button>
          <button data-url="/cmd?action=home_next" class="secondary-button">下一项</button>
        </div>
        <div class="tool-group">
          <button data-url="/cmd?action=home_open">打开当前</button>
        </div>
      </div>
      <div class="toolbar-panel page-switch-panel">
        <p class="toolbar-title">课件翻页</p>
        <div class="compact-grid">
          <button data-url="/cmd?action=prev">上一页</button>
          <button data-url="/cmd?action=next">下一页</button>
        </div>
      </div>
      <div id="timerTools" class="toolbar-panel">
        <p class="toolbar-title">计时器</p>
        <div class="compact-grid">
          <button data-url="/cmd?action=timer_start">开始</button>
          <button data-url="/cmd?action=timer_pause" class="secondary-button">暂停</button>
          <button data-url="/cmd?action=timer_reset" class="secondary-button">复位</button>
          <button data-url="/cmd?action=timer_minus_10" class="secondary-button">-10s</button>
          <button data-url="/cmd?action=timer_plus_10" class="secondary-button">+10s</button>
          <button data-url="/cmd?action=timer_minus_60" class="secondary-button">-1min</button>
          <button data-url="/cmd?action=timer_plus_60" class="secondary-button">+1min</button>
        </div>
        <div class="tool-group">
          <p class="tool-group-title">预设</p>
          <div class="compact-grid">
            <button data-url="/cmd?action=timer_set_30" class="secondary-button">30s</button>
            <button data-url="/cmd?action=timer_set_60" class="secondary-button">1min</button>
            <button data-url="/cmd?action=timer_set_180" class="secondary-button">3min</button>
            <button data-url="/cmd?action=timer_set_300" class="secondary-button">5min</button>
            <button data-url="/cmd?action=timer_set_600" class="secondary-button">10min</button>
          </div>
        </div>
      </div>
      <div id="whiteboardTools" class="toolbar-panel">
        <p class="toolbar-title">白板工具</p>
        <div class="draw-surface">
          <canvas id="drawCanvas" width="600" height="315"></canvas>
        </div>
        <div class="compact-grid">
          <button data-url="/cmd?action=wb_pen">画笔</button>
          <button data-url="/cmd?action=wb_eraser" class="secondary-button">橡皮</button>
        </div>
        <div class="tool-group">
          <p class="tool-group-title">画笔颜色</p>
          <div class="color-grid">
            <button class="color-button color-black" data-url="/cmd?action=wb_black">黑色</button>
            <button class="color-button color-red" data-url="/cmd?action=wb_red">红色</button>
            <button class="color-button color-blue" data-url="/cmd?action=wb_blue">蓝色</button>
            <button class="color-button color-green" data-url="/cmd?action=wb_green">绿色</button>
            <button class="color-button color-yellow" data-url="/cmd?action=wb_yellow">黄色</button>
          </div>
        </div>
        <div class="tool-group">
          <p class="tool-group-title">画笔大小</p>
          <div class="compact-grid">
            <button data-url="/cmd?action=wb_pen_2" class="secondary-button">2 px</button>
            <button data-url="/cmd?action=wb_pen_4" class="secondary-button">4 px</button>
            <button data-url="/cmd?action=wb_pen_8" class="secondary-button">8 px</button>
            <button data-url="/cmd?action=wb_pen_14" class="secondary-button">14 px</button>
          </div>
        </div>
        <div class="tool-group">
          <p class="tool-group-title">橡皮大小</p>
          <div class="compact-grid">
            <button data-url="/cmd?action=wb_eraser_16" class="secondary-button">16 px</button>
            <button data-url="/cmd?action=wb_eraser_28" class="secondary-button">28 px</button>
            <button data-url="/cmd?action=wb_eraser_40" class="secondary-button">40 px</button>
            <button data-url="/cmd?action=wb_clear" class="danger-button">清空</button>
          </div>
        </div>
      </div>
      <div id="settingsTools" class="toolbar-panel">
        <p class="toolbar-title">亮度</p>
        <div class="brightness-row">
          <input id="brightnessSlider" type="range" min="0" max="10" step="1" value="4">
          <span id="brightnessValue">4</span>
        </div>
      </div>
      <div id="status">等待操作</div>
      <div class="status-panel">
        <div class="status-row"><span>设备状态</span><span id="deviceOnline">未知</span></div>
        <div class="status-row"><span>当前页面</span><span id="currentPage">未知</span></div>
        <div class="status-row"><span>教案页码</span><span id="coursePage">未进入教案</span></div>
        <div class="status-row"><span>计时器</span><span id="timerStatus">未进入计时器</span></div>
        <div class="status-row"><span>最近响应</span><span id="lastResponse">无</span></div>
      </div>
      <div id="quizTools" class="toolbar-panel">
        <div class="form-panel">
          <p class="form-title">学生账号</p>
          <label for="studentNameInput">账号</label>
          <input id="studentNameInput" maxlength="24" autocomplete="off">
          <label for="studentPasswordInput">密码</label>
          <input id="studentPasswordInput" type="password" maxlength="24" autocomplete="new-password">
          <button id="addStudentButton">添加学生</button>
          <div id="studentStatus"></div>
          <div id="studentList" class="student-list"></div>
        </div>
        <div class="form-panel">
          <p class="form-title">选择题</p>
          <label for="questionImportInput">Word 模板内容</label>
          <textarea id="questionImportInput" rows="6"></textarea>
          <button id="importQuestionButton" class="secondary-button">导入第一道选择题</button>
          <label for="questionTitleInput">题目</label>
          <textarea id="questionTitleInput" maxlength="96" rows="3"></textarea>
          <label for="optionAInput">A</label>
          <input id="optionAInput" maxlength="96">
          <label for="optionBInput">B</label>
          <input id="optionBInput" maxlength="96">
          <label for="optionCInput">C</label>
          <input id="optionCInput" maxlength="96">
          <label for="optionDInput">D</label>
          <input id="optionDInput" maxlength="96">
          <label for="answerInput">正确答案</label>
          <select id="answerInput">
            <option value="">不设置</option>
            <option value="A">A</option>
            <option value="B">B</option>
            <option value="C">C</option>
            <option value="D">D</option>
          </select>
          <label for="showAnswerInput">学生提交后显示正确答案</label>
          <select id="showAnswerInput">
            <option value="0">不显示</option>
            <option value="1">显示</option>
          </select>
          <label for="durationInput">做题时间</label>
          <select id="durationInput">
            <option value="30">30 秒</option>
            <option value="60">1 分钟</option>
            <option value="180">3 分钟</option>
          </select>
          <button id="sendQuestionButton">发送选择题</button>
          <button id="showQuestionResultButton" class="secondary-button">显示统计到主屏</button>
          <div id="questionStatus"></div>
          <div id="answerList" class="answer-list"></div>
        </div>
        <div class="form-panel">
          <p class="form-title">历史记录</p>
          <button id="clearHistoryButton" class="danger-button">清除历史记录</button>
          <div id="teacherHistoryList" class="answer-list"></div>
        </div>
      </div>
    </div>
  </main>
  <script>
    const TOKEN_KEY = 'teachProjectorToken';
    const loginView = document.getElementById('loginView');
    const consoleView = document.getElementById('consoleView');
    const pinInput = document.getElementById('pinInput');
    const loginButton = document.getElementById('loginButton');
    const loginStatusEl = document.getElementById('loginStatus');
    const statusEl = document.getElementById('status');
    const whiteboardTools = document.getElementById('whiteboardTools');
    const timerTools = document.getElementById('timerTools');
    const settingsTools = document.getElementById('settingsTools');
    const quizTools = document.getElementById('quizTools');
    const drawCanvas = document.getElementById('drawCanvas');
    const drawCtx = drawCanvas.getContext('2d');
    const buttons = Array.from(document.querySelectorAll('#consoleView button[data-url]'));
    const pageSwitchButtons = Array.from(document.querySelectorAll('.page-switch-button'));
    const brightnessSlider = document.getElementById('brightnessSlider');
    const brightnessValue = document.getElementById('brightnessValue');
    const deviceOnlineEl = document.getElementById('deviceOnline');
    const currentPageEl = document.getElementById('currentPage');
    const coursePageEl = document.getElementById('coursePage');
    const timerStatusEl = document.getElementById('timerStatus');
    const lastResponseEl = document.getElementById('lastResponse');
    const studentNameInput = document.getElementById('studentNameInput');
    const studentPasswordInput = document.getElementById('studentPasswordInput');
    const addStudentButton = document.getElementById('addStudentButton');
    const studentStatusEl = document.getElementById('studentStatus');
    const studentListEl = document.getElementById('studentList');
    const questionImportInput = document.getElementById('questionImportInput');
    const importQuestionButton = document.getElementById('importQuestionButton');
    const questionTitleInput = document.getElementById('questionTitleInput');
    const optionAInput = document.getElementById('optionAInput');
    const optionBInput = document.getElementById('optionBInput');
    const optionCInput = document.getElementById('optionCInput');
    const optionDInput = document.getElementById('optionDInput');
    const answerInput = document.getElementById('answerInput');
    const showAnswerInput = document.getElementById('showAnswerInput');
    const durationInput = document.getElementById('durationInput');
    const sendQuestionButton = document.getElementById('sendQuestionButton');
    const showQuestionResultButton = document.getElementById('showQuestionResultButton');
    const questionStatusEl = document.getElementById('questionStatus');
    const answerListEl = document.getElementById('answerList');
    const clearHistoryButton = document.getElementById('clearHistoryButton');
    const teacherHistoryListEl = document.getElementById('teacherHistoryList');
    let authToken = localStorage.getItem(TOKEN_KEY) || '';
    let refreshTimer = 0;
    let currentTool = 'pen';
    let currentPenColor = '#101828';
    let currentPenWidth = 4;
    let currentEraserWidth = 20;
    let drawing = false;
    let lastPoint = null;
    let lastSentPoint = null;
    let lastSentAt = 0;
    let brightnessSendTimer = 0;

    function showLogin(message) {
      authToken = '';
      localStorage.removeItem(TOKEN_KEY);
      loginView.style.display = 'block';
      consoleView.style.display = 'none';
      loginStatusEl.textContent = message || '等待登录';
      if (refreshTimer) {
        clearInterval(refreshTimer);
        refreshTimer = 0;
      }
    }

    function showConsole() {
      loginView.style.display = 'none';
      consoleView.style.display = 'block';
      refreshStatus();
      if (!refreshTimer) {
        refreshTimer = setInterval(refreshStatus, 2000);
      }
    }

    function withToken(url) {
      const separator = url.includes('?') ? '&' : '?';
      return `${url}${separator}token=${encodeURIComponent(authToken)}`;
    }

    function setWhiteboardToolsVisible(visible) {
      whiteboardTools.style.display = visible ? 'block' : 'none';
    }

    function setTimerToolsVisible(visible) {
      timerTools.style.display = visible ? 'block' : 'none';
    }

    function setSettingsToolsVisible(visible) {
      settingsTools.style.display = visible ? 'block' : 'none';
    }

    function setQuizToolsVisible(visible) {
      quizTools.style.display = visible ? 'block' : 'none';
    }

    function setActivePageButton(page) {
      pageSwitchButtons.forEach((button) => {
        button.classList.toggle('active', button.dataset.page === page);
      });
    }

    function isWhiteboardCommand(url) {
      return url.includes('action=wb_');
    }

    function isTimerCommand(url) {
      return url.includes('page=timer') || url.includes('action=timer_');
    }

    function isSettingsCommand(url) {
      return url.includes('page=settings') || url.includes('action=brightness_');
    }

    function isQuizCommand(url) {
      return url.includes('page=quiz');
    }

    function clamp(value, min, max) {
      return Math.max(min, Math.min(max, value));
    }

    function canvasPoint(event) {
      const rect = drawCanvas.getBoundingClientRect();
      return {
        x: clamp(Math.round((event.clientX - rect.left) * drawCanvas.width / rect.width), 0, drawCanvas.width - 1),
        y: clamp(Math.round((event.clientY - rect.top) * drawCanvas.height / rect.height), 0, drawCanvas.height - 1)
      };
    }

    function beginLocalStroke(point) {
      drawCtx.lineCap = 'round';
      drawCtx.lineJoin = 'round';
      drawCtx.globalCompositeOperation = 'source-over';
      drawCtx.strokeStyle = currentTool === 'pen' ? currentPenColor : '#ffffff';
      drawCtx.fillStyle = drawCtx.strokeStyle;
      drawCtx.lineWidth = currentTool === 'pen' ? currentPenWidth : currentEraserWidth;
      drawCtx.beginPath();
      drawCtx.arc(point.x, point.y, drawCtx.lineWidth / 2, 0, Math.PI * 2);
      drawCtx.fill();
      drawCtx.beginPath();
      drawCtx.moveTo(point.x, point.y);
    }

    function moveLocalStroke(point) {
      drawCtx.lineTo(point.x, point.y);
      drawCtx.stroke();
    }

    function updateWhiteboardState(url) {
      if (url.includes('action=wb_pen')) currentTool = 'pen';
      if (url.includes('action=wb_eraser')) currentTool = 'eraser';
      if (url.includes('action=wb_black')) currentPenColor = '#101828';
      if (url.includes('action=wb_red')) currentPenColor = '#e03131';
      if (url.includes('action=wb_blue')) currentPenColor = '#1d4ed8';
      if (url.includes('action=wb_green')) currentPenColor = '#16a34a';
      if (url.includes('action=wb_yellow')) currentPenColor = '#ca8a04';
      if (url.includes('action=wb_pen_2')) currentPenWidth = 2;
      if (url.includes('action=wb_pen_4')) currentPenWidth = 4;
      if (url.includes('action=wb_pen_8')) currentPenWidth = 8;
      if (url.includes('action=wb_pen_14')) currentPenWidth = 14;
      if (url.includes('action=wb_eraser_16')) currentEraserWidth = 16;
      if (url.includes('action=wb_eraser_28')) currentEraserWidth = 28;
      if (url.includes('action=wb_eraser_40')) currentEraserWidth = 40;
      if (url.includes('action=wb_clear')) {
        drawCtx.clearRect(0, 0, drawCanvas.width, drawCanvas.height);
      }
    }

    function sendDrawPoint(type, point) {
      fetch(withToken(`/draw?t=${type}&x=${point.x}&y=${point.y}`), {
        cache: 'no-store',
        keepalive: true
      }).catch(() => {});
    }

    function handleUnauthorized(result) {
      if (result && result.error === 'unauthorized') {
        showLogin('登录已过期，请重新输入 PIN');
        return true;
      }
      return false;
    }

    async function login() {
      const pin = pinInput.value.trim();
      loginButton.disabled = true;
      loginStatusEl.textContent = '正在登录...';

      try {
        const response = await fetch(`/login?pin=${encodeURIComponent(pin)}`, {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (result.ok && result.token) {
          authToken = result.token;
          localStorage.setItem(TOKEN_KEY, authToken);
          pinInput.value = '';
          showConsole();
        } else {
          loginStatusEl.textContent = 'PIN 错误';
        }
      } catch (error) {
        loginStatusEl.textContent = '登录失败';
      } finally {
        loginButton.disabled = false;
      }
    }

    async function sendCommand(url) {
      buttons.forEach((button) => button.disabled = true);
      statusEl.textContent = '正在发送...';

      try {
        const response = await fetch(withToken(url), { cache: 'no-store' });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        renderStatus(result.status);
        statusEl.textContent = result.ok ? `${result.message} | ${result.status.lastAck}` : result.message;
        if (result.ok) {
          setWhiteboardToolsVisible(isWhiteboardCommand(url));
          setTimerToolsVisible(isTimerCommand(url));
          setSettingsToolsVisible(isSettingsCommand(url));
          setQuizToolsVisible(isQuizCommand(url));
          updateWhiteboardState(url);
        }
      } catch (error) {
        statusEl.textContent = '设备无响应';
      } finally {
        buttons.forEach((button) => button.disabled = false);
      }
    }
    function renderStatus(status) {
      if (!status) {
        return;
      }

      deviceOnlineEl.textContent = status.online ? '在线' : '离线';
      currentPageEl.textContent = status.pageText;
      setActivePageButton(status.page);
      coursePageEl.textContent = status.courseTotal > 0
        ? `${status.courseCurrent} / ${status.courseTotal}`
        : '未进入教案';
      timerStatusEl.textContent = status.timerDuration > 0
        ? `${timerStateText(status.timerState)} ${formatTimer(status.timerRemaining)} / ${formatTimer(status.timerDuration)}`
        : '未进入计时器';
      lastResponseEl.textContent = status.lastAck || '无';
    }

    function timerStateText(state) {
      if (state === 'RUNNING') return '运行中';
      if (state === 'PAUSED') return '已暂停';
      if (state === 'FINISHED') return '已结束';
      return '就绪';
    }

    function formatTimer(seconds) {
      const value = Math.max(0, Number(seconds) || 0);
      const minutes = Math.floor(value / 60);
      const remain = value % 60;
      return `${String(minutes).padStart(2, '0')}:${String(remain).padStart(2, '0')}`;
    }

    function escapeHtml(text) {
      return String(text || '').replace(/[&<>"']/g, (ch) => ({
        '&': '&amp;',
        '<': '&lt;',
        '>': '&gt;',
        '"': '&quot;',
        "'": '&#39;'
      }[ch]));
    }

    function renderStudents(students) {
      if (!Array.isArray(students) || students.length === 0) {
        studentListEl.innerHTML = '<div class="list-item">暂无学生账号</div>';
        return;
      }

      studentListEl.innerHTML = students.map((student) => {
        const statusClass = student.online ? 'online' : 'offline';
        const statusText = student.online ? '在线' : '离线';
        return `<div class="list-item">
          <span>${escapeHtml(student.username)} <span class="badge ${statusClass}">${statusText}</span></span>
          <button class="inline-button danger-button" data-delete-student="${escapeHtml(student.username)}">删除</button>
        </div>`;
      }).join('');

      studentListEl.querySelectorAll('[data-delete-student]').forEach((button) => {
        button.addEventListener('click', () => deleteStudent(button.dataset.deleteStudent));
      });
    }

    function renderAnswers(answers, question) {
      if (question && question.active) {
        questionStatusEl.textContent = `当前题目：${question.title} | 剩余 ${question.remaining}s`;
      } else if (!questionStatusEl.textContent) {
        questionStatusEl.textContent = '暂无题目';
      }

      if (!Array.isArray(answers) || answers.length === 0) {
        answerListEl.innerHTML = '<div class="list-item">暂无提交</div>';
        return;
      }

      answerListEl.innerHTML = answers.map((answer) => (
        `<div class="list-item"><span>${escapeHtml(answer.username)}</span><span class="badge">${escapeHtml(answer.choice)}</span></div>`
      )).join('');
    }

    function renderTeacherHistory(history) {
      if (!Array.isArray(history) || history.length === 0) {
        teacherHistoryListEl.innerHTML = '<div class="list-item">暂无历史记录</div>';
        return;
      }

      const openQuestions = new Set(Array.from(teacherHistoryListEl.querySelectorAll('details[data-qid][open]'))
        .map((item) => item.dataset.qid));
      const openDetails = new Set(Array.from(teacherHistoryListEl.querySelectorAll('details[data-detail-id][open]'))
        .map((item) => item.dataset.detailId));
      teacherHistoryListEl.innerHTML = history.map((item, index) => {
        const number = history.length - index;
        const rate = `${item.correctRate}%`;
        const qid = String(item.id);
        const detailOpen = openDetails.has(qid) ? ' open' : '';
        const itemOpen = openQuestions.has(qid) ? ' open' : '';
        const answers = Array.isArray(item.answers) ? item.answers : [];
        const answerRows = answers.length === 0
          ? '<div class="list-item">暂无提交</div>'
          : answers.map((answer) => (
            `<div class="list-item"><span>${escapeHtml(answer.username)}</span><span>${escapeHtml(answer.choice)}</span></div>`
          )).join('');
        return `<details class="history-item" data-qid="${escapeHtml(qid)}"${itemOpen}>
          <summary>第 ${number} 题 | 正确率 ${rate} | 提交 ${item.submitted}/${item.studentCount}</summary>
          <details class="history-detail" data-detail-id="${escapeHtml(qid)}"${detailOpen}>
            <summary>${escapeHtml(item.title)}</summary>
            <div class="status-row"><span>A</span><span>${escapeHtml(item.a)}</span></div>
            <div class="status-row"><span>B</span><span>${escapeHtml(item.b)}</span></div>
            <div class="status-row"><span>C</span><span>${escapeHtml(item.c)}</span></div>
            <div class="status-row"><span>D</span><span>${escapeHtml(item.d)}</span></div>
            <div class="status-row"><span>正确答案</span><span>${escapeHtml(item.answer || '未设置')}</span></div>
            ${answerRows}
          </details>
        </details>`;
      }).join('');
    }

    async function refreshClassroom() {
      if (!authToken) {
        return;
      }

      try {
        const response = await fetch(withToken('/teacher/classroom'), { cache: 'no-store' });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        renderStudents(result.students);
        renderAnswers(result.answers, result.question);
        renderTeacherHistory(result.history);
      } catch (error) {
        studentStatusEl.textContent = '学生状态查询失败';
      }
    }

    function normalizeQuestionLine(line) {
      return String(line || '').replace(/^\s+|\s+$/g, '');
    }

    function parseAnswer(text) {
      const match = String(text || '').toUpperCase().match(/[A-D]/);
      return match ? match[0] : '';
    }

    function stripInlineAnswer(title) {
      return title
        .replace(/[（(]\s*[A-D]\s*[）)]\s*$/i, '')
        .replace(/[：:]\s*[A-D]\s*$/i, '')
        .replace(/\s+[A-D]\s*$/i, '')
        .trim();
    }

    function parseTemplateQuestion(text) {
      const lines = String(text || '')
        .replace(/\r/g, '\n')
        .split('\n')
        .map(normalizeQuestionLine)
        .filter(Boolean);
      let inChoiceSection = false;
      let question = null;

      for (const line of lines) {
        if (/^(选择题|单选题|多选题)/.test(line)) {
          inChoiceSection = true;
          continue;
        }
        if (!inChoiceSection) {
          continue;
        }
        if (/^(判断题|填空题|名词解释|简答题|论述题|阅读题|完型|十五选十)/.test(line)) {
          break;
        }

        const titleMatch = line.match(/^\d+[\.\、]\s*(.+)$/);
        if (titleMatch && !question) {
          const rawTitle = titleMatch[1].trim();
          const inlineAnswer = rawTitle.match(/[：:\s（(]([A-D]{1,4})[）)]?\s*$/i);
          question = {
            title: stripInlineAnswer(rawTitle),
            a: '',
            b: '',
            c: '',
            d: '',
            answer: inlineAnswer ? parseAnswer(inlineAnswer[1]) : ''
          };
          continue;
        }

        if (!question) {
          continue;
        }

        const optionMatch = line.match(/^([A-D])[\.\、]\s*(.+)$/i);
        if (optionMatch) {
          question[optionMatch[1].toLowerCase()] = optionMatch[2].trim();
          continue;
        }

        const answerMatch = line.match(/^答案\s*[：:]\s*(.+)$/);
        if (answerMatch) {
          question.answer = parseAnswer(answerMatch[1]);
          break;
        }
      }

      if (!question || !question.title || !question.a || !question.b ||
          !question.c || !question.d) {
        return null;
      }
      return question;
    }

    function importQuestionFromTemplate() {
      const question = parseTemplateQuestion(questionImportInput.value);
      if (!question) {
        questionStatusEl.textContent = '未识别到完整选择题';
        return;
      }

      questionTitleInput.value = question.title;
      optionAInput.value = question.a;
      optionBInput.value = question.b;
      optionCInput.value = question.c;
      optionDInput.value = question.d;
      answerInput.value = question.answer || '';
      questionStatusEl.textContent = '已导入第一道选择题';
    }

    async function addStudent() {
      const username = studentNameInput.value.trim();
      const password = studentPasswordInput.value.trim();
      addStudentButton.disabled = true;
      studentStatusEl.textContent = '正在添加...';

      try {
        const response = await fetch(withToken(`/teacher/student/add?username=${encodeURIComponent(username)}&password=${encodeURIComponent(password)}`), {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        studentStatusEl.textContent = result.message || (result.ok ? '已添加' : '添加失败');
        if (result.ok) {
          studentNameInput.value = '';
          studentPasswordInput.value = '';
          renderStudents(result.students);
          renderTeacherHistory(result.history);
        }
      } catch (error) {
        studentStatusEl.textContent = '添加失败';
      } finally {
        addStudentButton.disabled = false;
      }
    }

    async function deleteStudent(username) {
      try {
        const response = await fetch(withToken(`/teacher/student/delete?username=${encodeURIComponent(username)}`), {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        studentStatusEl.textContent = result.message || (result.ok ? '已删除' : '删除失败');
        if (result.students) {
          renderStudents(result.students);
        }
        if (result.history) {
          renderTeacherHistory(result.history);
        }
      } catch (error) {
        studentStatusEl.textContent = '删除失败';
      }
    }

    async function sendQuestion() {
      const params = new URLSearchParams({
        title: questionTitleInput.value.trim(),
        a: optionAInput.value.trim(),
        b: optionBInput.value.trim(),
        c: optionCInput.value.trim(),
        d: optionDInput.value.trim(),
        answer: answerInput.value,
        showAnswer: showAnswerInput.value,
        duration: durationInput.value
      });
      sendQuestionButton.disabled = true;
      questionStatusEl.textContent = '正在发送...';

      try {
        const response = await fetch(withToken(`/teacher/question/send?${params.toString()}`), {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        questionStatusEl.textContent = result.message || (result.ok ? '已发送' : '发送失败');
        if (result.ok) {
          renderAnswers(result.answers, result.question);
          renderTeacherHistory(result.history);
        }
      } catch (error) {
        questionStatusEl.textContent = '发送失败';
      } finally {
        sendQuestionButton.disabled = false;
      }
    }

    async function showQuestionResult() {
      showQuestionResultButton.disabled = true;
      questionStatusEl.textContent = '正在同步统计...';

      try {
        const response = await fetch(withToken('/teacher/question/result'), {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        questionStatusEl.textContent = result.message || (result.ok ? '已同步统计' : '同步失败');
        if (result.ok) {
          renderAnswers(result.answers, result.question);
          renderTeacherHistory(result.history);
        }
      } catch (error) {
        questionStatusEl.textContent = '同步统计失败';
      } finally {
        showQuestionResultButton.disabled = false;
      }
    }

    async function clearTeacherHistory() {
      clearHistoryButton.disabled = true;
      try {
        const response = await fetch(withToken('/teacher/history/clear'), {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        renderTeacherHistory(result.history);
        questionStatusEl.textContent = result.message || '历史记录已清除';
      } catch (error) {
        questionStatusEl.textContent = '清除历史失败';
      } finally {
        clearHistoryButton.disabled = false;
      }
    }

    async function refreshStatus() {
      if (!authToken) {
        return;
      }

      try {
        const response = await fetch(withToken('/status'), { cache: 'no-store' });
        const result = await response.json();
        if (handleUnauthorized(result)) {
          return;
        }
        renderStatus(result.status);
        refreshClassroom();
      } catch (error) {
        renderStatus({ online: false, pageText: '未知', courseCurrent: 0, courseTotal: 0, lastAck: '状态查询失败' });
      }
    }

    buttons.forEach((button) => {
      button.addEventListener('click', () => sendCommand(button.dataset.url));
    });

    brightnessSlider.addEventListener('input', () => {
      brightnessValue.textContent = brightnessSlider.value;
      if (brightnessSendTimer) {
        clearTimeout(brightnessSendTimer);
      }
      brightnessSendTimer = setTimeout(() => {
        sendCommand(`/cmd?action=brightness_${brightnessSlider.value}`);
      }, 180);
    });

    drawCanvas.addEventListener('pointerdown', (event) => {
      event.preventDefault();
      drawCanvas.setPointerCapture(event.pointerId);
      const point = canvasPoint(event);
      drawing = true;
      lastPoint = point;
      lastSentPoint = point;
      lastSentAt = performance.now();
      beginLocalStroke(point);
      sendDrawPoint('B', point);
    });

    drawCanvas.addEventListener('pointermove', (event) => {
      if (!drawing) {
        return;
      }

      event.preventDefault();
      const point = canvasPoint(event);
      if (lastPoint && point.x === lastPoint.x && point.y === lastPoint.y) {
        return;
      }

      moveLocalStroke(point);
      lastPoint = point;

      const now = performance.now();
      const dx = lastSentPoint ? point.x - lastSentPoint.x : 999;
      const dy = lastSentPoint ? point.y - lastSentPoint.y : 999;
      if ((dx * dx + dy * dy) >= 4 || now - lastSentAt >= 16) {
        sendDrawPoint('M', point);
        lastSentPoint = point;
        lastSentAt = now;
      }
    });

    function endPointerStroke(event) {
      if (!drawing) {
        return;
      }

      event.preventDefault();
      const point = canvasPoint(event);
      moveLocalStroke(point);
      sendDrawPoint('E', point);
      drawing = false;
      lastPoint = null;
      lastSentPoint = null;
    }

    drawCanvas.addEventListener('pointerup', endPointerStroke);
    drawCanvas.addEventListener('pointercancel', endPointerStroke);
    drawCanvas.addEventListener('pointerleave', endPointerStroke);

    loginButton.addEventListener('click', login);
    addStudentButton.addEventListener('click', addStudent);
    importQuestionButton.addEventListener('click', importQuestionFromTemplate);
    sendQuestionButton.addEventListener('click', sendQuestion);
    showQuestionResultButton.addEventListener('click', showQuestionResult);
    clearHistoryButton.addEventListener('click', clearTeacherHistory);
    pinInput.addEventListener('keydown', (event) => {
      if (event.key === 'Enter') {
        login();
      }
    });

    if (authToken) {
      showConsole();
    } else {
      showLogin();
    }
  </script>
</body>
</html>
)HTML";

const char STUDENT_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="zh-CN">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>学生端</title>
  <style>
    * { box-sizing: border-box; }
    body {
      margin: 0;
      font-family: Arial, "Microsoft YaHei", sans-serif;
      background: #000;
      color: #0f172a;
    }
    main {
      width: min(600px, 100vw);
      min-height: 100vh;
      margin: 0 auto;
      padding: 0 24px 24px;
      background: #eef3f8;
    }
    h1 {
      margin: 0 -24px 24px;
      padding: 18px 24px;
      min-height: 72px;
      background: #0f172a;
      color: #fff;
      font-size: 24px;
      line-height: 36px;
    }
    .panel {
      margin-top: 18px;
      padding: 16px;
      border: 1px solid #d9e2ec;
      border-radius: 8px;
      background: #fff;
    }
    label {
      display: block;
      margin-bottom: 8px;
      color: #334155;
      font-size: 16px;
      font-weight: 600;
    }
    input {
      width: 100%;
      min-height: 48px;
      margin-bottom: 12px;
      padding: 0 12px;
      border: 1px solid #cbd5e1;
      border-radius: 8px;
      font-size: 18px;
    }
    button {
      width: 100%;
      min-height: 52px;
      margin-top: 10px;
      border: 0;
      border-radius: 8px;
      background: #1e3a8a;
      color: #fff;
      font-size: 18px;
      font-weight: 600;
    }
    button:disabled { opacity: 0.65; }
    .choice { background: #e2e8f0; color: #0f172a; }
    #appView { display: none; }
    #status { min-height: 24px; margin-top: 12px; color: #475569; }
    .question-title {
      margin: 0 0 14px;
      font-size: 18px;
      font-weight: 700;
      line-height: 1.5;
    }
    .history-item {
      padding: 10px 0;
      border-bottom: 1px solid #e2e8f0;
      font-size: 15px;
    }
    .history-item:last-child { border-bottom: 0; }
    .history-item summary { font-weight: 700; }
    .history-row {
      display: flex;
      justify-content: space-between;
      gap: 12px;
      padding: 6px 0;
      color: #475569;
    }
  </style>
</head>
<body>
  <main>
    <h1>学生端</h1>
    <div id="loginView" class="panel">
      <label for="usernameInput">账号</label>
      <input id="usernameInput" autocomplete="username">
      <label for="passwordInput">密码</label>
      <input id="passwordInput" type="password" autocomplete="current-password">
      <button id="loginButton">登录</button>
      <div id="loginStatus">等待登录</div>
    </div>
    <div id="appView">
      <div class="panel">
        <div id="studentName"></div>
        <div id="status">等待题目</div>
      </div>
      <div id="questionPanel" class="panel">
        <p id="questionTitle" class="question-title">暂无题目</p>
        <button class="choice" data-choice="A" id="choiceA"></button>
        <button class="choice" data-choice="B" id="choiceB"></button>
        <button class="choice" data-choice="C" id="choiceC"></button>
        <button class="choice" data-choice="D" id="choiceD"></button>
      </div>
      <div class="panel">
        <p class="question-title">历史记录</p>
        <div id="studentHistoryList"></div>
      </div>
    </div>
  </main>
  <script>
    const TOKEN_KEY = 'studentToken';
    const USER_KEY = 'studentUsername';
    const HISTORY_KEY = 'studentQuestionHistory';
    const HISTORY_VERSION_KEY = 'studentHistoryVersion';
    const loginView = document.getElementById('loginView');
    const appView = document.getElementById('appView');
    const usernameInput = document.getElementById('usernameInput');
    const passwordInput = document.getElementById('passwordInput');
    const loginButton = document.getElementById('loginButton');
    const loginStatus = document.getElementById('loginStatus');
    const studentName = document.getElementById('studentName');
    const statusEl = document.getElementById('status');
    const questionTitle = document.getElementById('questionTitle');
    const studentHistoryList = document.getElementById('studentHistoryList');
    const choices = Array.from(document.querySelectorAll('[data-choice]'));
    let token = localStorage.getItem(TOKEN_KEY) || '';
    let username = localStorage.getItem(USER_KEY) || '';
    let currentQuestionId = 0;
    let currentQuestion = null;
    let localRemaining = 0;
    let questionEndAt = 0;
    let submittedChoice = '';
    let localHistoryVersion = 0;
    let questionTimer = 0;
    let heartbeatTimer = 0;
    let countdownTimer = 0;

    function withToken(url) {
      const separator = url.includes('?') ? '&' : '?';
      return `${url}${separator}token=${encodeURIComponent(token)}`;
    }

    function showLogin(message) {
      token = '';
      localStorage.removeItem(TOKEN_KEY);
      if (questionTimer) {
        clearInterval(questionTimer);
        questionTimer = 0;
      }
      if (heartbeatTimer) {
        clearInterval(heartbeatTimer);
        heartbeatTimer = 0;
      }
      if (countdownTimer) {
        clearInterval(countdownTimer);
        countdownTimer = 0;
      }
      loginView.style.display = 'block';
      appView.style.display = 'none';
      loginStatus.textContent = message || '等待登录';
    }

    function showApp() {
      loginView.style.display = 'none';
      appView.style.display = 'block';
      studentName.textContent = `当前学生：${username}`;
      localHistoryVersion = Number(localStorage.getItem(historyVersionKey()) || 0);
      refreshQuestion();
      if (!questionTimer) {
        questionTimer = setInterval(refreshQuestion, 2000);
      }
      if (!heartbeatTimer) {
        heartbeatTimer = setInterval(sendHeartbeat, 3000);
      }
      if (!countdownTimer) {
        countdownTimer = setInterval(tickCountdown, 1000);
      }
      renderStudentHistory();
      sendHeartbeat();
    }

    async function login() {
      loginButton.disabled = true;
      loginStatus.textContent = '正在登录...';
      try {
        const params = new URLSearchParams({
          username: usernameInput.value.trim(),
          password: passwordInput.value.trim()
        });
        const response = await fetch(`/student/login?${params.toString()}`, {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (result.ok && result.token) {
          token = result.token;
          username = result.username;
          localStorage.setItem(TOKEN_KEY, token);
          localStorage.setItem(USER_KEY, username);
          passwordInput.value = '';
          showApp();
        } else {
          loginStatus.textContent = result.message || '账号或密码错误';
        }
      } catch (error) {
        loginStatus.textContent = '登录失败';
      } finally {
        loginButton.disabled = false;
      }
    }

    async function sendHeartbeat() {
      if (!token) return;
      try {
        const response = await fetch(withToken('/student/heartbeat'), {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (!result.ok) showLogin('登录已过期');
      } catch (error) {}
    }

    function escapeHtml(text) {
      return String(text || '').replace(/[&<>"']/g, (ch) => ({
        '&': '&amp;',
        '<': '&lt;',
        '>': '&gt;',
        '"': '&quot;',
        "'": '&#39;'
      }[ch]));
    }

    function historyKey() {
      return `${HISTORY_KEY}:${username}`;
    }

    function historyVersionKey() {
      return `${HISTORY_VERSION_KEY}:${username}`;
    }

    function readStudentHistory() {
      try {
        return JSON.parse(localStorage.getItem(historyKey()) || '[]');
      } catch (error) {
        return [];
      }
    }

    function writeStudentHistory(history) {
      localStorage.setItem(historyKey(), JSON.stringify(history.slice(0, 20)));
    }

    function syncHistoryVersion(serverVersion) {
      const nextVersion = Number(serverVersion) || 0;
      if (!localHistoryVersion) {
        localHistoryVersion = Number(localStorage.getItem(historyVersionKey()) || 0);
      }
      if (nextVersion === 0 || nextVersion === localHistoryVersion) {
        return;
      }

      localStorage.removeItem(historyKey());
      localStorage.setItem(historyVersionKey(), String(nextVersion));
      localHistoryVersion = nextVersion;
      renderStudentHistory();
    }

    function saveStudentHistory(choice, question, state) {
      if (!question || !question.active) {
        return;
      }

      const history = readStudentHistory().filter((item) => item.id !== question.id);
      history.unshift({
        id: question.id,
        title: question.title,
        a: question.a,
        b: question.b,
        c: question.c,
        d: question.d,
        choice: choice || '',
        state: state || (choice ? '已答' : '未答'),
        answer: question.answer || ''
      });
      writeStudentHistory(history);
      renderStudentHistory();
    }

    function renderStudentHistory() {
      const history = readStudentHistory();
      if (history.length === 0) {
        studentHistoryList.innerHTML = '<div class="history-item">暂无历史记录</div>';
        return;
      }

      const openItems = new Set(Array.from(studentHistoryList.querySelectorAll('details[data-qid][open]'))
        .map((item) => item.dataset.qid));
      studentHistoryList.innerHTML = history.map((item, index) => (
        `<details class="history-item" data-qid="${escapeHtml(String(item.id))}"${openItems.has(String(item.id)) ? ' open' : ''}>
          <summary>第 ${history.length - index} 题 | ${escapeHtml(item.state || '已答')} ${item.choice ? '| 我的选择 ' + escapeHtml(item.choice) : ''}</summary>
          <div class="history-row"><span>题目</span><span>${escapeHtml(item.title)}</span></div>
          <div class="history-row"><span>A</span><span>${escapeHtml(item.a)}</span></div>
          <div class="history-row"><span>B</span><span>${escapeHtml(item.b)}</span></div>
          <div class="history-row"><span>C</span><span>${escapeHtml(item.c)}</span></div>
          <div class="history-row"><span>D</span><span>${escapeHtml(item.d)}</span></div>
          <div class="history-row"><span>正确答案</span><span>${escapeHtml(item.answer || '未公布')}</span></div>
        </details>`
      )).join('');
    }

    function tickCountdown() {
      if (!currentQuestion || !currentQuestion.active || submittedChoice) {
        return;
      }

      localRemaining = Math.max(0, Math.ceil((questionEndAt - Date.now()) / 1000));
      statusEl.textContent = localRemaining > 0 ? `剩余时间：${localRemaining}s` : '已超时';
      choices.forEach((button) => button.disabled = localRemaining <= 0);
      if (localRemaining <= 0) {
        saveStudentHistory('', currentQuestion, '已超时');
      }
    }

    function renderQuestion(question) {
      if (!question || !question.active) {
        currentQuestionId = 0;
        currentQuestion = null;
        localRemaining = 0;
        questionEndAt = 0;
        submittedChoice = '';
        questionTitle.textContent = '暂无题目';
        statusEl.textContent = '等待题目';
        choices.forEach((button) => {
          button.textContent = button.dataset.choice;
          button.disabled = true;
        });
        return;
      }

      if (currentQuestionId !== question.id) {
        submittedChoice = '';
      }
      currentQuestionId = question.id;
      currentQuestion = question;
      localRemaining = Number(question.remaining) || 0;
      if (question.serverNow !== undefined && question.endAt !== undefined) {
        questionEndAt = Date.now() + Math.max(0, Number(question.endAt) - Number(question.serverNow));
      } else {
        questionEndAt = Date.now() + localRemaining * 1000;
      }
      questionTitle.textContent = question.title;
      document.getElementById('choiceA').textContent = `A. ${question.a}`;
      document.getElementById('choiceB').textContent = `B. ${question.b}`;
      document.getElementById('choiceC').textContent = `C. ${question.c}`;
      document.getElementById('choiceD').textContent = `D. ${question.d}`;
      choices.forEach((button) => button.disabled = question.expired || Boolean(submittedChoice));
    }

    function answerStatusText(result) {
      if (!result.submitted) {
        if (result.question && result.question.expired) {
          return '已超时';
        }
        return `剩余时间：${result.question ? result.question.remaining : 0}s`;
      }

      submittedChoice = result.choice || '';
      let text = `已提交：${result.choice}`;
      if (result.question && result.question.showAnswer && result.question.answer) {
        text += ` | 正确答案：${result.question.answer}`;
      }
      return text;
    }

    async function refreshQuestion() {
      if (!token) return;
      try {
        const response = await fetch(withToken('/student/question'), { cache: 'no-store' });
        const result = await response.json();
        if (!result.ok) {
          showLogin('登录已过期');
          return;
        }
        syncHistoryVersion(result.historyVersion);
        renderQuestion(result.question);
        if (result.submitted) {
          saveStudentHistory(result.choice, result.question, '已答');
        } else if (result.question && result.question.expired) {
          saveStudentHistory('', result.question, '已超时');
        }
        statusEl.textContent = answerStatusText(result);
      } catch (error) {
        statusEl.textContent = '题目查询失败';
      }
    }

    async function submitAnswer(choice) {
      if (!currentQuestionId) return;
      choices.forEach((button) => button.disabled = true);
      statusEl.textContent = '正在提交...';
      try {
        const response = await fetch(withToken(`/student/answer?choice=${choice}`), {
          method: 'POST',
          cache: 'no-store'
        });
        const result = await response.json();
        if (!result.ok) {
          statusEl.textContent = result.message || '提交失败';
          return;
        }
        statusEl.textContent = result.message || `已提交：${choice}`;
        submittedChoice = choice;
        await refreshQuestion();
      } catch (error) {
        statusEl.textContent = '提交失败';
      } finally {
        choices.forEach((button) => button.disabled = Boolean(submittedChoice) || localRemaining <= 0);
      }
    }

    loginButton.addEventListener('click', login);
    passwordInput.addEventListener('keydown', (event) => {
      if (event.key === 'Enter') login();
    });
    choices.forEach((button) => {
      button.addEventListener('click', () => submitAnswer(button.dataset.choice));
    });

    if (token) {
      showApp();
    } else {
      showLogin();
    }
  </script>
</body>
</html>
)HTML";

const CommandItem *find_command(const CommandItem *items, size_t count,
                                const String &key) {
  for (size_t i = 0; i < count; ++i) {
    if (key == items[i].key) {
      return &items[i];
    }
  }
  return nullptr;
}

String json_escape(const String &text) {
  String escaped;

  for (size_t i = 0; i < text.length(); ++i) {
    char ch = text[i];

    if (ch == '"' || ch == '\\') {
      escaped += '\\';
      escaped += ch;
    } else if (ch == '\n') {
      escaped += "\\n";
    } else if (ch == '\r') {
      escaped += "\\r";
    } else {
      escaped += ch;
    }
  }

  return escaped;
}

String limited_arg(const char *name) {
  if (!server.hasArg(name)) {
    return "";
  }

  String value = server.arg(name);
  value.trim();
  if (value.length() > MAX_TEXT_LEN) {
    value = value.substring(0, MAX_TEXT_LEN);
  }
  return value;
}

int find_student_index(const String &username) {
  for (int i = 0; i < MAX_STUDENTS; ++i) {
    if (students[i].used && students[i].username == username) {
      return i;
    }
  }
  return -1;
}

int find_free_student_index() {
  for (int i = 0; i < MAX_STUDENTS; ++i) {
    if (!students[i].used) {
      return i;
    }
  }
  return -1;
}

bool student_online(const StudentAccount &student) {
  return student.last_seen_ms > 0 &&
         (millis() - student.last_seen_ms <= STUDENT_ONLINE_TIMEOUT_MS);
}

String students_json() {
  String body = "\"students\":[";
  bool first = true;

  for (int i = 0; i < MAX_STUDENTS; ++i) {
    if (!students[i].used) {
      continue;
    }

    if (!first) {
      body += ",";
    }
    first = false;

    body += "{\"username\":\"";
    body += json_escape(students[i].username);
    body += "\",\"online\":";
    body += student_online(students[i]) ? "true" : "false";
    body += "}";
  }

  body += "]";
  return body;
}

String question_json(bool include_answer) {
  String body = "\"question\":{";
  uint32_t now_ms = millis();
  uint32_t elapsed_sec = 0;
  uint32_t remaining_sec = 0;
  uint32_t end_ms = current_question.start_ms +
                    current_question.duration_sec * 1000UL;

  if (current_question.active && current_question.start_ms > 0) {
    elapsed_sec = (now_ms - current_question.start_ms) / 1000;
    if (elapsed_sec < current_question.duration_sec) {
      remaining_sec = current_question.duration_sec - elapsed_sec;
    }
  }

  body += "\"active\":";
  body += current_question.active ? "true" : "false";
  body += ",\"id\":";
  body += current_question.id;
  body += ",\"title\":\"";
  body += json_escape(current_question.title);
  body += "\",\"a\":\"";
  body += json_escape(current_question.option_a);
  body += "\",\"b\":\"";
  body += json_escape(current_question.option_b);
  body += "\",\"c\":\"";
  body += json_escape(current_question.option_c);
  body += "\",\"d\":\"";
  body += json_escape(current_question.option_d);
  body += "\",\"duration\":";
  body += current_question.duration_sec;
  body += ",\"serverNow\":";
  body += now_ms;
  body += ",\"endAt\":";
  body += current_question.active ? end_ms : 0;
  body += ",\"remaining\":";
  body += remaining_sec;
  body += ",\"expired\":";
  body += current_question.active && remaining_sec == 0 ? "true" : "false";
  body += ",\"showAnswer\":";
  body += current_question.show_answer ? "true" : "false";
  body += ",\"answer\":\"";
  body += include_answer && current_question.show_answer
              ? json_escape(current_question.answer)
              : "";
  body += "\"}";

  return body;
}

String answers_json() {
  String body = "\"answers\":[";
  bool first = true;

  for (int i = 0; i < MAX_ANSWERS; ++i) {
    if (!answers[i].used || answers[i].question_id != current_question.id) {
      continue;
    }

    if (!first) {
      body += ",";
    }
    first = false;

    body += "{\"username\":\"";
    body += json_escape(answers[i].username);
    body += "\",\"choice\":\"";
    body += json_escape(answers[i].choice);
    body += "\"}";
  }

  body += "]";
  return body;
}

int student_count() {
  int count = 0;
  for (int i = 0; i < MAX_STUDENTS; ++i) {
    if (students[i].used) {
      ++count;
    }
  }
  return count;
}

String history_answers_json(int history_index) {
  String body = "\"answers\":[";
  bool first = true;

  for (int i = 0; i < MAX_ANSWERS; ++i) {
    if (!answer_history[history_index][i].used) {
      continue;
    }

    if (!first) {
      body += ",";
    }
    first = false;

    body += "{\"username\":\"";
    body += json_escape(answer_history[history_index][i].username);
    body += "\",\"choice\":\"";
    body += json_escape(answer_history[history_index][i].choice);
    body += "\"}";
  }

  body += "]";
  return body;
}

String history_json() {
  String body = "\"history\":[";
  bool first_question = true;
  int total_students = student_count();

  for (int offset = 0; offset < MAX_QUESTION_HISTORY; ++offset) {
    int index = current_history_index - offset;
    if (index < 0) {
      index += MAX_QUESTION_HISTORY;
    }

    if (!question_history[index].active) {
      continue;
    }

    int submitted = 0;
    int correct = 0;
    for (int answer_index = 0; answer_index < MAX_ANSWERS; ++answer_index) {
      if (!answer_history[index][answer_index].used) {
        continue;
      }
      ++submitted;
      if (question_history[index].answer.length() > 0 &&
          answer_history[index][answer_index].choice == question_history[index].answer) {
        ++correct;
      }
    }

    int correct_rate = submitted > 0 ? (correct * 100) / submitted : 0;
    if (!first_question) {
      body += ",";
    }
    first_question = false;

    body += "{\"id\":";
    body += question_history[index].id;
    body += ",\"title\":\"";
    body += json_escape(question_history[index].title);
    body += "\",\"a\":\"";
    body += json_escape(question_history[index].option_a);
    body += "\",\"b\":\"";
    body += json_escape(question_history[index].option_b);
    body += "\",\"c\":\"";
    body += json_escape(question_history[index].option_c);
    body += "\",\"d\":\"";
    body += json_escape(question_history[index].option_d);
    body += "\",\"answer\":\"";
    body += json_escape(question_history[index].answer);
    body += "\",\"submitted\":";
    body += submitted;
    body += ",\"studentCount\":";
    body += total_students;
    body += ",\"correctRate\":";
    body += correct_rate;
    body += ",";
    body += history_answers_json(index);
    body += "}";
  }

  body += "]";
  return body;
}

String classroom_json(bool ok, const String &message) {
  String body = "{";
  body += "\"ok\":";
  body += ok ? "true" : "false";
  body += ",\"message\":\"";
  body += json_escape(message);
  body += "\",\"historyVersion\":";
  body += history_version;
  body += "\",";
  body += students_json();
  body += ",";
  body += question_json(true);
  body += ",";
  body += answers_json();
  body += ",";
  body += history_json();
  body += "}";
  return body;
}

String student_admin_json(bool ok, const String &message) {
  String body = "{";
  body += "\"ok\":";
  body += ok ? "true" : "false";
  body += ",\"message\":\"";
  body += json_escape(message);
  body += "\",\"historyVersion\":";
  body += history_version;
  body += ",";
  body += students_json();
  body += ",";
  body += history_json();
  body += "}";
  return body;
}

void clear_answers() {
  for (int i = 0; i < MAX_ANSWERS; ++i) {
    answers[i] = StudentAnswer();
  }
}

void clear_question_history() {
  for (int i = 0; i < MAX_QUESTION_HISTORY; ++i) {
    question_history[i] = ChoiceQuestion();
    for (int j = 0; j < MAX_ANSWERS; ++j) {
      answer_history[i][j] = StudentAnswer();
    }
  }
  current_history_index = -1;
}

int find_answer_index(const String &username, uint32_t question_id) {
  for (int i = 0; i < MAX_ANSWERS; ++i) {
    if (answers[i].used && answers[i].username == username &&
        answers[i].question_id == question_id) {
      return i;
    }
  }
  return -1;
}

int find_free_answer_index() {
  for (int i = 0; i < MAX_ANSWERS; ++i) {
    if (!answers[i].used) {
      return i;
    }
  }
  return -1;
}

void sync_current_answer_to_history(const StudentAnswer &answer) {
  if (current_history_index < 0) {
    return;
  }

  int target_index = -1;
  for (int i = 0; i < MAX_ANSWERS; ++i) {
    if (answer_history[current_history_index][i].used &&
        answer_history[current_history_index][i].username == answer.username &&
        answer_history[current_history_index][i].question_id == answer.question_id) {
      target_index = i;
      break;
    }
  }

  if (target_index < 0) {
    for (int i = 0; i < MAX_ANSWERS; ++i) {
      if (!answer_history[current_history_index][i].used) {
        target_index = i;
        break;
      }
    }
  }

  if (target_index >= 0) {
    answer_history[current_history_index][target_index] = answer;
  }
}

int authorized_student_index() {
  if (!server.hasArg("token")) {
    return -1;
  }

  String token = server.arg("token");
  for (int i = 0; i < MAX_STUDENTS; ++i) {
    if (!students[i].used || students[i].token.length() == 0 ||
        students[i].token != token) {
      continue;
    }

    if (millis() - students[i].token_active_ms > STUDENT_AUTH_TIMEOUT_MS) {
      students[i].token = "";
      return -1;
    }

    students[i].token_active_ms = millis();
    students[i].last_seen_ms = millis();
    return i;
  }

  return -1;
}

String page_text(const String &page) {
  if (page == "HOME") {
    return "主页";
  }
  if (page == "WHITEBOARD") {
    return "白板";
  }
  if (page == "LESSON") {
    return "教案";
  }
  if (page == "TIMER") {
    return "计时器";
  }
  if (page == "QUIZ") {
    return "答题页";
  }
  if (page == "SETTINGS") {
    return "设置";
  }
  return "未知";
}

String status_json() {
  bool online = device_status.online &&
                (millis() - device_status.last_response_ms <= ONLINE_TIMEOUT_MS);
  String body = "\"status\":{";

  body += "\"online\":";
  body += online ? "true" : "false";
  body += ",\"page\":\"";
  body += json_escape(device_status.page);
  body += "\",\"pageText\":\"";
  body += json_escape(page_text(device_status.page));
  body += "\",\"courseCurrent\":";
  body += device_status.course_current;
  body += ",\"courseTotal\":";
  body += device_status.course_total;
  body += ",\"timerState\":\"";
  body += json_escape(device_status.timer_state);
  body += "\",\"timerRemaining\":";
  body += device_status.timer_remaining;
  body += ",\"timerDuration\":";
  body += device_status.timer_duration;
  body += ",\"lastAck\":\"";
  body += json_escape(device_status.last_ack);
  body += "\"}";

  return body;
}

String generate_token() {
  String token;

  token += String(esp_random(), HEX);
  token += String(millis(), HEX);
  token += String(esp_random(), HEX);
  return token;
}

bool token_expired() {
  return auth_token.length() == 0 ||
         (millis() - auth_last_active_ms > AUTH_TIMEOUT_MS);
}

bool token_authorized() {
  if (!server.hasArg("token") || token_expired()) {
    auth_token = "";
    return false;
  }

  if (server.arg("token") != auth_token) {
    return false;
  }

  auth_last_active_ms = millis();
  return true;
}

void send_unauthorized() {
  server.send(401,
              "application/json; charset=utf-8",
              "{\"ok\":false,\"error\":\"unauthorized\"}");
}

void update_status_from_ack(const String &ack) {
  int page_pos = ack.indexOf(";PAGE=");
  int course_pos = ack.indexOf(";COURSE=");
  int timer_pos = ack.indexOf(";TIMER=");

  device_status.online = true;
  device_status.last_ack = ack;
  device_status.last_response_ms = millis();

  if (page_pos >= 0) {
    int page_start = page_pos + 6;
    int page_end = ack.indexOf(';', page_start);
    if (page_end < 0) {
      page_end = ack.length();
    }
    device_status.page = ack.substring(page_start, page_end);
  }

  if (course_pos >= 0) {
    int course_start = course_pos + 8;
    int slash_pos = ack.indexOf('/', course_start);
    int course_end = ack.indexOf(';', course_start);
    if (course_end < 0) {
      course_end = ack.length();
    }

    if (slash_pos > course_start && slash_pos < course_end) {
      device_status.course_current = ack.substring(course_start, slash_pos).toInt();
      device_status.course_total = ack.substring(slash_pos + 1, course_end).toInt();
    }
  }

  if (timer_pos >= 0) {
    int timer_start = timer_pos + 7;
    int timer_end = ack.indexOf(';', timer_start);
    if (timer_end < 0) {
      timer_end = ack.length();
    }

    String timer_payload = ack.substring(timer_start, timer_end);
    int first_comma = timer_payload.indexOf(',');
    int second_comma = timer_payload.indexOf(',', first_comma + 1);
    if (first_comma > 0 && second_comma > first_comma) {
      device_status.timer_state = timer_payload.substring(0, first_comma);
      device_status.timer_remaining = timer_payload.substring(first_comma + 1, second_comma).toInt();
      device_status.timer_duration = timer_payload.substring(second_comma + 1).toInt();
    }
  }
}

void drain_uart_rx() {
  while (ART_UART.available() > 0) {
    ART_UART.read();
  }
}

bool read_ack_line(String &ack) {
  ack = "";
  String line;
  uint32_t start_ms = millis();

  while (millis() - start_ms < ACK_TIMEOUT_MS) {
    while (ART_UART.available() > 0) {
      char ch = static_cast<char>(ART_UART.read());

      if (ch == '\r') {
        continue;
      }

      if (ch == '\n') {
        line.trim();
        if (line.startsWith("ACK:")) {
          ack = line;
          return true;
        }

        line = "";
        continue;
      }

      line += ch;
    }

    delay(1);
  }

  ack.trim();
  return false;
}

void report_control_url() {
  ART_UART.print("DATA:NET:AP,");
  ART_UART.print(WiFi.softAPIP());
  ART_UART.print(",");
  ART_UART.print(WiFi.softAPgetStationNum() > 0 ? "1" : "0");
  ART_UART.print("\r\n");
  last_net_report_ms = millis();
}

bool send_command_and_wait_ack(const char *command, String &ack) {
  drain_uart_rx();

  ART_UART.print(command);
  ART_UART.print("\r\n");

  if (read_ack_line(ack)) {
    update_status_from_ack(ack);
    return true;
  }

  device_status.online = false;
  return false;
}

void send_draw_command(char type, int x, int y) {
  x = constrain(x, 0, WHITEBOARD_DRAW_WIDTH - 1);
  y = constrain(y, 0, WHITEBOARD_DRAW_HEIGHT - 1);

  ART_UART.print("CMD:WB:");
  ART_UART.print(type);
  ART_UART.print(":");
  ART_UART.print(x);
  ART_UART.print(":");
  ART_UART.print(y);
  ART_UART.print("\r\n");

  device_status.online = true;
  device_status.last_response_ms = millis();
}

String quiz_uart_text(const String &text) {
  String value = text;
  value.replace("\r", " ");
  value.replace("\n", " ");
  return value;
}

void send_quiz_line(const String &line) {
  ART_UART.print(line);
  ART_UART.print("\r\n");
  device_status.online = true;
  device_status.last_response_ms = millis();
}

uint32_t current_question_remaining() {
  if (!current_question.active || current_question.start_ms == 0) {
    return 0;
  }

  uint32_t elapsed = (millis() - current_question.start_ms) / 1000;
  if (elapsed >= current_question.duration_sec) {
    return 0;
  }
  return current_question.duration_sec - elapsed;
}

void count_current_answers(int counts[4]) {
  for (int i = 0; i < 4; ++i) {
    counts[i] = 0;
  }

  for (int i = 0; i < MAX_ANSWERS; ++i) {
    if (!answers[i].used || answers[i].question_id != current_question.id ||
        answers[i].choice.length() == 0) {
      continue;
    }

    char choice = answers[i].choice.charAt(0);
    if (choice >= 'A' && choice <= 'D') {
      ++counts[choice - 'A'];
    }
  }
}

void sync_question_to_lcd(bool open_page) {
  if (!current_question.active) {
    send_quiz_line("DATA:QUIZ:CLEAR");
    return;
  }

  send_quiz_line(String("DATA:QUIZ:BEGIN:") + String(current_question.id) + ":" +
                 String(current_question.duration_sec));
  send_quiz_line(String("DATA:QUIZ:TITLE:") + quiz_uart_text(current_question.title));
  send_quiz_line(String("DATA:QUIZ:A:") + quiz_uart_text(current_question.option_a));
  send_quiz_line(String("DATA:QUIZ:B:") + quiz_uart_text(current_question.option_b));
  send_quiz_line(String("DATA:QUIZ:C:") + quiz_uart_text(current_question.option_c));
  send_quiz_line(String("DATA:QUIZ:D:") + quiz_uart_text(current_question.option_d));
  send_quiz_line(String("DATA:QUIZ:ANSWER:") + quiz_uart_text(current_question.answer));
  send_quiz_line(String("DATA:QUIZ:TIME:") + String(current_question_remaining()));

  if (open_page) {
    String ack;
    send_command_and_wait_ack("CMD:PAGE:QUIZ", ack);
  }
}

void sync_question_result_to_lcd() {
  int counts[4];
  count_current_answers(counts);
  send_quiz_line(String("DATA:QUIZ:RESULT:") + quiz_uart_text(current_question.answer) + ":" +
                 String(counts[0]) + ":" + String(counts[1]) + ":" +
                 String(counts[2]) + ":" + String(counts[3]));
}

void send_json(bool ok, const String &message, const String &ack) {
  String body = "{";
  body += "\"ok\":";
  body += ok ? "true" : "false";
  body += ",\"message\":\"";
  body += json_escape(message);
  body += "\",\"ack\":\"";
  body += json_escape(ack);
  body += "\",";
  body += status_json();
  body += "}";

  server.send(ok ? 200 : 504, "application/json; charset=utf-8", body);
}

void handle_index() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handle_student_page() {
  server.send_P(200, "text/html; charset=utf-8", STUDENT_HTML);
}

void handle_login() {
  if (!server.hasArg("pin") || server.arg("pin") != CONTROL_PIN) {
    server.send(403,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"invalid_pin\"}");
    return;
  }

  auth_token = generate_token();
  auth_last_active_ms = millis();

  String body = "{\"ok\":true,\"token\":\"";
  body += json_escape(auth_token);
  body += "\"}";
  server.send(200, "application/json; charset=utf-8", body);
}

void handle_teacher_classroom() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  server.send(200,
              "application/json; charset=utf-8",
              classroom_json(true, "OK"));
}

void handle_teacher_student_add() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  String username = limited_arg("username");
  String password = limited_arg("password");
  if (username.length() == 0 || password.length() == 0) {
    server.send(400,
                "application/json; charset=utf-8",
                student_admin_json(false, "账号和密码不能为空"));
    return;
  }

  int index = find_student_index(username);
  if (index < 0) {
    index = find_free_student_index();
  }

  if (index < 0) {
    server.send(507,
                "application/json; charset=utf-8",
                student_admin_json(false, "学生数量已满"));
    return;
  }

  students[index].used = true;
  students[index].username = username;
  students[index].password = password;
  students[index].token = "";
  students[index].last_seen_ms = 0;
  students[index].token_active_ms = 0;

  server.send(200,
              "application/json; charset=utf-8",
              student_admin_json(true, "学生账号已保存"));
}

void handle_teacher_student_delete() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  String username = limited_arg("username");
  int index = find_student_index(username);
  if (index < 0) {
    server.send(404,
                "application/json; charset=utf-8",
                student_admin_json(false, "学生不存在"));
    return;
  }

  students[index] = StudentAccount();
  for (int i = 0; i < MAX_ANSWERS; ++i) {
    if (answers[i].used && answers[i].username == username) {
      answers[i] = StudentAnswer();
    }
  }

  server.send(200,
              "application/json; charset=utf-8",
              student_admin_json(true, "学生账号已删除"));
}

void handle_teacher_question_send() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  String title = limited_arg("title");
  String option_a = limited_arg("a");
  String option_b = limited_arg("b");
  String option_c = limited_arg("c");
  String option_d = limited_arg("d");
  String answer = limited_arg("answer");
  bool show_answer = limited_arg("showAnswer") == "1";
  uint32_t duration_sec = limited_arg("duration").toInt();
  answer.toUpperCase();

  if (title.length() == 0 || option_a.length() == 0 || option_b.length() == 0 ||
      option_c.length() == 0 || option_d.length() == 0) {
    server.send(400,
                "application/json; charset=utf-8",
                classroom_json(false, "题目和四个选项不能为空"));
    return;
  }

  if (answer.length() > 0 && answer != "A" && answer != "B" &&
      answer != "C" && answer != "D") {
    server.send(400,
                "application/json; charset=utf-8",
                classroom_json(false, "正确答案只能是 A/B/C/D"));
    return;
  }

  if (duration_sec != 30 && duration_sec != 60 && duration_sec != 180) {
    duration_sec = 60;
  }

  current_question.active = true;
  current_question.id = next_question_id++;
  current_question.title = title;
  current_question.option_a = option_a;
  current_question.option_b = option_b;
  current_question.option_c = option_c;
  current_question.option_d = option_d;
  current_question.answer = answer;
  current_question.show_answer = show_answer;
  current_question.duration_sec = duration_sec;
  current_question.start_ms = millis();
  clear_answers();

  current_history_index = (current_history_index + 1) % MAX_QUESTION_HISTORY;
  question_history[current_history_index] = current_question;
  for (int i = 0; i < MAX_ANSWERS; ++i) {
    answer_history[current_history_index][i] = StudentAnswer();
  }

  sync_question_to_lcd(true);

  server.send(200,
              "application/json; charset=utf-8",
              classroom_json(true, "选择题已发送"));
}

void handle_teacher_question_result() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  if (!current_question.active) {
    server.send(400,
                "application/json; charset=utf-8",
                classroom_json(false, "暂无题目"));
    return;
  }

  if (current_question_remaining() > 0) {
    server.send(409,
                "application/json; charset=utf-8",
                classroom_json(false, "倒计时未结束"));
    return;
  }

  sync_question_result_to_lcd();
  server.send(200,
              "application/json; charset=utf-8",
              classroom_json(true, "统计已显示到主屏"));
}

void handle_teacher_history_clear() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  clear_question_history();
  send_quiz_line("DATA:QUIZ:CLEAR");
  ++history_version;
  server.send(200,
              "application/json; charset=utf-8",
              classroom_json(true, "历史记录已清除"));
}

void handle_student_login() {
  String username = limited_arg("username");
  String password = limited_arg("password");
  int index = find_student_index(username);

  if (index < 0 || students[index].password != password) {
    server.send(403,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"message\":\"账号或密码错误\"}");
    return;
  }

  students[index].token = generate_token();
  students[index].token_active_ms = millis();
  students[index].last_seen_ms = millis();

  String body = "{\"ok\":true,\"username\":\"";
  body += json_escape(students[index].username);
  body += "\",\"token\":\"";
  body += json_escape(students[index].token);
  body += "\"}";
  server.send(200, "application/json; charset=utf-8", body);
}

void handle_student_heartbeat() {
  int index = authorized_student_index();
  if (index < 0) {
    send_unauthorized();
    return;
  }

  students[index].last_seen_ms = millis();
  server.send(200, "application/json; charset=utf-8", "{\"ok\":true}");
}

void handle_student_question() {
  int index = authorized_student_index();
  if (index < 0) {
    send_unauthorized();
    return;
  }

  int answer_index = find_answer_index(students[index].username,
                                       current_question.id);
  String body = "{\"ok\":true,";
  body += "\"historyVersion\":";
  body += history_version;
  body += ",";
  body += question_json(answer_index >= 0 && current_question.show_answer);
  body += ",\"submitted\":";
  body += answer_index >= 0 ? "true" : "false";
  body += ",\"choice\":\"";
  body += answer_index >= 0 ? json_escape(answers[answer_index].choice) : "";
  body += "\"}";
  server.send(200, "application/json; charset=utf-8", body);
}

void handle_student_answer() {
  int student_index = authorized_student_index();
  if (student_index < 0) {
    send_unauthorized();
    return;
  }

  if (!current_question.active) {
    server.send(400,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"message\":\"暂无题目\"}");
    return;
  }

  if (current_question.start_ms > 0 &&
      (millis() - current_question.start_ms) / 1000 >= current_question.duration_sec) {
    server.send(408,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"message\":\"已超时\"}");
    return;
  }

  String choice = limited_arg("choice");
  choice.toUpperCase();
  if (choice != "A" && choice != "B" && choice != "C" && choice != "D") {
    server.send(400,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"message\":\"答案只能是 A/B/C/D\"}");
    return;
  }

  int answer_index = find_answer_index(students[student_index].username,
                                       current_question.id);
  if (answer_index < 0) {
    answer_index = find_free_answer_index();
  }

  if (answer_index < 0) {
    server.send(507,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"message\":\"答题记录已满\"}");
    return;
  }

  answers[answer_index].used = true;
  answers[answer_index].username = students[student_index].username;
  answers[answer_index].question_id = current_question.id;
  answers[answer_index].choice = choice;
  answers[answer_index].submit_ms = millis();
  sync_current_answer_to_history(answers[answer_index]);

  String body = "{\"ok\":true,\"message\":\"已提交：";
  body += json_escape(choice);
  if (current_question.show_answer && current_question.answer.length() > 0) {
    body += " | 正确答案：";
    body += json_escape(current_question.answer);
  }
  body += "\"}";
  server.send(200, "application/json; charset=utf-8", body);
}

void handle_cmd() {
  const CommandItem *item = nullptr;

  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  if (server.hasArg("page")) {
    item = find_command(PAGE_COMMANDS,
                        sizeof(PAGE_COMMANDS) / sizeof(PAGE_COMMANDS[0]),
                        server.arg("page"));
  } else if (server.hasArg("action")) {
    item = find_command(ACTION_COMMANDS,
                        sizeof(ACTION_COMMANDS) / sizeof(ACTION_COMMANDS[0]),
                        server.arg("action"));
  }

  if (item == nullptr) {
    send_json(false, "未知命令", "");
    return;
  }

  String ack;
  if (send_command_and_wait_ack(item->command, ack)) {
    send_json(true, item->success_text, ack);
    return;
  }

  send_json(false, "设备无响应", ack);
}

void handle_status() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  String ack;
  bool ok = send_command_and_wait_ack("CMD:STATUS", ack);
  String body = "{";

  body += "\"ok\":";
  body += ok ? "true" : "false";
  body += ",";
  body += status_json();
  body += "}";

  server.send(200, "application/json; charset=utf-8", body);
}

void handle_draw() {
  if (!token_authorized()) {
    send_unauthorized();
    return;
  }

  if (!server.hasArg("t") || !server.hasArg("x") || !server.hasArg("y")) {
    server.send(400,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"bad_request\"}");
    return;
  }

  String type_arg = server.arg("t");
  char type = type_arg.length() > 0 ? type_arg.charAt(0) : '\0';
  if (type != 'B' && type != 'M' && type != 'E') {
    server.send(400,
                "application/json; charset=utf-8",
                "{\"ok\":false,\"error\":\"bad_type\"}");
    return;
  }

  send_draw_command(type, server.arg("x").toInt(), server.arg("y").toInt());
  server.send(200, "application/json; charset=utf-8", "{\"ok\":true}");
}

void handle_not_found() {
  server.send(404, "text/plain; charset=utf-8", "Not found");
}

void setup_wifi_ap() {
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(ap_ip, ap_gateway, ap_subnet);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  report_control_url();
}

void setup_http_server() {
  server.on("/", HTTP_GET, handle_index);
  server.on("/student", HTTP_GET, handle_student_page);
  server.on("/login", HTTP_POST, handle_login);
  server.on("/teacher/classroom", HTTP_GET, handle_teacher_classroom);
  server.on("/teacher/student/add", HTTP_POST, handle_teacher_student_add);
  server.on("/teacher/student/delete", HTTP_POST, handle_teacher_student_delete);
  server.on("/teacher/question/send", HTTP_POST, handle_teacher_question_send);
  server.on("/teacher/question/result", HTTP_POST, handle_teacher_question_result);
  server.on("/teacher/history/clear", HTTP_POST, handle_teacher_history_clear);
  server.on("/student/login", HTTP_POST, handle_student_login);
  server.on("/student/heartbeat", HTTP_POST, handle_student_heartbeat);
  server.on("/student/question", HTTP_GET, handle_student_question);
  server.on("/student/answer", HTTP_POST, handle_student_answer);
  server.on("/cmd", HTTP_GET, handle_cmd);
  server.on("/draw", HTTP_GET, handle_draw);
  server.on("/status", HTTP_GET, handle_status);
  server.onNotFound(handle_not_found);
  server.begin();
}

void report_question_time() {
  if (!current_question.active) {
    return;
  }

  if (millis() - last_quiz_report_ms < 1000) {
    return;
  }

  last_quiz_report_ms = millis();
  send_quiz_line(String("DATA:QUIZ:TIME:") + String(current_question_remaining()));
}
}  // namespace

void setup() {
  ART_UART.begin(ART_BAUD, SERIAL_8N1, ART_UART_RX_PIN, ART_UART_TX_PIN);
  delay(1000);

  setup_wifi_ap();
  setup_http_server();
}

void loop() {
  server.handleClient();
  report_question_time();
  if (millis() - last_net_report_ms >= NET_REPORT_INTERVAL_MS) {
    report_control_url();
  }
}
